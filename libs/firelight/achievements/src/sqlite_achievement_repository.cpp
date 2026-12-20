#include "sqlite_achievement_repository.hpp"

#include "query_params.hpp"
#include "reply_fields.hpp"

#include <firelight/migrations/migration_runner.hpp>

#include <SQLiteCpp/Statement.h>
#include <SQLiteCpp/Transaction.h>
#include <algorithm>
#include <chrono>
#include <map>
#include <nlohmann/json.hpp>
#include <ranges>
#include <rc_api_request.h>
#include <set>
#include <spdlog/spdlog.h>
#include <string_view>

namespace firelight::achievements {

namespace {

constexpr std::string PARAM_USER = "u";
constexpr std::string PARAM_ACHIEVEMENT_ID = "a";
constexpr std::string PARAM_HARDCORE = "h";
constexpr std::string PARAM_GAME_HASH = "m";

constexpr std::string_view LOGIN = "login2";
constexpr std::string_view GAME_DATA = "achievementsets";
constexpr std::string_view SESSION = "startsession";

constexpr std::string_view ALREADY_UNLOCKED = "User already has";

struct ReplyKey {
  std::string type;
  std::string username;
  std::string fileHash;
};

enum class Mode { None, Casual, Hardcore };

struct UnlockState {
  Mode known = Mode::None;
  Mode unsent = Mode::None;
  std::string fileHash;
};

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::optional<ReplyKey> keyOf(const Request &request) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto fileHash = paramOf(params, PARAM_GAME_HASH);

  switch (request.type) {
  case RequestType::Login:
    return username.empty() ? std::nullopt : std::optional{ReplyKey{std::string(LOGIN), username, ""}};
  case RequestType::AchievementSets:
    return fileHash.empty() ? std::nullopt : std::optional{ReplyKey{std::string(GAME_DATA), "", fileHash}};
  case RequestType::StartSession:
    if (username.empty() || fileHash.empty()) {
      return std::nullopt;
    }
    return ReplyKey{std::string(SESSION), username, fileHash};
  default:
    return std::nullopt;
  }
}

bool isWorthSaving(const RequestType type, const int status, const nlohmann::json &body) {
  if (!body.is_object()) {
    return false;
  }
  if (status == 200 && flagIn(body, "Success")) {
    return true;
  }
  return type == RequestType::AchievementSets && textIn(body, "Code") == "not_found";
}

// Returns false if the reply was something like invalid sign in and not an actual rejection
bool settlesTheUnlock(const int status, const nlohmann::json &body) {
  if (status <= 0 || status >= 500 || status == 401 || status == 429) {
    return false;
  }
  if (!body.is_object() || !body.contains("Success") || !body["Success"].is_boolean()) {
    return false;
  }

  const auto code = textIn(body, "Code");
  if (status == 403) {
    // The other 403s are about the account or the client, and can pass once that's sorted out. This one is about the
    // achievement's console, and would hold up every entry behind it
    return code == "unsupported_system";
  }
  return code != "expired_token" && code != "invalid_credentials" && code != "access_denied";
}

HttpResponse notSignedIn() {
  return HttpResponse{.status = RC_API_SERVER_RESPONSE_CLIENT_ERROR, .body = "Not signed in on this device"};
}

std::optional<HttpResponse> findReply(const SQLite::Database &db, const ReplyKey &key) {
  SQLite::Statement query(db, "SELECT status, body FROM server_replies "
                              "WHERE type = :type AND username = :username AND file_hash = :file_hash");
  query.bind(":type", key.type);
  query.bind(":username", key.username);
  query.bind(":file_hash", key.fileHash);

  if (!query.executeStep()) {
    return std::nullopt;
  }
  return HttpResponse{.status = query.getColumn(0).getInt(), .body = query.getColumn(1).getString()};
}

std::optional<int64_t> findSavedOrder(const SQLite::Database &db, const ReplyKey &key) {
  SQLite::Statement query(db, "SELECT saved_order FROM server_replies "
                              "WHERE type = :type AND username = :username AND file_hash = :file_hash");
  query.bind(":type", key.type);
  query.bind(":username", key.username);
  query.bind(":file_hash", key.fileHash);

  if (!query.executeStep()) {
    return std::nullopt;
  }
  return query.getColumn(0).getInt64();
}

nlohmann::json savedBody(const SQLite::Database &db, const ReplyKey &key) {
  const auto reply = findReply(db, key);
  return reply ? nlohmann::json::parse(reply->body, nullptr, false) : nlohmann::json{};
}

enum class Entries { Unrefused, Unsent };

std::vector<LoggedUnlock> readLog(SQLite::Database &db, const std::string &username,
                                  const Entries entries = Entries::Unrefused) {
  SQLite::Statement query(db, std::string("SELECT id, achievement_id, file_hash, hardcore, demoted_at IS NOT NULL, "
                                          "sent_at, unlocked_at, sent_order FROM unlock_log "
                                          "WHERE username = :username AND ") +
                                  (entries == Entries::Unsent ? "sent_at IS NULL" : "result IS NULL") + " ORDER BY id");
  query.bind(":username", username);

  std::vector<LoggedUnlock> unlocks;
  while (query.executeStep()) {
    unlocks.push_back({.id = query.getColumn(0).getInt64(),
                       .achievementId = static_cast<uint32_t>(query.getColumn(1).getInt64()),
                       .fileHash = query.getColumn(2).getString(),
                       .hardcore = query.getColumn(3).getInt() != 0,
                       .demoted = query.getColumn(4).getInt() != 0,
                       .sent = !query.getColumn(5).isNull(),
                       .sentOrder = query.getColumn(7).getInt64(),
                       .unlockedAt = query.getColumn(6).getInt64()});
  }
  return unlocks;
}

Mode modeOf(const LoggedUnlock &unlock) { return unlock.hardcore && !unlock.demoted ? Mode::Hardcore : Mode::Casual; }

// Mirrors what the server does once the unsent unlocks reach it: an achievement counts once, and a hardcore unlock of
// one the server only had in casual moves its points from the casual score to the hardcore one
Scores offlineScores(SQLite::Database &db, const std::string &username, Scores scores) {
  const auto log = readLog(db, username);

  std::map<uint32_t, UnlockState> unlocks;
  for (const auto &unlock : log) {
    if (!unlock.sent) {
      auto &state = unlocks[unlock.achievementId];
      state.unsent = std::max(state.unsent, modeOf(unlock));
      state.fileHash = unlock.fileHash;
    }
  }

  std::set<std::string> fileHashes;
  for (const auto &state : unlocks | std::views::values) {
    fileHashes.insert(state.fileHash);
  }

  std::map<uint32_t, int64_t> points;
  for (const auto &fileHash : fileHashes) {
    const auto unsentIn = [&](const uint32_t id) -> UnlockState * {
      const auto it = unlocks.find(id);
      return it != unlocks.end() && it->second.fileHash == fileHash ? &it->second : nullptr;
    };

    // What the server already has comes from the saved session, plus whatever was sent since it was saved
    const ReplyKey sessionKey{std::string(SESSION), username, fileHash};
    const auto session = savedBody(db, sessionKey);
    for (const auto &[list, mode] :
         {std::pair{"HardcoreUnlocks", Mode::Hardcore}, std::pair{"Unlocks", Mode::Casual}}) {
      for (const auto &unlock : listIn(session, list)) {
        if (auto *state = unsentIn(static_cast<uint32_t>(numberIn(unlock, "ID")))) {
          state->known = std::max(state->known, mode);
        }
      }
    }

    const auto sessionOrder = findSavedOrder(db, sessionKey);
    for (const auto &unlock : log) {
      if (unlock.sent && isNewerThanReply(unlock, sessionOrder)) {
        if (auto *state = unsentIn(unlock.achievementId)) {
          state->known = std::max(state->known, modeOf(unlock));
        }
      }
    }

    const auto game = savedBody(db, {std::string(GAME_DATA), "", fileHash});
    for (const auto &set : listIn(game, "Sets")) {
      for (const auto &achievement : listIn(set, "Achievements")) {
        points[static_cast<uint32_t>(numberIn(achievement, "ID"))] = numberIn(achievement, "Points");
      }
    }
  }

  for (const auto &[id, state] : unlocks) {
    if (state.unsent <= state.known) {
      continue;
    }

    const auto it = points.find(id);
    const int64_t worth = it == points.end() ? 0 : it->second;
    if (state.unsent == Mode::Casual) {
      scores.softcore += worth;
    } else {
      scores.hardcore += worth;
      if (state.known == Mode::Casual) {
        scores.softcore -= worth;
      }
    }
  }

  scores.hardcore = std::max<int64_t>(scores.hardcore, 0);
  scores.softcore = std::max<int64_t>(scores.softcore, 0);
  return scores;
}

void copyServerScores(SQLite::Database &db, const std::string &username, const nlohmann::json &reply) {
  const auto score = reply.find("Score");
  if (score == reply.end() || !score->is_number_integer()) {
    return;
  }

  const ReplyKey key{std::string(LOGIN), username, ""};
  auto body = savedBody(db, key);
  if (!body.is_object()) {
    return;
  }

  body["Score"] = *score;
  if (const auto softcore = reply.find("SoftcoreScore"); softcore != reply.end() && softcore->is_number_integer()) {
    body["SoftcoreScore"] = *softcore;
  }

  SQLite::Statement update(db, "UPDATE server_replies SET body = :body WHERE type = :type AND username = :username");
  update.bind(":body", body.dump());
  update.bind(":type", key.type);
  update.bind(":username", key.username);
  update.exec();
}

} // namespace

SqliteAchievementRepository::SqliteAchievementRepository(const std::string &dbPath) {
  m_db = std::make_unique<SQLite::Database>(dbPath, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);

  const std::vector<migrations::Migration> schema = {{1, [this] {
                                                        m_db->exec(R"(
           CREATE TABLE server_replies (
               type        TEXT    NOT NULL,
               username    TEXT    NOT NULL DEFAULT '' COLLATE NOCASE,
               file_hash   TEXT    NOT NULL DEFAULT '',
               status      INTEGER NOT NULL,
               body        TEXT    NOT NULL,
               received_at INTEGER NOT NULL,
               saved_order INTEGER NOT NULL,
               PRIMARY KEY (type, username, file_hash)
           );

           CREATE TABLE unlock_log (
               id             INTEGER PRIMARY KEY,
               username       TEXT    NOT NULL COLLATE NOCASE,
               achievement_id INTEGER NOT NULL,
               file_hash      TEXT    NOT NULL,
               hardcore       INTEGER NOT NULL,
               session_id     INTEGER NOT NULL,
               unlocked_at    INTEGER NOT NULL,
               sent_at        INTEGER,
               sent_order     INTEGER,
               result         TEXT,
               demoted_at     INTEGER
           );

           CREATE INDEX unlock_log_unsent ON unlock_log (username, id) WHERE sent_at IS NULL;
         )");
                                                      }}};

  try {
    SQLite::Transaction transaction(*m_db);
    const int currentVersion = m_db->execAndGet("PRAGMA user_version").getInt();

    applyMigrations(currentVersion, schema,
                    [this](const int v) { m_db->exec("PRAGMA user_version = " + std::to_string(v)); });

    transaction.commit();

    m_lastWriteOrder = m_db->execAndGet("SELECT MAX(IFNULL((SELECT MAX(saved_order) FROM server_replies), 0), "
                                        "IFNULL((SELECT MAX(sent_order) FROM unlock_log), 0))")
                           .getInt64();
  } catch (const std::exception &e) {
    spdlog::error("Failed to initialize achievements repository: {}", e.what());
  }
}

void SqliteAchievementRepository::saveResponse(const Request &request, const HttpResponse &response) {
  const auto key = keyOf(request);
  if (!key) {
    return;
  }

  auto body = nlohmann::json::parse(response.body, nullptr, false);
  if (!isWorthSaving(request.type, response.status, body)) {
    return;
  }

  // Don't store token, will be retrieved from credential store when replaying
  if (request.type == RequestType::Login) {
    body["Token"] = "";
  }

  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "INSERT OR REPLACE INTO server_replies "
                                   "(type, username, file_hash, status, body, received_at, saved_order) "
                                   "VALUES (:type, :username, :file_hash, :status, :body, :received_at, :saved_order)");
    query.bind(":type", key->type);
    query.bind(":username", key->username);
    query.bind(":file_hash", key->fileHash);
    query.bind(":status", response.status);
    query.bind(":body", request.type == RequestType::Login ? body.dump() : response.body);
    query.bind(":received_at", unixNow());
    query.bind(":saved_order", ++m_lastWriteOrder);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to save server response: {}", e.what());
  }
}

std::optional<HttpResponse> SqliteAchievementRepository::getResponse(const Request &request) const {
  const auto key = keyOf(request);
  if (!key) {
    return std::nullopt;
  }

  const std::lock_guard lock(m_mutex);
  try {
    return findReply(*m_db, *key);
  } catch (const std::exception &e) {
    spdlog::error("Failed to retrieve server response: {}", e.what());
    return std::nullopt;
  }
}

std::optional<int64_t> SqliteAchievementRepository::savedOrder(const Request &request) const {
  const auto key = keyOf(request);
  if (!key) {
    return std::nullopt;
  }

  const std::lock_guard lock(m_mutex);
  try {
    return findSavedOrder(*m_db, *key);
  } catch (const std::exception &e) {
    spdlog::error("Failed to retrieve where a server response falls in the write order: {}", e.what());
    return std::nullopt;
  }
}

HttpResponse SqliteAchievementRepository::createLoginResponse(const std::string &username,
                                                              const std::string &token) const {
  const std::lock_guard lock(m_mutex);
  try {
    const auto saved = findReply(*m_db, {std::string(LOGIN), username, ""});
    if (!saved) {
      return notSignedIn();
    }

    auto body = nlohmann::json::parse(saved->body, nullptr, false);
    if (!body.is_object()) {
      return notSignedIn();
    }

    const auto scores = offlineScores(
        *m_db, username, {.hardcore = numberIn(body, "Score"), .softcore = numberIn(body, "SoftcoreScore")});
    body["Token"] = token;
    body["Score"] = scores.hardcore;
    body["SoftcoreScore"] = scores.softcore;

    return HttpResponse{.status = saved->status, .body = body.dump()};
  } catch (const std::exception &e) {
    spdlog::error("Failed to create login response: {}", e.what());
    return notSignedIn();
  }
}

std::optional<Scores> SqliteAchievementRepository::scoresOf(const std::string &username) const {
  const std::lock_guard lock(m_mutex);
  try {
    const auto saved = savedBody(*m_db, {std::string(LOGIN), username, ""});
    if (!saved.is_object()) {
      return std::nullopt;
    }

    return offlineScores(*m_db, username,
                         {.hardcore = numberIn(saved, "Score"), .softcore = numberIn(saved, "SoftcoreScore")});
  } catch (const std::exception &e) {
    spdlog::error("Failed to work out the scores: {}", e.what());
    return std::nullopt;
  }
}

// ------- IUnlockLog stuff -------

std::optional<int64_t> SqliteAchievementRepository::record(const Request &request, const int64_t sessionId) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto achievementId = parseId(paramOf(params, PARAM_ACHIEVEMENT_ID));

  if (request.type != RequestType::AwardAchievement || username.empty() || !achievementId) {
    spdlog::error("Not logging a request that isn't an unlock");
    return std::nullopt;
  }

  const bool hardcore = paramOf(params, PARAM_HARDCORE) == "1";

  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement existing(*m_db, "SELECT id FROM unlock_log WHERE username = :username "
                                      "AND achievement_id = :achievement_id AND hardcore = :hardcore "
                                      "AND session_id = :session_id AND sent_at IS NULL");
    existing.bind(":username", username);
    existing.bind(":achievement_id", static_cast<int64_t>(*achievementId));
    existing.bind(":hardcore", hardcore ? 1 : 0);
    existing.bind(":session_id", sessionId);
    if (existing.executeStep()) {
      return existing.getColumn(0).getInt64();
    }

    SQLite::Statement insert(*m_db, "INSERT INTO unlock_log "
                                    "(username, achievement_id, file_hash, hardcore, session_id, unlocked_at) "
                                    "VALUES (:username, :achievement_id, :file_hash, :hardcore, :session_id, "
                                    ":unlocked_at)");
    insert.bind(":username", username);
    insert.bind(":achievement_id", static_cast<int64_t>(*achievementId));
    insert.bind(":file_hash", paramOf(params, PARAM_GAME_HASH));
    insert.bind(":hardcore", hardcore ? 1 : 0);
    insert.bind(":session_id", sessionId);
    insert.bind(":unlocked_at", unixNow());
    insert.exec();

    return m_db->getLastInsertRowid();
  } catch (const std::exception &e) {
    spdlog::error("Failed to record unlock log entry: {}", e.what());
    return std::nullopt;
  }
}

bool SqliteAchievementRepository::recordResult(const int64_t entryId, const HttpResponse &response) {
  const auto body = nlohmann::json::parse(response.body, nullptr, false);
  if (!settlesTheUnlock(response.status, body)) {
    return false;
  }

  const auto error = textIn(body, "Error");
  const bool accepted = flagIn(body, "Success") || error.starts_with(ALREADY_UNLOCKED);

  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Transaction transaction(*m_db);

    SQLite::Statement entry(*m_db, "SELECT username FROM unlock_log WHERE id = :id");
    entry.bind(":id", entryId);
    if (!entry.executeStep()) {
      spdlog::error("No unlock log entry {} to record a result for", entryId);
      return false;
    }
    const auto username = entry.getColumn(0).getString();

    SQLite::Statement update(*m_db, "UPDATE unlock_log SET sent_at = :sent_at, sent_order = :sent_order, "
                                    "result = :result WHERE id = :id");
    update.bind(":sent_at", unixNow());
    update.bind(":sent_order", ++m_lastWriteOrder);
    if (accepted) {
      update.bind(":result");
    } else {
      update.bind(":result", error.empty() ? "Refused with status " + std::to_string(response.status) : error);
    }
    update.bind(":id", entryId);
    update.exec();

    if (accepted) {
      copyServerScores(*m_db, username, body);
    }

    transaction.commit();
    return true;
  } catch (const std::exception &e) {
    spdlog::error("Failed to record unlock result: {}", e.what());
    return false;
  }
}

std::vector<LoggedUnlock> SqliteAchievementRepository::unlocksOf(const std::string &username) const {
  const std::lock_guard lock(m_mutex);
  try {
    return readLog(*m_db, username);
  } catch (const std::exception &e) {
    spdlog::error("Failed to read the unlock log: {}", e.what());
    return {};
  }
}

std::vector<LoggedUnlock> SqliteAchievementRepository::unsentOf(const std::string &username) const {
  const std::lock_guard lock(m_mutex);
  try {
    return readLog(*m_db, username, Entries::Unsent);
  } catch (const std::exception &e) {
    spdlog::error("Failed to read the unlock log: {}", e.what());
    return {};
  }
}

unsigned SqliteAchievementRepository::unconfirmedHardcoreIn(const int64_t sessionId) const {
  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "SELECT COUNT(*) FROM unlock_log WHERE session_id = :session_id "
                                   "AND hardcore = 1 AND sent_at IS NULL AND demoted_at IS NULL");
    query.bind(":session_id", sessionId);
    return query.executeStep() ? static_cast<unsigned>(query.getColumn(0).getInt64()) : 0;
  } catch (const std::exception &e) {
    spdlog::error("Failed to count unconfirmed hardcore unlocks: {}", e.what());
    return 0;
  }
}

void SqliteAchievementRepository::demote(const int64_t sessionId) {
  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement update(*m_db, "UPDATE unlock_log SET demoted_at = :demoted_at WHERE session_id = :session_id "
                                    "AND hardcore = 1 AND sent_at IS NULL AND demoted_at IS NULL");
    update.bind(":demoted_at", unixNow());
    update.bind(":session_id", sessionId);
    update.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to demote the session's unlocks: {}", e.what());
  }
}

void SqliteAchievementRepository::demoteAll() {
  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement update(*m_db, "UPDATE unlock_log SET demoted_at = :demoted_at "
                                    "WHERE hardcore = 1 AND sent_at IS NULL AND demoted_at IS NULL");
    update.bind(":demoted_at", unixNow());
    update.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to demote unsent unlocks: {}", e.what());
  }
}

} // namespace firelight::achievements
