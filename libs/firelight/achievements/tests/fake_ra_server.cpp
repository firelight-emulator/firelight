#include "fake_ra_server.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include <iterator>
#include <nlohmann/json.hpp>
#include <ranges>
#include <sstream>
#include <stdexcept>

namespace firelight::achievements {

namespace {

constexpr auto HOLD_LIMIT = std::chrono::seconds(10);
constexpr int64_t CREATED_AT = 1700000000;

std::string decode(const std::string &text) {
  std::string decoded;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '+') {
      decoded += ' ';
    } else if (text[i] == '%' && i + 2 < text.size()) {
      decoded += static_cast<char>(std::strtol(text.substr(i + 1, 2).c_str(), nullptr, 16));
      i += 2;
    } else {
      decoded += text[i];
    }
  }
  return decoded;
}

std::string userKey(std::string username) {
  std::ranges::transform(username, username.begin(), [](const unsigned char c) { return std::tolower(c); });
  return username;
}

ServerCall callNamed(const std::string &name) {
  static const std::map<std::string, ServerCall> CALLS{{"login2", ServerCall::Login},
                                                       {"achievementsets", ServerCall::AchievementSets},
                                                       {"startsession", ServerCall::StartSession},
                                                       {"awardachievement", ServerCall::AwardAchievement},
                                                       {"ping", ServerCall::Ping},
                                                       {"submitlbentry", ServerCall::SubmitLeaderboardEntry}};
  const auto it = CALLS.find(name);
  return it == CALLS.end() ? ServerCall::Unknown : it->second;
}

const char *typeName(const SetType type) {
  switch (type) {
  case SetType::Core:
    return "core";
  case SetType::Bonus:
    return "bonus";
  case SetType::Specialty:
    return "specialty";
  case SetType::Exclusive:
    return "exclusive";
  case SetType::Challenge:
    return "challenge";
  }
  return "bonus";
}

HttpResponse reply(const int status, const nlohmann::json &body) { return {status, body.dump()}; }

HttpResponse refusal(const int status, const std::string &code, const std::string &error) {
  return reply(status, {{"Success", false}, {"Status", status}, {"Code", code}, {"Error", error}});
}

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

nlohmann::json achievementJson(const FakeAchievement &achievement) {
  const auto badge = std::format("{:05}", achievement.id);
  return {{"ID", achievement.id},
          {"Title", achievement.title.empty() ? std::format("Achievement {}", achievement.id) : achievement.title},
          {"Description", std::format("Description of achievement {}", achievement.id)},
          {"Flags", 3},
          {"Points", achievement.points},
          {"MemAddr", achievement.memAddr},
          {"Author", "Tester"},
          {"BadgeName", badge},
          {"Created", CREATED_AT},
          {"Modified", CREATED_AT},
          {"Type", achievement.type},
          {"Rarity", 50.0},
          {"RarityHardcore", 25.0},
          {"BadgeURL", std::format("https://media.retroachievements.org/Badge/{}.png", badge)},
          {"BadgeLockedURL", std::format("https://media.retroachievements.org/Badge/{}_lock.png", badge)}};
}

nlohmann::json warningAchievementJson() {
  return {{"ID", WARNING_ACHIEVEMENT_ID},
          {"Title", "Warning: Unknown Emulator"},
          {"Description", "Hardcore unlocks cannot be earned using this emulator."},
          {"Flags", 3},
          {"Points", 0},
          {"MemAddr", "1=1.300."},
          {"Author", ""},
          {"BadgeName", "00000"},
          {"Created", CREATED_AT},
          {"Modified", CREATED_AT},
          {"Type", nullptr},
          {"Rarity", 0.0},
          {"RarityHardcore", 0.0},
          {"BadgeURL", "https://media.retroachievements.org/Badge/00000.png"},
          {"BadgeLockedURL", "https://media.retroachievements.org/Badge/00000_lock.png"}};
}

} // namespace

std::map<std::string, std::string> parseForm(const std::string &body) {
  std::map<std::string, std::string> params;
  std::istringstream stream(body);
  std::string pair;
  while (std::getline(stream, pair, '&')) {
    if (const auto equals = pair.find('='); equals != std::string::npos) {
      params[decode(pair.substr(0, equals))] = decode(pair.substr(equals + 1));
    }
  }
  return params;
}

std::string ReceivedRequest::param(const std::string &key) const {
  const auto it = params.find(key);
  return it == params.end() ? "" : it->second;
}

GameBuilder &GameBuilder::set(const unsigned setId, const SetType type, std::string title) {
  const std::lock_guard lock(m_server.m_mutex);
  m_server.m_games.at(m_gameId).sets.push_back({.id = setId, .type = type, .title = std::move(title)});
  return *this;
}

GameBuilder &GameBuilder::achievement(const unsigned id, const unsigned points) {
  return achievement(FakeAchievement{.id = id, .points = points});
}

GameBuilder &GameBuilder::achievement(FakeAchievement achievement) {
  const std::lock_guard lock(m_server.m_mutex);
  auto &game = m_server.m_games.at(m_gameId);
  if (game.sets.empty()) {
    throw std::logic_error("Add a set to the game before its achievements");
  }

  if (achievement.memAddr.empty()) {
    achievement.triggerAddress = m_server.m_nextTriggerAddress++;
    achievement.memAddr = std::format("0xH{:04x}=1", achievement.triggerAddress);
  }

  game.sets.back().achievements.push_back(std::move(achievement));
  return *this;
}

GameBuilder &GameBuilder::hash(const std::string &hash) {
  std::vector<unsigned> setIds;
  {
    const std::lock_guard lock(m_server.m_mutex);
    for (const auto &set : m_server.m_games.at(m_gameId).sets) {
      if (set.type == SetType::Core || set.type == SetType::Bonus) {
        setIds.push_back(set.id);
      }
    }
  }
  return this->hash(hash, std::move(setIds));
}

GameBuilder &GameBuilder::hash(const std::string &hash, std::vector<unsigned> setIds) {
  const std::lock_guard lock(m_server.m_mutex);
  m_server.m_games.at(m_gameId).setsByHash[hash] = std::move(setIds);
  return *this;
}

FakeRaServer::~FakeRaServer() { releaseRequests(); }

void FakeRaServer::addUser(FakeUser user) {
  if (user.token.empty()) {
    user.token = "token-" + user.username;
  }

  const std::lock_guard lock(m_mutex);
  m_users[userKey(user.username)] = std::move(user);
}

GameBuilder FakeRaServer::addGame(const unsigned gameId, std::string title, const unsigned consoleId) {
  {
    const std::lock_guard lock(m_mutex);
    m_games[gameId] = FakeGame{.id = gameId, .title = std::move(title), .consoleId = consoleId};
  }
  return {*this, gameId};
}

void FakeRaServer::giveUnlock(const std::string &username, const unsigned achievementId, const bool hardcore) {
  const std::lock_guard lock(m_mutex);
  m_unlocks[userKey(username)][achievementId] = {.hardcore = hardcore, .when = CREATED_AT};
}

void FakeRaServer::expireToken(const std::string &username) {
  const std::lock_guard lock(m_mutex);
  m_users.at(userKey(username)).tokenExpired = true;
}

void FakeRaServer::ban(const std::string &username) {
  const std::lock_guard lock(m_mutex);
  m_users.at(userKey(username)).banned = true;
}

void FakeRaServer::allowHardcore(const bool allowed) {
  const std::lock_guard lock(m_mutex);
  m_hardcoreAllowed = allowed;
}

void FakeRaServer::resetUnlock(const std::string &username, const unsigned achievementId) {
  const std::lock_guard lock(m_mutex);
  auto &unlocks = m_unlocks[userKey(username)];
  const auto it = unlocks.find(achievementId);
  if (it == unlocks.end()) {
    return;
  }

  auto &user = m_users.at(userKey(username));
  const auto found = find(achievementId);
  const auto points = found.achievement ? found.achievement->points : 0;
  (it->second.hardcore ? user.score : user.softcoreScore) -= points;
  unlocks.erase(it);
}

FakeUser FakeRaServer::user(const std::string &username) const {
  const std::lock_guard lock(m_mutex);
  return m_users.at(userKey(username));
}

std::string FakeRaServer::tokenOf(const std::string &username) const { return user(username).token; }

unsigned FakeRaServer::pointsOf(const unsigned achievementId) const {
  const std::lock_guard lock(m_mutex);
  const auto found = find(achievementId);
  if (!found.achievement) {
    throw std::out_of_range(std::format("No achievement {} on the server", achievementId));
  }
  return found.achievement->points;
}

unsigned FakeRaServer::triggerAddress(const unsigned achievementId) const {
  const std::lock_guard lock(m_mutex);
  const auto found = find(achievementId);
  if (!found.achievement || found.achievement->triggerAddress == 0) {
    throw std::out_of_range(std::format("Achievement {} has no trigger address", achievementId));
  }
  return found.achievement->triggerAddress;
}

std::map<unsigned, ServerUnlock> FakeRaServer::unlocksOf(const std::string &username) const {
  const std::lock_guard lock(m_mutex);
  const auto it = m_unlocks.find(userKey(username));
  return it == m_unlocks.end() ? std::map<unsigned, ServerUnlock>{} : it->second;
}

void FakeRaServer::disconnect() {
  const std::lock_guard lock(m_mutex);
  m_connected = false;
}

void FakeRaServer::reconnect() {
  const std::lock_guard lock(m_mutex);
  m_connected = true;
  m_disconnectAt.reset();
}

void FakeRaServer::disconnectAt(const ServerCall call) {
  const std::lock_guard lock(m_mutex);
  m_disconnectAt = call;
}

bool FakeRaServer::isConnected() const {
  const std::lock_guard lock(m_mutex);
  return m_connected;
}

void FakeRaServer::respondTo(const ServerCall call, HttpResponse response) {
  const std::lock_guard lock(m_mutex);
  m_responses[call] = std::move(response);
}

void FakeRaServer::holdRequests() {
  const std::lock_guard lock(m_mutex);
  m_holding = true;
}

void FakeRaServer::releaseRequests() {
  {
    const std::lock_guard lock(m_mutex);
    m_holding = false;
  }
  m_changed.notify_all();
}

bool FakeRaServer::waitForHeldRequest(const ServerCall call, const std::chrono::milliseconds timeout) const {
  std::unique_lock lock(m_mutex);
  return m_changed.wait_for(lock, timeout, [&] { return std::ranges::contains(m_held, call); });
}

std::vector<ReceivedRequest> FakeRaServer::requests() const {
  const std::lock_guard lock(m_mutex);
  return m_requests;
}

std::vector<ReceivedRequest> FakeRaServer::requests(const ServerCall call) const {
  const std::lock_guard lock(m_mutex);
  std::vector<ReceivedRequest> matching;
  std::ranges::copy_if(m_requests, std::back_inserter(matching),
                       [call](const ReceivedRequest &request) { return request.call == call; });
  return matching;
}

std::vector<ReceivedAward> FakeRaServer::awards() const {
  const std::lock_guard lock(m_mutex);
  return m_awards;
}

bool FakeRaServer::waitForRequests(const ServerCall call, const std::size_t count,
                                   const std::chrono::milliseconds timeout) const {
  std::unique_lock lock(m_mutex);
  return m_changed.wait_for(lock, timeout, [&] {
    return static_cast<std::size_t>(std::ranges::count(m_requests, call, &ReceivedRequest::call)) >= count;
  });
}

bool FakeRaServer::waitForAwards(const std::size_t count, const std::chrono::milliseconds timeout) const {
  std::unique_lock lock(m_mutex);
  return m_changed.wait_for(lock, timeout, [&] { return m_awards.size() >= count; });
}

bool FakeRaServer::waitForUnanswered(const ServerCall call, const std::size_t count,
                                     const std::chrono::milliseconds timeout) const {
  std::unique_lock lock(m_mutex);
  return m_changed.wait_for(lock, timeout,
                            [&] { return static_cast<std::size_t>(std::ranges::count(m_unanswered, call)) >= count; });
}

HttpResponse FakeRaServer::post(const std::string &url, const std::string &body, const std::string &,
                                const std::string &userAgent) {
  ReceivedRequest request{.url = url, .body = body, .params = parseForm(body)};
  request.call = callNamed(request.param("r"));

  std::unique_lock lock(m_mutex);
  if (m_disconnectAt == request.call) {
    m_connected = false;
    m_disconnectAt.reset();
  }

  if (m_holding) {
    m_held.push_back(request.call);
    m_changed.notify_all();
    m_changed.wait_for(lock, HOLD_LIMIT, [this] { return !m_holding; });
    m_held.erase(std::ranges::find(m_held, request.call));
  }

  if (!m_connected) {
    m_unanswered.push_back(request.call);
    m_changed.notify_all();
    return {};
  }

  m_requests.push_back(request);
  const auto override = m_responses.find(request.call);
  auto response = override != m_responses.end() ? override->second : answer(request);
  m_changed.notify_all();
  return response;
}

HttpResponse FakeRaServer::answer(const ReceivedRequest &request) {
  if (request.call == ServerCall::Login) {
    return login(request);
  }

  if (request.call == ServerCall::Unknown) {
    return refusal(400, "invalid_parameter", "Unknown request");
  }

  if (const auto refused = checkToken(request)) {
    return *refused;
  }

  switch (request.call) {
  case ServerCall::AchievementSets:
    return achievementSets(request);
  case ServerCall::StartSession:
    return startSession(request);
  case ServerCall::AwardAchievement:
    return awardAchievement(request);
  default:
    return reply(200, {{"Success", true}});
  }
}

std::optional<HttpResponse> FakeRaServer::checkToken(const ReceivedRequest &request) const {
  const auto user = m_users.find(userKey(request.param("u")));
  if (user == m_users.end() || user->second.token != request.param("t")) {
    return refusal(401, "invalid_credentials", "Invalid user/token combination.");
  }
  if (user->second.tokenExpired) {
    return refusal(401, "expired_token", "The access token has expired. Please log in again.");
  }
  if (user->second.banned) {
    return refusal(403, "access_denied", "Access denied.");
  }
  return std::nullopt;
}

HttpResponse FakeRaServer::login(const ReceivedRequest &request) {
  const auto it = m_users.find(userKey(request.param("u")));

  if (request.params.contains("p")) {
    if (it == m_users.end() || it->second.password != request.param("p")) {
      return refusal(401, "invalid_credentials", "Invalid user/password combination. Please try again.");
    }
    if (it->second.banned) {
      return refusal(403, "access_denied", "Access denied.");
    }
    if (it->second.tokenExpired) {
      it->second.token += "-renewed";
      it->second.tokenExpired = false;
    }
  } else if (const auto refused = checkToken(request)) {
    return *refused;
  }

  const auto &user = it->second;
  return reply(200, {{"Success", true},
                     {"User", user.username},
                     {"Token", user.token},
                     {"Score", user.score},
                     {"SoftcoreScore", user.softcoreScore},
                     {"Messages", 0},
                     {"AvatarUrl", std::format("https://media.retroachievements.org/UserPic/{}.png", user.username)}});
}

HttpResponse FakeRaServer::achievementSets(const ReceivedRequest &request) const {
  const auto hash = request.param("m");
  const auto *game = gameWithHash(hash);
  if (!game) {
    return refusal(404, "not_found", "Unknown game");
  }

  auto sets = nlohmann::json::array();
  for (const auto *set : setsLoadedBy(*game, hash)) {
    auto achievements = nlohmann::json::array();
    for (const auto &achievement : set->achievements) {
      achievements.push_back(achievementJson(achievement));
    }

    sets.push_back({{"AchievementSetId", set->id},
                    {"GameId", game->id},
                    {"Title", set->title.empty() ? nlohmann::json(nullptr) : nlohmann::json(set->title)},
                    {"Type", typeName(set->type)},
                    {"ImageIconUrl", std::format("https://media.retroachievements.org/Images/{:06}.png", set->id)},
                    {"Achievements", achievements},
                    {"Leaderboards", nlohmann::json::array()}});
  }
  if (!m_hardcoreAllowed && !sets.empty()) {
    auto &first = sets[0]["Achievements"];
    first.insert(first.begin(), warningAchievementJson());
  }

  return reply(200, {{"Success", true},
                     {"GameId", game->id},
                     {"Title", game->title},
                     {"ConsoleId", game->consoleId},
                     {"ImageIconUrl", std::format("https://media.retroachievements.org/Images/{:06}.png", game->id)},
                     {"RichPresenceGameId", game->id},
                     {"RichPresencePatch", ""},
                     {"Sets", sets}});
}

HttpResponse FakeRaServer::startSession(const ReceivedRequest &request) {
  const auto hash = request.param("m");
  const FakeGame *game = gameWithHash(hash);
  if (!game) {
    const auto it = m_games.find(static_cast<unsigned>(std::strtoul(request.param("g").c_str(), nullptr, 10)));
    game = it == m_games.end() ? nullptr : &it->second;
  }

  auto hardcoreUnlocks = nlohmann::json::array();
  auto softcoreUnlocks = nlohmann::json::array();
  if (game) {
    const auto &unlocks = m_unlocks[userKey(request.param("u"))];
    for (const auto *set : setsLoadedBy(*game, hash)) {
      for (const auto &achievement : set->achievements) {
        if (const auto unlock = unlocks.find(achievement.id); unlock != unlocks.end()) {
          (unlock->second.hardcore ? hardcoreUnlocks : softcoreUnlocks)
              .push_back({{"ID", achievement.id}, {"When", unlock->second.when}});
        }
      }
    }
  }
  if (!m_hardcoreAllowed) {
    softcoreUnlocks.push_back({{"ID", WARNING_ACHIEVEMENT_ID}, {"When", unixNow()}});
  }

  return reply(200, {{"Success", true},
                     {"HardcoreUnlocks", hardcoreUnlocks},
                     {"Unlocks", softcoreUnlocks},
                     {"ServerNow", unixNow()}});
}

HttpResponse FakeRaServer::awardAchievement(const ReceivedRequest &request) {
  const auto id = static_cast<unsigned>(std::strtoul(request.param("a").c_str(), nullptr, 10));
  const bool asked = request.param("h") == "1";

  ReceivedAward award{.achievementId = id, .hardcore = asked, .hash = request.param("m")};
  if (request.params.contains("o")) {
    award.secondsSinceUnlock = static_cast<unsigned>(std::strtoul(request.param("o").c_str(), nullptr, 10));
  }
  m_awards.push_back(award);

  const auto found = find(id);
  if (!found.achievement) {
    return reply(200, {{"Success", false}, {"Error", "Achievement not found"}});
  }

  const bool hardcore = asked && m_hardcoreAllowed;
  auto &user = m_users.at(userKey(request.param("u")));
  auto &unlocks = m_unlocks[userKey(user.username)];
  const auto points = found.achievement->points;
  const auto existing = unlocks.find(id);
  const bool already = existing != unlocks.end() && (!hardcore || existing->second.hardcore);

  if (!already && existing != unlocks.end()) {
    existing->second.hardcore = true;
    user.softcoreScore -= points;
    user.score += points;
  } else if (!already) {
    unlocks[id] = {.hardcore = hardcore, .when = unixNow()};
    (hardcore ? user.score : user.softcoreScore) += points;
  }

  nlohmann::json body{{"Success", !already},
                      {"Score", user.score},
                      {"SoftcoreScore", user.softcoreScore},
                      {"AchievementID", id},
                      {"AchievementsRemaining", remainingIn(*found.set, user.username, hardcore)}};
  if (already) {
    body["Error"] = hardcore ? "User already has hardcore and regular achievements awarded."
                             : "User already has this achievement awarded.";
  }
  return reply(200, body);
}

FakeRaServer::Found FakeRaServer::find(const unsigned achievementId) const {
  for (const auto &game : m_games | std::views::values) {
    for (const auto &set : game.sets) {
      for (const auto &achievement : set.achievements) {
        if (achievement.id == achievementId) {
          return {&game, &set, &achievement};
        }
      }
    }
  }
  return {};
}

const FakeGame *FakeRaServer::gameWithHash(const std::string &hash) const {
  for (const auto &game : m_games | std::views::values) {
    if (game.setsByHash.contains(hash)) {
      return &game;
    }
  }
  return nullptr;
}

std::vector<const FakeSet *> FakeRaServer::setsLoadedBy(const FakeGame &game, const std::string &hash) const {
  std::vector<const FakeSet *> sets;
  const auto ids = game.setsByHash.find(hash);
  for (const auto &set : game.sets) {
    if (ids == game.setsByHash.end() || std::ranges::contains(ids->second, set.id)) {
      sets.push_back(&set);
    }
  }
  return sets;
}

unsigned FakeRaServer::remainingIn(const FakeSet &set, const std::string &username, const bool hardcore) const {
  const auto it = m_unlocks.find(userKey(username));
  return static_cast<unsigned>(std::ranges::count_if(set.achievements, [&](const FakeAchievement &achievement) {
    if (it == m_unlocks.end()) {
      return true;
    }
    const auto unlock = it->second.find(achievement.id);
    return unlock == it->second.end() || (hardcore && !unlock->second.hardcore);
  }));
}

} // namespace firelight::achievements
