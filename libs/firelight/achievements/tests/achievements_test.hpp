#pragma once

#include "event_recorder.hpp"
#include "fake_core_memory.hpp"
#include "fake_credential_store.hpp"
#include "fake_ra_server.hpp"

#include <firelight/achievements/achievement_service.hpp>

#include <chrono>
#include <expected>
#include <filesystem>
#include <functional>
#include <gtest/gtest.h>
#include <memory>
#include <string>

namespace firelight::achievements {

inline const std::string USERNAME = "Player";
inline const std::string PASSWORD = "hunter2";
inline constexpr unsigned SCORE = 1000;
inline constexpr unsigned SOFTCORE_SCORE = 200;

inline constexpr unsigned GAME_ID = 1234;
inline const std::string GAME_TITLE = "Test Quest";
inline const std::string GAME_HASH = "0123456789abcdef0123456789abcdef";
inline constexpr unsigned CORE_SET = 1111;
inline constexpr unsigned BONUS_SET = 2222;
inline constexpr unsigned FIRST_CORE = 1;
inline constexpr unsigned SECOND_CORE = 2;
inline constexpr unsigned THIRD_CORE = 3;
inline constexpr unsigned BONUS = 4;

inline constexpr unsigned EMPTY_GAME_ID = 5678;
inline const std::string EMPTY_GAME_HASH = "11111111111111111111111111111111";
inline const std::string UNKNOWN_HASH = "ffffffffffffffffffffffffffffffff";

void addTestContent(FakeRaServer &server);

class AchievementsTest : public testing::Test {
protected:
  static constexpr std::chrono::milliseconds WAIT = FakeRaServer::WAIT;
  static constexpr std::chrono::milliseconds SETTLE{50};

  AchievementsTest();
  ~AchievementsTest() override;

  [[nodiscard]] std::filesystem::path databasePath() const { return m_dir / "achievements.db"; }

  IAchievementService &service();
  IAccount &account();
  void restartService();
  void crash();

  std::expected<UserProfile, SignInError> signIn(const std::string &username = USERNAME,
                                                 const std::string &password = PASSWORD);
  bool signInWithSavedToken();

  IGameSession &startGame(const std::string &hash = GAME_HASH, bool hardcore = false);
  IGameSession &beginGame(const std::string &hash = GAME_HASH, bool hardcore = false);
  IGameSession &session();
  void endGame();

  void frame();
  void unlock(unsigned achievementId);
  void dropConnectionAndUnlock(unsigned achievementId);

  bool waitUntil(const std::function<bool()> &condition, std::chrono::milliseconds timeout = WAIT);
  bool framesUntil(const std::function<bool()> &condition, std::chrono::milliseconds timeout = WAIT);
  bool idleUntil(const std::function<bool()> &condition, std::chrono::milliseconds timeout = WAIT);

  FakeRaServer server;
  FakeCredentialStore credentials;
  FakeCoreMemory memory;
  EventRecorder events;
  std::chrono::milliseconds progressInterval = std::chrono::seconds(30);

private:
  std::filesystem::path m_dir;
  std::unique_ptr<IAchievementService> m_service;
  std::unique_ptr<IGameSession> m_session;
};

} // namespace firelight::achievements
