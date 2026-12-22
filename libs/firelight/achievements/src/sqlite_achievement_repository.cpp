#include "sqlite_achievement_repository.hpp"

#include "constants.hpp"
#include "query_params.hpp"
#include "reply_fields.hpp"

#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/migrations/migration_runner.hpp>

#include <SQLiteCpp/Statement.h>
#include <SQLiteCpp/Transaction.h>
#include <algorithm>
#include <chrono>
#include <map>
#include <nlohmann/json.hpp>
#include <ranges>
#include <rc_api_request.h>
#include <rc_api_runtime.h>
#include <set>
#include <span>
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

constexpr int BUSY_TIMEOUT_MS = 5000;

struct ReplyKey {
  std::string type;
  std::string username;
  std::string contentHash;
};

enum class Mode { None, Casual, Hardcore };

struct UnlockState {
  Mode known = Mode::None;
  Mode unsent = Mode::None;
  std::string contentHash;
};

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::optional<ReplyKey> keyOf(const Request &request) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto contentHash = paramOf(params, PARAM_GAME_HASH);

  switch (request.type) {
  case RequestType::Login:
    return username.empty() ? std::nullopt : std::optional{ReplyKey{std::string(LOGIN), username, ""}};
  case RequestType::AchievementSets:
    return contentHash.empty() ? std::nullopt : std::optional{ReplyKey{std::string(GAME_DATA), "", contentHash}};
  case RequestType::StartSession:
    if (username.empty() || contentHash.empty()) {
      return std::nullopt;
    }
    return ReplyKey{std::string(SESSION), username, contentHash};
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
                              "WHERE type = :type AND username = :username AND content_hash = :content_hash");
  query.bind(":type", key.type);
  query.bind(":username", key.username);
  query.bind(":content_hash", key.contentHash);

  if (!query.executeStep()) {
    return std::nullopt;
  }
  return HttpResponse{.status = query.getColumn(0).getInt(), .body = query.getColumn(1).getString()};
}

std::optional<int64_t> findSavedOrder(const SQLite::Database &db, const ReplyKey &key) {
  SQLite::Statement query(db, "SELECT saved_order FROM server_replies "
                              "WHERE type = :type AND username = :username AND content_hash = :content_hash");
  query.bind(":type", key.type);
  query.bind(":username", key.username);
  query.bind(":content_hash", key.contentHash);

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

constexpr auto SELECT_LOG = "SELECT id, achievement_id, content_hash, hardcore, demoted_at IS NOT NULL, sent_at, "
                            "unlocked_at, sent_order FROM unlock_log WHERE username = :username AND ";

std::vector<LoggedUnlock> readEntries(SQLite::Statement &query) {
  std::vector<LoggedUnlock> unlocks;
  while (query.executeStep()) {
    unlocks.push_back({.id = query.getColumn(0).getInt64(),
                       .achievementId = static_cast<uint32_t>(query.getColumn(1).getInt64()),
                       .contentHash = query.getColumn(2).getString(),
                       .hardcore = query.getColumn(3).getInt() != 0,
                       .demoted = query.getColumn(4).getInt() != 0,
                       .sent = !query.getColumn(5).isNull(),
                       .sentOrder = query.getColumn(7).getInt64(),
                       .unlockedAt = query.getColumn(6).getInt64()});
  }
  return unlocks;
}

std::vector<LoggedUnlock> readLog(const SQLite::Database &db, const std::string &username,
                                  const Entries entries = Entries::Unrefused) {
  SQLite::Statement query(db, std::string(SELECT_LOG) +
                                  (entries == Entries::Unsent ? "sent_at IS NULL" : "result IS NULL") + " ORDER BY id");
  query.bind(":username", username);
  return readEntries(query);
}

std::vector<LoggedUnlock> readLogOfGame(const SQLite::Database &db, const std::string &username,
                                        const unsigned gameId) {
  SQLite::Statement query(
      db, std::string(SELECT_LOG) +
              "result IS NULL AND achievement_id IN "
              "(SELECT a.id FROM achievements a JOIN sets s ON s.id = a.set_id WHERE s.game_id = :game_id)");
  query.bind(":username", username);
  query.bind(":game_id", static_cast<int64_t>(gameId));
  return readEntries(query);
}

Mode modeOf(const LoggedUnlock &unlock) { return unlock.hardcore && !unlock.demoted ? Mode::Hardcore : Mode::Casual; }

Scores offlineScores(SQLite::Database &db, const std::string &username, Scores scores) {
  const auto log = readLog(db, username);

  std::map<uint32_t, UnlockState> unlocks;
  for (const auto &unlock : log) {
    if (!unlock.sent) {
      auto &state = unlocks[unlock.achievementId];
      state.unsent = std::max(state.unsent, modeOf(unlock));
      state.contentHash = unlock.contentHash;
    }
  }

  std::set<std::string> contentHashes;
  for (const auto &state : unlocks | std::views::values) {
    contentHashes.insert(state.contentHash);
  }

  std::map<uint32_t, int64_t> points;
  for (const auto &contentHash : contentHashes) {
    const auto unsentIn = [&](const uint32_t id) -> UnlockState * {
      const auto it = unlocks.find(id);
      return it != unlocks.end() && it->second.contentHash == contentHash ? &it->second : nullptr;
    };

    const ReplyKey sessionKey{std::string(SESSION), username, contentHash};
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

    const auto game = savedBody(db, {std::string(GAME_DATA), "", contentHash});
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

void copyServerScores(const SQLite::Database &db, const std::string &username, const nlohmann::json &reply) {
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

using GameIds = std::set<unsigned>;

constexpr auto DATA_TABLES = R"(
    CREATE TABLE games (
        id       INTEGER PRIMARY KEY,
        title    TEXT    NOT NULL,
        icon_url TEXT    NOT NULL
    );

    CREATE TABLE hashes (
        content_hash TEXT    PRIMARY KEY,
        game_id      INTEGER NOT NULL
    );
    CREATE INDEX hashes_by_game ON hashes (game_id);

    CREATE TABLE sets (
        id       INTEGER PRIMARY KEY,
        game_id  INTEGER NOT NULL,
        type     INTEGER NOT NULL,
        title    TEXT    NOT NULL,
        icon_url TEXT    NOT NULL
    );
    CREATE INDEX sets_by_game ON sets (game_id);

    CREATE TABLE hash_sets (
        content_hash TEXT    NOT NULL,
        set_id       INTEGER NOT NULL,
        position     INTEGER NOT NULL,
        PRIMARY KEY (content_hash, set_id)
    );
    CREATE INDEX hash_sets_by_set ON hash_sets (set_id);

    CREATE TABLE achievements (
        id               INTEGER PRIMARY KEY,
        set_id           INTEGER NOT NULL,
        title            TEXT    NOT NULL,
        description      TEXT    NOT NULL,
        points           INTEGER NOT NULL,
        type             TEXT    NOT NULL,
        badge_url        TEXT    NOT NULL,
        badge_locked_url TEXT    NOT NULL,
        rarity           REAL    NOT NULL,
        rarity_hardcore  REAL    NOT NULL,
        display_order    INTEGER NOT NULL
    );
    CREATE INDEX achievements_by_set ON achievements (set_id, display_order);

    CREATE TABLE user_unlocks (
        username           TEXT    NOT NULL COLLATE NOCASE,
        achievement_id     INTEGER NOT NULL,
        earned_at          INTEGER NOT NULL,
        earned_hardcore_at INTEGER,
        PRIMARY KEY (username, achievement_id)
    );
    CREATE INDEX user_unlocks_by_achievement ON user_unlocks (achievement_id);

    CREATE TABLE progress (
        username       TEXT    NOT NULL COLLATE NOCASE,
        achievement_id INTEGER NOT NULL,
        value          INTEGER NOT NULL,
        target         INTEGER NOT NULL,
        text           TEXT    NOT NULL,
        saved_at       INTEGER NOT NULL,
        PRIMARY KEY (username, achievement_id)
    );
)";

class GameData {
public:
  explicit GameData(const HttpResponse &reply) : m_body(reply.body) {
    const rc_api_server_response_t server{
        .body = m_body.c_str(), .body_length = m_body.size(), .http_status_code = reply.status};
    m_valid = rc_api_process_fetch_game_sets_server_response(&m_data, &server) == RC_OK && m_data.response.succeeded;
  }

  ~GameData() { rc_api_destroy_fetch_game_sets_response(&m_data); }

  GameData(const GameData &) = delete;
  GameData &operator=(const GameData &) = delete;

  [[nodiscard]] bool valid() const { return m_valid; }

  [[nodiscard]] const rc_api_fetch_game_sets_response_t &game() const { return m_data; }

  [[nodiscard]] std::span<const rc_api_achievement_set_definition_t> sets() const {
    return {m_data.sets, m_data.num_sets};
  }

private:
  std::string m_body;
  rc_api_fetch_game_sets_response_t m_data{};
  bool m_valid = false;
};

std::string textOf(const char *text) { return text ? text : ""; }

std::string achievementTypeName(const uint32_t type) {
  switch (type) {
  case RC_ACHIEVEMENT_TYPE_STANDARD:
    return "standard";
  case RC_ACHIEVEMENT_TYPE_MISSABLE:
    return "missable";
  case RC_ACHIEVEMENT_TYPE_PROGRESSION:
    return "progression";
  case RC_ACHIEVEMENT_TYPE_WIN:
    return "win";
  default:
    return "unknown";
  }
}

SetType setTypeOf(const int type) {
  switch (type) {
  case RC_ACHIEVEMENT_SET_TYPE_CORE:
    return SetType::Core;
  case RC_ACHIEVEMENT_SET_TYPE_SPECIALTY:
    return SetType::Specialty;
  case RC_ACHIEVEMENT_SET_TYPE_EXCLUSIVE:
    return SetType::Exclusive;
  case RC_ACHIEVEMENT_SET_TYPE_CHALLENGE:
    return SetType::Challenge;
  default:
    return SetType::Bonus;
  }
}

std::chrono::system_clock::time_point timeOf(const int64_t unixSeconds) {
  return std::chrono::system_clock::time_point{std::chrono::seconds{unixSeconds}};
}

void earnAt(std::optional<int64_t> &earned, const int64_t when) { earned = earned ? std::min(*earned, when) : when; }

std::optional<unsigned> gameOfHash(const SQLite::Database &db, const std::string &contentHash) {
  SQLite::Statement query(db, "SELECT game_id FROM hashes WHERE content_hash = :content_hash");
  query.bind(":content_hash", contentHash);
  return query.executeStep() ? std::optional{static_cast<unsigned>(query.getColumn(0).getInt64())} : std::nullopt;
}

std::optional<unsigned> gameOfAchievement(const SQLite::Database &db, const int64_t achievementId) {
  SQLite::Statement query(db, "SELECT s.game_id FROM achievements a JOIN sets s ON s.id = a.set_id WHERE a.id = :id");
  query.bind(":id", achievementId);
  return query.executeStep() ? std::optional{static_cast<unsigned>(query.getColumn(0).getInt64())} : std::nullopt;
}

void clearGame(const SQLite::Database &db, const unsigned gameId) {
  for (const auto *sql : {"DELETE FROM user_unlocks WHERE achievement_id IN "
                          "(SELECT a.id FROM achievements a JOIN sets s ON s.id = a.set_id WHERE s.game_id = :game_id)",
                          "DELETE FROM achievements WHERE set_id IN (SELECT id FROM sets WHERE game_id = :game_id)",
                          "DELETE FROM hash_sets WHERE set_id IN (SELECT id FROM sets WHERE game_id = :game_id) "
                          "OR content_hash IN (SELECT content_hash FROM hashes WHERE game_id = :game_id)",
                          "DELETE FROM sets WHERE game_id = :game_id", "DELETE FROM games WHERE id = :game_id"}) {
    SQLite::Statement statement(db, sql);
    statement.bind(":game_id", static_cast<int64_t>(gameId));
    statement.exec();
  }
}

void writeSet(const SQLite::Database &db, const unsigned gameId, const rc_api_achievement_set_definition_t &set) {
  SQLite::Statement insertSet(db, "INSERT OR IGNORE INTO sets (id, game_id, type, title, icon_url) "
                                  "VALUES (:id, :game_id, :type, :title, :icon_url)");
  insertSet.bind(":id", static_cast<int64_t>(set.id));
  insertSet.bind(":game_id", static_cast<int64_t>(gameId));
  insertSet.bind(":type", set.type);
  insertSet.bind(":title", textOf(set.title));
  insertSet.bind(":icon_url", textOf(set.image_url));
  insertSet.exec();

  SQLite::Statement insert(db, "INSERT OR IGNORE INTO achievements (id, set_id, title, description, points, type, "
                               "badge_url, badge_locked_url, rarity, rarity_hardcore, display_order) "
                               "VALUES (:id, :set_id, :title, :description, :points, :type, :badge_url, "
                               ":badge_locked_url, :rarity, :rarity_hardcore, :display_order)");
  for (uint32_t i = 0; i < set.num_achievements; ++i) {
    const auto &achievement = set.achievements[i];
    if (achievement.category != RC_ACHIEVEMENT_CATEGORY_PROMOTED ||
        achievement.id >= UNSUPPORTED_EMULATOR_ACHIEVEMENT_ID) {
      continue;
    }

    insert.bind(":id", static_cast<int64_t>(achievement.id));
    insert.bind(":set_id", static_cast<int64_t>(set.id));
    insert.bind(":title", textOf(achievement.title));
    insert.bind(":description", textOf(achievement.description));
    insert.bind(":points", static_cast<int64_t>(achievement.points));
    insert.bind(":type", achievementTypeName(achievement.type));
    insert.bind(":badge_url", textOf(achievement.badge_url));
    insert.bind(":badge_locked_url", textOf(achievement.badge_locked_url));
    insert.bind(":rarity", achievement.rarity);
    insert.bind(":rarity_hardcore", achievement.rarity_hardcore);
    insert.bind(":display_order", static_cast<int64_t>(i));
    insert.exec();
    insert.reset();
  }
}

void writeGameData(SQLite::Database &db, const unsigned gameId) {
  SQLite::Statement replies(db, "SELECT r.content_hash, r.status, r.body FROM server_replies r "
                                "JOIN hashes h ON h.content_hash = r.content_hash "
                                "WHERE r.type = :type AND h.game_id = :game_id ORDER BY r.saved_order DESC");
  replies.bind(":type", std::string(GAME_DATA));
  replies.bind(":game_id", static_cast<int64_t>(gameId));

  SQLite::Statement insertGame(db, "INSERT INTO games (id, title, icon_url) VALUES (:id, :title, :icon_url)");
  SQLite::Statement insertHashSet(db, "INSERT OR IGNORE INTO hash_sets (content_hash, set_id, position) "
                                      "VALUES (:content_hash, :set_id, :position)");

  bool wroteGame = false;
  std::set<uint32_t> wroteSets;
  while (replies.executeStep()) {
    const auto contentHash = replies.getColumn(0).getString();
    const GameData data({.status = replies.getColumn(1).getInt(), .body = replies.getColumn(2).getString()});
    if (!data.valid()) {
      continue;
    }

    if (!wroteGame) {
      insertGame.bind(":id", static_cast<int64_t>(gameId));
      insertGame.bind(":title", textOf(data.game().title));
      insertGame.bind(":icon_url", textOf(data.game().image_url));
      insertGame.exec();
      wroteGame = true;
    }

    const auto sets = data.sets();
    for (size_t position = 0; position < sets.size(); ++position) {
      insertHashSet.bind(":content_hash", contentHash);
      insertHashSet.bind(":set_id", static_cast<int64_t>(sets[position].id));
      insertHashSet.bind(":position", static_cast<int64_t>(position));
      insertHashSet.exec();
      insertHashSet.reset();

      if (wroteSets.insert(sets[position].id).second) {
        writeSet(db, gameId, sets[position]);
      }
    }
  }
}

std::optional<SavedSession> findLatestSession(const SQLite::Database &db, const std::string &username,
                                              const int64_t setId) {
  SQLite::Statement query(db, "SELECT r.body, r.saved_order FROM server_replies r "
                              "JOIN hash_sets hs ON hs.content_hash = r.content_hash "
                              "WHERE r.type = :type AND r.username = :username AND hs.set_id = :set_id "
                              "ORDER BY r.saved_order DESC LIMIT 1");
  query.bind(":type", std::string(SESSION));
  query.bind(":username", username);
  query.bind(":set_id", setId);

  if (!query.executeStep()) {
    return std::nullopt;
  }
  return SavedSession{.body = query.getColumn(0).getString(), .order = query.getColumn(1).getInt64()};
}

void writeUnlocksIn(SQLite::Database &db, const std::string &username, const int64_t setId,
                    const std::vector<LoggedUnlock> &log) {
  struct Earned {
    std::optional<int64_t> casual;
    std::optional<int64_t> hardcore;
  };

  std::map<uint32_t, Earned> earned;

  SQLite::Statement achievements(db, "SELECT id FROM achievements WHERE set_id = :set_id");
  achievements.bind(":set_id", setId);
  while (achievements.executeStep()) {
    earned[static_cast<uint32_t>(achievements.getColumn(0).getInt64())] = {};
  }

  std::optional<int64_t> sessionOrder;
  if (const auto session = findLatestSession(db, username, setId)) {
    sessionOrder = session->order;
    const auto body = nlohmann::json::parse(session->body, nullptr, false);
    for (const auto &[list, hardcore] : {std::pair{"HardcoreUnlocks", true}, std::pair{"Unlocks", false}}) {
      for (const auto &unlock : listIn(body, list)) {
        const auto it = earned.find(static_cast<uint32_t>(numberIn(unlock, "ID")));
        if (it == earned.end()) {
          continue;
        }
        earnAt(it->second.casual, numberIn(unlock, "When"));
        if (hardcore) {
          earnAt(it->second.hardcore, numberIn(unlock, "When"));
        }
      }
    }
  }

  for (const auto &entry : log) {
    const auto it = earned.find(entry.achievementId);
    if (it == earned.end() || !isNewerThanReply(entry, sessionOrder)) {
      continue;
    }
    earnAt(it->second.casual, entry.unlockedAt);
    if (modeOf(entry) == Mode::Hardcore) {
      earnAt(it->second.hardcore, entry.unlockedAt);
    }
  }

  SQLite::Statement insert(db, "INSERT OR REPLACE INTO user_unlocks "
                               "(username, achievement_id, earned_at, earned_hardcore_at) "
                               "VALUES (:username, :achievement_id, :earned_at, :earned_hardcore_at)");
  for (const auto &[id, times] : earned) {
    if (!times.casual) {
      continue;
    }

    insert.bind(":username", username);
    insert.bind(":achievement_id", static_cast<int64_t>(id));
    insert.bind(":earned_at", *times.casual);
    if (times.hardcore) {
      insert.bind(":earned_hardcore_at", *times.hardcore);
    } else {
      insert.bind(":earned_hardcore_at");
    }
    insert.exec();
    insert.reset();
  }
}

void writeUnlocks(SQLite::Database &db, const unsigned gameId) {
  SQLite::Statement players(db,
                            "SELECT r.username FROM server_replies r JOIN hashes h ON h.content_hash = r.content_hash "
                            "WHERE r.type = :type AND h.game_id = :game_id "
                            "UNION SELECT l.username FROM unlock_log l "
                            "JOIN achievements a ON a.id = l.achievement_id JOIN sets s ON s.id = a.set_id "
                            "WHERE s.game_id = :game_id AND l.result IS NULL");
  players.bind(":type", std::string(SESSION));
  players.bind(":game_id", static_cast<int64_t>(gameId));
  std::vector<std::string> usernames;
  while (players.executeStep()) {
    usernames.push_back(players.getColumn(0).getString());
  }

  SQLite::Statement sets(db, "SELECT id FROM sets WHERE game_id = :game_id");
  sets.bind(":game_id", static_cast<int64_t>(gameId));
  std::vector<int64_t> setIds;
  while (sets.executeStep()) {
    setIds.push_back(sets.getColumn(0).getInt64());
  }

  for (const auto &username : usernames) {
    const auto log = readLogOfGame(db, username, gameId);
    for (const auto setId : setIds) {
      writeUnlocksIn(db, username, setId, log);
    }
  }
}

void refreshGame(SQLite::Database &db, const unsigned gameId) {
  clearGame(db, gameId);
  writeGameData(db, gameId);
  writeUnlocks(db, gameId);
}

GameIds refreshHash(SQLite::Database &db, const std::string &contentHash) {
  GameIds games;
  if (const auto old = gameOfHash(db, contentHash)) {
    games.insert(*old);
  }

  for (const auto *sql : {"DELETE FROM hashes WHERE content_hash = :content_hash",
                          "DELETE FROM hash_sets WHERE content_hash = :content_hash"}) {
    SQLite::Statement statement(db, sql);
    statement.bind(":content_hash", contentHash);
    statement.exec();
  }

  if (const auto reply = findReply(db, {std::string(GAME_DATA), "", contentHash})) {
    if (const GameData data(*reply); data.valid()) {
      SQLite::Statement insert(db, "INSERT INTO hashes (content_hash, game_id) VALUES (:content_hash, :game_id)");
      insert.bind(":content_hash", contentHash);
      insert.bind(":game_id", static_cast<int64_t>(data.game().id));
      insert.exec();
      games.insert(data.game().id);
    }
  }

  for (const auto gameId : games) {
    refreshGame(db, gameId);
  }
  return games;
}

void buildDataTables(SQLite::Database &db) {
  SQLite::Statement replies(db, "SELECT content_hash, status, body FROM server_replies WHERE type = :type");
  replies.bind(":type", std::string(GAME_DATA));
  SQLite::Statement insert(db, "INSERT INTO hashes (content_hash, game_id) VALUES (:content_hash, :game_id)");

  GameIds games;
  while (replies.executeStep()) {
    const GameData data({.status = replies.getColumn(1).getInt(), .body = replies.getColumn(2).getString()});
    if (!data.valid()) {
      continue;
    }

    insert.bind(":content_hash", replies.getColumn(0).getString());
    insert.bind(":game_id", static_cast<int64_t>(data.game().id));
    insert.exec();
    insert.reset();
    games.insert(data.game().id);
  }

  for (const auto gameId : games) {
    refreshGame(db, gameId);
  }
}

GameIds gamesWithUnsentHardcore(const SQLite::Database &db, const std::optional<int64_t> sessionId) {
  SQLite::Statement query(db, std::string("SELECT DISTINCT s.game_id FROM unlock_log l "
                                          "JOIN achievements a ON a.id = l.achievement_id "
                                          "JOIN sets s ON s.id = a.set_id "
                                          "WHERE l.hardcore = 1 AND l.sent_at IS NULL AND l.demoted_at IS NULL") +
                                  (sessionId ? " AND l.session_id = :session_id" : ""));
  if (sessionId) {
    query.bind(":session_id", *sessionId);
  }

  GameIds games;
  while (query.executeStep()) {
    games.insert(static_cast<unsigned>(query.getColumn(0).getInt64()));
  }
  return games;
}

void publishChanged(const GameIds &gameIds) {
  for (const auto gameId : gameIds) {
    EventDispatcher::instance().publish(AchievementDataChangedEvent{gameId});
  }
}

template <typename Work> GameIds onDataTables(SQLite::Database &db, Work &&work) {
  db.exec("SAVEPOINT data_tables");
  try {
    auto games = work();
    db.exec("RELEASE data_tables");
    return games;
  } catch (const std::exception &e) {
    spdlog::error("Failed to update what the screens show: {}", e.what());
    db.exec("ROLLBACK TO data_tables");
    db.exec("RELEASE data_tables");
    return {};
  }
}

} // namespace

SqliteAchievementRepository::SqliteAchievementRepository(const std::string &dbPath) {
  m_db = std::make_unique<SQLite::Database>(dbPath, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE, BUSY_TIMEOUT_MS);

  const std::vector<migrations::Migration> schema = {{1,
                                                      [this] {
                                                        m_db->exec(R"(
           CREATE TABLE server_replies (
               type         TEXT    NOT NULL,
               username     TEXT    NOT NULL DEFAULT '' COLLATE NOCASE,
               content_hash TEXT    NOT NULL DEFAULT '',
               status       INTEGER NOT NULL,
               body         TEXT    NOT NULL,
               received_at  INTEGER NOT NULL,
               saved_order  INTEGER NOT NULL,
               PRIMARY KEY (type, username, content_hash)
           );

           CREATE TABLE unlock_log (
               id             INTEGER PRIMARY KEY,
               username       TEXT    NOT NULL COLLATE NOCASE,
               achievement_id INTEGER NOT NULL,
               content_hash   TEXT    NOT NULL,
               hardcore       INTEGER NOT NULL,
               session_id     INTEGER NOT NULL,
               unlocked_at    INTEGER NOT NULL,
               sent_at        INTEGER,
               sent_order     INTEGER,
               result         TEXT,
               demoted_at     INTEGER
           );

           CREATE INDEX unlock_log_unsent ON unlock_log (username, id) WHERE sent_at IS NULL;
           CREATE INDEX unlock_log_by_achievement ON unlock_log (achievement_id);
         )");
                                                      }},
                                                     {2,
                                                      [this] {
                                                        m_db->exec(DATA_TABLES);
                                                        onDataTables(*m_db, [this] {
                                                          buildDataTables(*m_db);
                                                          return GameIds{};
                                                        });
                                                      }}};

  try {
    m_db->exec("PRAGMA secure_delete = ON");

    m_db->exec("PRAGMA journal_mode = WAL");
    m_db->exec("PRAGMA synchronous = NORMAL");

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

  GameIds changed;
  {
    const std::lock_guard lock(m_mutex);
    try {
      SQLite::Transaction transaction(*m_db);

      SQLite::Statement query(*m_db,
                              "INSERT OR REPLACE INTO server_replies "
                              "(type, username, content_hash, status, body, received_at, saved_order) "
                              "VALUES (:type, :username, :content_hash, :status, :body, :received_at, :saved_order)");
      query.bind(":type", key->type);
      query.bind(":username", key->username);
      query.bind(":content_hash", key->contentHash);
      query.bind(":status", response.status);
      query.bind(":body", request.type == RequestType::Login ? body.dump() : response.body);
      query.bind(":received_at", unixNow());
      query.bind(":saved_order", ++m_lastWriteOrder);
      query.exec();

      auto refreshed = onDataTables(*m_db, [&] {
        if (request.type == RequestType::AchievementSets) {
          return refreshHash(*m_db, key->contentHash);
        }

        GameIds games;
        if (request.type == RequestType::StartSession) {
          if (const auto game = gameOfHash(*m_db, key->contentHash)) {
            refreshGame(*m_db, *game);
            games.insert(*game);
          }
        }
        return games;
      });

      transaction.commit();
      changed = std::move(refreshed);
    } catch (const std::exception &e) {
      spdlog::error("Failed to save server response: {}", e.what());
    }
  }
  publishChanged(changed);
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

std::optional<SavedSession> SqliteAchievementRepository::latestSession(const std::string &username,
                                                                       const unsigned setId) const {
  const std::lock_guard lock(m_mutex);
  try {
    return findLatestSession(*m_db, username, setId);
  } catch (const std::exception &e) {
    spdlog::error("Failed to retrieve the latest session for a set: {}", e.what());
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

  int64_t entryId = 0;
  GameIds changed;
  {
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

      SQLite::Transaction transaction(*m_db);
      const auto unlockedAt = unixNow();

      SQLite::Statement insert(*m_db, "INSERT INTO unlock_log "
                                      "(username, achievement_id, content_hash, hardcore, session_id, unlocked_at) "
                                      "VALUES (:username, :achievement_id, :content_hash, :hardcore, :session_id, "
                                      ":unlocked_at)");
      insert.bind(":username", username);
      insert.bind(":achievement_id", static_cast<int64_t>(*achievementId));
      insert.bind(":content_hash", paramOf(params, PARAM_GAME_HASH));
      insert.bind(":hardcore", hardcore ? 1 : 0);
      insert.bind(":session_id", sessionId);
      insert.bind(":unlocked_at", unlockedAt);
      insert.exec();
      entryId = m_db->getLastInsertRowid();

      auto shown = onDataTables(*m_db, [&] {
        SQLite::Statement show(*m_db,
                               "INSERT INTO user_unlocks (username, achievement_id, earned_at, earned_hardcore_at) "
                               "SELECT :username, id, :earned_at, :earned_hardcore_at FROM achievements "
                               "WHERE id = :achievement_id "
                               "ON CONFLICT (username, achievement_id) DO UPDATE SET "
                               "earned_at = MIN(earned_at, excluded.earned_at), "
                               "earned_hardcore_at = COALESCE(MIN(earned_hardcore_at, excluded.earned_hardcore_at), "
                               "earned_hardcore_at, excluded.earned_hardcore_at)");
        show.bind(":username", username);
        show.bind(":achievement_id", static_cast<int64_t>(*achievementId));
        show.bind(":earned_at", unlockedAt);
        if (hardcore) {
          show.bind(":earned_hardcore_at", unlockedAt);
        } else {
          show.bind(":earned_hardcore_at");
        }

        GameIds games;
        if (show.exec() > 0) {
          if (const auto game = gameOfAchievement(*m_db, *achievementId)) {
            games.insert(*game);
          }
        }
        return games;
      });

      transaction.commit();
      changed = std::move(shown);
    } catch (const std::exception &e) {
      spdlog::error("Failed to record unlock log entry: {}", e.what());
      return std::nullopt;
    }
  }
  publishChanged(changed);
  return entryId;
}

bool SqliteAchievementRepository::recordResult(const int64_t entryId, const HttpResponse &response) {
  const auto body = nlohmann::json::parse(response.body, nullptr, false);
  if (!settlesTheUnlock(response.status, body)) {
    return false;
  }

  const auto error = textIn(body, "Error");
  const bool accepted = flagIn(body, "Success") || error.starts_with(ALREADY_UNLOCKED);

  GameIds changed;
  {
    const std::lock_guard lock(m_mutex);
    try {
      SQLite::Transaction transaction(*m_db, SQLite::TransactionBehavior::IMMEDIATE);

      SQLite::Statement entry(*m_db, "SELECT username, achievement_id FROM unlock_log WHERE id = :id");
      entry.bind(":id", entryId);
      if (!entry.executeStep()) {
        spdlog::error("No unlock log entry {} to record a result for", entryId);
        return false;
      }
      const auto username = entry.getColumn(0).getString();
      const auto achievementId = entry.getColumn(1).getInt64();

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

      auto refreshed = onDataTables(*m_db, [&] {
        GameIds games;
        if (const auto game = gameOfAchievement(*m_db, achievementId)) {
          if (!accepted) {
            refreshGame(*m_db, *game);
          }
          games.insert(*game);
        }
        return games;
      });

      transaction.commit();
      changed = std::move(refreshed);
    } catch (const std::exception &e) {
      spdlog::error("Failed to record unlock result: {}", e.what());
      return false;
    }
  }
  publishChanged(changed);
  return true;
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
  GameIds changed;
  {
    const std::lock_guard lock(m_mutex);
    try {
      SQLite::Transaction transaction(*m_db, SQLite::TransactionBehavior::IMMEDIATE);
      const auto games = onDataTables(*m_db, [&] { return gamesWithUnsentHardcore(*m_db, sessionId); });

      SQLite::Statement update(*m_db, "UPDATE unlock_log SET demoted_at = :demoted_at WHERE session_id = :session_id "
                                      "AND hardcore = 1 AND sent_at IS NULL AND demoted_at IS NULL");
      update.bind(":demoted_at", unixNow());
      update.bind(":session_id", sessionId);
      update.exec();

      auto refreshed = onDataTables(*m_db, [&] {
        for (const auto gameId : games) {
          refreshGame(*m_db, gameId);
        }
        return games;
      });

      transaction.commit();
      changed = std::move(refreshed);
    } catch (const std::exception &e) {
      spdlog::error("Failed to demote the session's unlocks: {}", e.what());
    }
  }
  publishChanged(changed);
}

void SqliteAchievementRepository::demoteAll() {
  GameIds changed;
  {
    const std::lock_guard lock(m_mutex);
    try {
      SQLite::Transaction transaction(*m_db);
      const auto games = onDataTables(*m_db, [&] { return gamesWithUnsentHardcore(*m_db, std::nullopt); });

      SQLite::Statement update(*m_db, "UPDATE unlock_log SET demoted_at = :demoted_at "
                                      "WHERE hardcore = 1 AND sent_at IS NULL AND demoted_at IS NULL");
      update.bind(":demoted_at", unixNow());
      update.exec();

      auto refreshed = onDataTables(*m_db, [&] {
        for (const auto gameId : games) {
          refreshGame(*m_db, gameId);
        }
        return games;
      });

      transaction.commit();
      changed = std::move(refreshed);
    } catch (const std::exception &e) {
      spdlog::error("Failed to demote unsent unlocks: {}", e.what());
    }
  }
  publishChanged(changed);
}

bool SqliteAchievementRepository::saveProgress(const std::string &username,
                                               const std::map<uint32_t, Progress> &progress) {
  GameIds changed;
  {
    const std::lock_guard lock(m_mutex);
    try {
      SQLite::Transaction transaction(*m_db);
      const auto savedAt = unixNow();

      SQLite::Statement save(*m_db, "INSERT INTO progress (username, achievement_id, value, target, text, saved_at) "
                                    "VALUES (:username, :achievement_id, :value, :target, :text, :saved_at) "
                                    "ON CONFLICT (username, achievement_id) DO UPDATE SET value = excluded.value, "
                                    "target = excluded.target, text = excluded.text, saved_at = excluded.saved_at");
      for (const auto &[achievementId, saved] : progress) {
        save.bind(":username", username);
        save.bind(":achievement_id", static_cast<int64_t>(achievementId));
        save.bind(":value", static_cast<int64_t>(saved.value));
        save.bind(":target", static_cast<int64_t>(saved.target));
        save.bind(":text", saved.text);
        save.bind(":saved_at", savedAt);
        save.exec();
        save.reset();
      }

      auto games = onDataTables(*m_db, [&] {
        GameIds touched;
        for (const auto &[achievementId, saved] : progress) {
          if (const auto game = gameOfAchievement(*m_db, achievementId)) {
            touched.insert(*game);
          }
        }
        return touched;
      });

      transaction.commit();
      changed = std::move(games);
    } catch (const std::exception &e) {
      spdlog::error("Failed to save achievement progress: {}", e.what());
      return false;
    }
  }
  publishChanged(changed);
  return true;
}

std::optional<GameSummary> SqliteAchievementRepository::getGameSummary(const std::string &username,
                                                                       const std::string &contentHash) const {
  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement game(*m_db, "SELECT g.id, g.title, g.icon_url FROM hashes h JOIN games g ON g.id = h.game_id "
                                  "WHERE h.content_hash = :content_hash");
    game.bind(":content_hash", contentHash);
    if (!game.executeStep()) {
      return std::nullopt;
    }

    GameSummary summary{.gameId = static_cast<unsigned>(game.getColumn(0).getInt64()),
                        .title = game.getColumn(1).getString(),
                        .iconUrl = game.getColumn(2).getString()};

    SQLite::Statement sets(*m_db, "SELECT s.id, s.type, s.title, s.icon_url, "
                                  "COUNT(a.id), IFNULL(SUM(a.points), 0), "
                                  "COUNT(u.earned_at), IFNULL(SUM(IIF(u.earned_at IS NULL, 0, a.points)), 0), "
                                  "COUNT(u.earned_hardcore_at), "
                                  "IFNULL(SUM(IIF(u.earned_hardcore_at IS NULL, 0, a.points)), 0) "
                                  "FROM hash_sets hs JOIN sets s ON s.id = hs.set_id "
                                  "LEFT JOIN achievements a ON a.set_id = s.id "
                                  "LEFT JOIN user_unlocks u ON u.achievement_id = a.id AND u.username = :username "
                                  "WHERE hs.content_hash = :content_hash "
                                  "GROUP BY s.id ORDER BY s.type <> :core, MIN(hs.position)");
    sets.bind(":username", username);
    sets.bind(":content_hash", contentHash);
    sets.bind(":core", RC_ACHIEVEMENT_SET_TYPE_CORE);

    while (sets.executeStep()) {
      summary.sets.push_back({.setId = static_cast<unsigned>(sets.getColumn(0).getInt64()),
                              .type = setTypeOf(sets.getColumn(1).getInt()),
                              .title = sets.getColumn(2).getString(),
                              .iconUrl = sets.getColumn(3).getString(),
                              .numAchievements = static_cast<unsigned>(sets.getColumn(4).getInt64()),
                              .numEarned = static_cast<unsigned>(sets.getColumn(6).getInt64()),
                              .numEarnedHardcore = static_cast<unsigned>(sets.getColumn(8).getInt64()),
                              .points = static_cast<unsigned>(sets.getColumn(5).getInt64()),
                              .pointsEarned = static_cast<unsigned>(sets.getColumn(7).getInt64()),
                              .pointsEarnedHardcore = static_cast<unsigned>(sets.getColumn(9).getInt64())});
    }
    return summary;
  } catch (const std::exception &e) {
    spdlog::error("Failed to read the game summary: {}", e.what());
    return std::nullopt;
  }
}

std::vector<AchievementInfo> SqliteAchievementRepository::getAchievements(const std::string &username,
                                                                          const unsigned setId) const {
  const std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "SELECT a.id, a.title, a.description, a.type, a.badge_url, a.badge_locked_url, "
                                   "a.points, a.rarity, a.rarity_hardcore, u.earned_at, u.earned_hardcore_at, "
                                   "p.value, p.target, p.text "
                                   "FROM achievements a "
                                   "LEFT JOIN user_unlocks u ON u.achievement_id = a.id AND u.username = :username "
                                   "LEFT JOIN progress p ON p.achievement_id = a.id AND p.username = :username "
                                   "WHERE a.set_id = :set_id ORDER BY a.display_order");
    query.bind(":username", username);
    query.bind(":set_id", static_cast<int64_t>(setId));

    std::vector<AchievementInfo> achievements;
    while (query.executeStep()) {
      AchievementInfo info{.id = static_cast<unsigned>(query.getColumn(0).getInt64()),
                           .setId = setId,
                           .title = query.getColumn(1).getString(),
                           .description = query.getColumn(2).getString(),
                           .type = query.getColumn(3).getString(),
                           .badgeUrl = query.getColumn(4).getString(),
                           .badgeLockedUrl = query.getColumn(5).getString(),
                           .points = static_cast<unsigned>(query.getColumn(6).getInt64()),
                           .rarity = static_cast<float>(query.getColumn(7).getDouble()),
                           .rarityHardcore = static_cast<float>(query.getColumn(8).getDouble())};
      if (!query.getColumn(9).isNull()) {
        info.earnedAt = timeOf(query.getColumn(9).getInt64());
      }
      if (!query.getColumn(10).isNull()) {
        info.earnedHardcoreAt = timeOf(query.getColumn(10).getInt64());
      }
      if (!query.getColumn(13).isNull()) {
        info.progress = Progress{.value = static_cast<unsigned>(query.getColumn(11).getInt64()),
                                 .target = static_cast<unsigned>(query.getColumn(12).getInt64()),
                                 .text = query.getColumn(13).getString()};
      }
      achievements.push_back(std::move(info));
    }
    return achievements;
  } catch (const std::exception &e) {
    spdlog::error("Failed to read the set's achievements: {}", e.what());
    return {};
  }
}

} // namespace firelight::achievements
