#pragma once

#include <firelight/achievements/types.hpp>
#include <firelight/http_client.hpp>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace firelight::achievements {

enum class ServerCall { Login, AchievementSets, StartSession, AwardAchievement, Ping, SubmitLeaderboardEntry, Unknown };

struct FakeAchievement {
  unsigned id = 0;
  unsigned points = 5;
  std::string title;
  std::string memAddr;
  std::string type;
  unsigned triggerAddress = 0;
};

struct FakeSet {
  unsigned id = 0;
  SetType type = SetType::Core;
  std::string title;
  std::vector<FakeAchievement> achievements;
};

struct FakeGame {
  unsigned id = 0;
  std::string title;
  unsigned consoleId = 0;
  std::vector<FakeSet> sets;
  std::map<std::string, std::vector<unsigned>> setsByHash;
};

struct FakeUser {
  std::string username;
  std::string password;
  std::string token;
  unsigned score = 0;
  unsigned softcoreScore = 0;
  bool tokenExpired = false;
  bool banned = false;
};

inline constexpr unsigned WARNING_ACHIEVEMENT_ID = 101000001;

struct ServerUnlock {
  bool hardcore = false;
  int64_t when = 0;
};

std::map<std::string, std::string> parseForm(const std::string &body);

struct ReceivedRequest {
  ServerCall call = ServerCall::Unknown;
  std::string url;
  std::string body;
  std::map<std::string, std::string> params;

  [[nodiscard]] std::string param(const std::string &key) const;
};

struct ReceivedAward {
  unsigned achievementId = 0;
  bool hardcore = false;
  std::string hash;
  std::optional<unsigned> secondsSinceUnlock;
};

class FakeRaServer;

class GameBuilder {
public:
  GameBuilder(FakeRaServer &server, unsigned gameId) : m_server(server), m_gameId(gameId) {}

  GameBuilder &set(unsigned setId, SetType type, std::string title = {});
  GameBuilder &achievement(unsigned id, unsigned points);
  GameBuilder &achievement(FakeAchievement achievement);
  GameBuilder &hash(const std::string &hash);
  GameBuilder &hash(const std::string &hash, std::vector<unsigned> setIds);

private:
  FakeRaServer &m_server;
  unsigned m_gameId;
};

class FakeRaServer final : public IHttpClient {
public:
  static constexpr std::chrono::milliseconds WAIT{2000};

  ~FakeRaServer() override;

  void addUser(FakeUser user);
  GameBuilder addGame(unsigned gameId, std::string title, unsigned consoleId = 7);

  void giveUnlock(const std::string &username, unsigned achievementId, bool hardcore);
  void expireToken(const std::string &username);
  void ban(const std::string &username);
  void allowHardcore(bool allowed);
  void resetUnlock(const std::string &username, unsigned achievementId);

  [[nodiscard]] FakeUser user(const std::string &username) const;
  [[nodiscard]] std::string tokenOf(const std::string &username) const;
  [[nodiscard]] unsigned pointsOf(unsigned achievementId) const;
  [[nodiscard]] unsigned triggerAddress(unsigned achievementId) const;
  [[nodiscard]] std::map<unsigned, ServerUnlock> unlocksOf(const std::string &username) const;

  void disconnect();
  void reconnect();
  void disconnectAt(ServerCall call);
  [[nodiscard]] bool isConnected() const;
  void respondTo(ServerCall call, HttpResponse response);

  void holdRequests();
  void releaseRequests();
  [[nodiscard]] bool waitForHeldRequest(ServerCall call, std::chrono::milliseconds timeout = WAIT) const;

  [[nodiscard]] std::vector<ReceivedRequest> requests() const;
  [[nodiscard]] std::vector<ReceivedRequest> requests(ServerCall call) const;
  [[nodiscard]] std::vector<ReceivedAward> awards() const;
  [[nodiscard]] bool waitForRequests(ServerCall call, std::size_t count,
                                     std::chrono::milliseconds timeout = WAIT) const;
  [[nodiscard]] bool waitForAwards(std::size_t count, std::chrono::milliseconds timeout = WAIT) const;
  [[nodiscard]] bool waitForUnanswered(ServerCall call, std::size_t count = 1,
                                       std::chrono::milliseconds timeout = WAIT) const;

  HttpResponse post(const std::string &url, const std::string &body, const std::string &contentType,
                    const std::string &userAgent) override;

private:
  friend class GameBuilder;

  struct Found {
    const FakeGame *game = nullptr;
    const FakeSet *set = nullptr;
    const FakeAchievement *achievement = nullptr;
  };

  HttpResponse answer(const ReceivedRequest &request);
  HttpResponse login(const ReceivedRequest &request);
  HttpResponse achievementSets(const ReceivedRequest &request) const;
  HttpResponse startSession(const ReceivedRequest &request);
  HttpResponse awardAchievement(const ReceivedRequest &request);
  std::optional<HttpResponse> checkToken(const ReceivedRequest &request) const;

  [[nodiscard]] Found find(unsigned achievementId) const;
  [[nodiscard]] const FakeGame *gameWithHash(const std::string &hash) const;
  [[nodiscard]] std::vector<const FakeSet *> setsLoadedBy(const FakeGame &game, const std::string &hash) const;
  [[nodiscard]] unsigned remainingIn(const FakeSet &set, const std::string &username, bool hardcore) const;

  mutable std::mutex m_mutex;
  mutable std::condition_variable m_changed;

  std::map<std::string, FakeUser> m_users;
  std::map<unsigned, FakeGame> m_games;
  std::map<std::string, std::map<unsigned, ServerUnlock>> m_unlocks;
  unsigned m_nextTriggerAddress = 0x10;
  bool m_hardcoreAllowed = true;

  bool m_connected = true;
  std::optional<ServerCall> m_disconnectAt;
  std::map<ServerCall, HttpResponse> m_responses;
  bool m_holding = false;
  std::vector<ServerCall> m_held;

  std::vector<ReceivedRequest> m_requests;
  std::vector<ServerCall> m_unanswered;
  std::vector<ReceivedAward> m_awards;
};

} // namespace firelight::achievements
