#pragma once

#include "achievements_test.hpp"

#include <atomic>
#include <constants.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <request.hpp>
#include <sqlite_achievement_repository.hpp>
#include <string>

namespace firelight::achievements {

inline const std::string SOMEONE_ELSE = "Someone";
inline const std::string STORED_TOKEN = "token-from-the-store";
inline const std::string OTHER_HASH = "22222222222222222222222222222222";
inline constexpr int64_t SESSION_ID = 1;

inline nlohmann::json parseReply(const HttpResponse &response) {
  auto body = nlohmann::json::parse(response.body, nullptr, false);
  return body.is_object() ? body : nlohmann::json::object();
}

inline bool succeeded(const HttpResponse &response) {
  return response.status == 200 && parseReply(response).value("Success", false);
}

class RepositoryTest : public testing::Test {
protected:
  RepositoryTest() {
    static std::atomic_int counter{0};
    m_dir =
        std::filesystem::temp_directory_path() /
        ("fl_achievements_repository_test_" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++));
    std::filesystem::create_directories(m_dir);

    addTestContent(server);
    server.addUser({.username = SOMEONE_ELSE, .password = "letmein"});
  }

  ~RepositoryTest() override {
    m_repository.reset();
    std::error_code ec;
    std::filesystem::remove_all(m_dir, ec);
  }

  SqliteAchievementRepository &repository() {
    if (!m_repository) {
      m_repository = std::make_unique<SqliteAchievementRepository>(databasePath().string());
    }
    return *m_repository;
  }

  void closeRepository() { m_repository.reset(); }

  void reopen() {
    closeRepository();
    repository();
  }

  [[nodiscard]] std::filesystem::path databasePath() const { return m_dir / "achievements.db"; }

  std::string databaseBytes() {
    closeRepository();
    std::ifstream file(databasePath(), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  }

  Request passwordSignInRequest(const std::string &username = USERNAME, const std::string &password = PASSWORD) const {
    return request(RequestType::Login, "login2", {{"u", username}, {"p", password}});
  }

  Request tokenSignInRequest(const std::string &username = USERNAME) const {
    return request(RequestType::Login, "login2", {{"u", username}, {"t", server.tokenOf(username)}});
  }

  Request gameDataRequest(const std::string &hash = GAME_HASH, const std::string &username = USERNAME,
                          const std::string &token = {}) const {
    return request(RequestType::AchievementSets, "achievementsets",
                   {{"u", username}, {"t", tokenOr(username, token)}, {"m", hash}});
  }

  Request sessionRequest(const std::string &hash = GAME_HASH, const std::string &username = USERNAME,
                         const std::string &token = {}) const {
    return request(RequestType::StartSession, "startsession",
                   {{"u", username}, {"t", tokenOr(username, token)}, {"g", std::to_string(GAME_ID)}, {"m", hash}});
  }

  Request awardRequest(const unsigned achievementId, const bool hardcore, const std::string &hash = GAME_HASH,
                       const std::string &username = USERNAME) const {
    return request(RequestType::AwardAchievement, "awardachievement",
                   {{"u", username},
                    {"t", server.tokenOf(username)},
                    {"a", std::to_string(achievementId)},
                    {"h", hardcore ? "1" : "0"},
                    {"m", hash}});
  }

  HttpResponse ask(const Request &request) {
    return server.post(request.url, request.body, request.contentType, USER_AGENT);
  }

  HttpResponse askAndSave(const Request &request) {
    auto reply = ask(request);
    repository().saveResponse(request, reply);
    return reply;
  }

  std::optional<int64_t> logUnlock(const Request &award, const int64_t sessionId = SESSION_ID) {
    return repository().record(award, sessionId);
  }

  HttpResponse sendUnlock(const Request &award) {
    const auto entry = logUnlock(award);
    EXPECT_TRUE(entry.has_value());
    auto reply = ask(award);
    if (entry) {
      repository().recordResult(*entry, reply);
    }
    return reply;
  }

  HttpResponse offlineSignIn(const std::string &username = USERNAME) {
    return repository().createLoginResponse(username, STORED_TOKEN);
  }

  static Request request(const RequestType type, const std::string &call,
                         const std::map<std::string, std::string> &params) {
    std::string body = "r=" + call;
    for (const auto &[key, value] : params) {
      body += "&" + key + "=" + value;
    }
    return {type, "https://retroachievements.org/dorequest.php", body, "application/x-www-form-urlencoded", {}};
  }

  FakeRaServer server;

private:
  std::string tokenOr(const std::string &username, const std::string &token) const {
    return token.empty() ? server.tokenOf(username) : token;
  }

  std::filesystem::path m_dir;
  std::unique_ptr<SqliteAchievementRepository> m_repository;
};

} // namespace firelight::achievements
