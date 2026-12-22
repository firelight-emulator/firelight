#include "achievements_test.hpp"

#include <atomic>
#include <future>
#include <thread>

namespace firelight::achievements {

namespace {
std::atomic_int g_counter{0};

constexpr auto POLL = std::chrono::milliseconds(2);
} // namespace

void addTestContent(FakeRaServer &server) {
  server.addUser({.username = USERNAME, .password = PASSWORD, .score = SCORE, .softcoreScore = SOFTCORE_SCORE});

  server.addGame(GAME_ID, GAME_TITLE)
      .set(CORE_SET, SetType::Core)
      .achievement(FIRST_CORE, 5)
      .achievement(SECOND_CORE, 10)
      .achievement(THIRD_CORE, 25)
      .set(BONUS_SET, SetType::Bonus, "Bonus")
      .achievement(BONUS, 50)
      .hash(GAME_HASH);

  server.addGame(EMPTY_GAME_ID, "Nothing To Do").set(EMPTY_GAME_ID, SetType::Core).hash(EMPTY_GAME_HASH);
}

AchievementsTest::AchievementsTest() {
  const auto unique =
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(g_counter++);
  m_dir = std::filesystem::temp_directory_path() / ("fl_achievements_test_" + unique);
  std::filesystem::create_directories(m_dir);

  addTestContent(server);
}

AchievementsTest::~AchievementsTest() {
  server.releaseRequests();
  m_session.reset();
  m_service.reset();

  std::error_code ec;
  std::filesystem::remove_all(m_dir, ec);
}

IAchievementService &AchievementsTest::service() {
  if (!m_service) {
    m_service = createAchievementService({.databasePath = (m_dir / "achievements.db").string(),
                                          .httpClient = server,
                                          .credentialStore = credentials,
                                          .progressInterval = progressInterval});
  }
  return *m_service;
}

IAccount &AchievementsTest::account() { return service().getAccount(); }

void AchievementsTest::crash() {
  static_cast<void>(m_session.release());
  m_service.reset();
}

void AchievementsTest::restartService() {
  m_session.reset();
  m_service.reset();
  service();
}

std::expected<UserProfile, SignInError> AchievementsTest::signIn(const std::string &username,
                                                                 const std::string &password) {
  const auto done = std::make_shared<std::promise<std::expected<UserProfile, SignInError>>>();
  auto result = done->get_future();
  account().signIn(username, password,
                   [done](std::expected<UserProfile, SignInError> outcome) { done->set_value(std::move(outcome)); });

  if (result.wait_for(WAIT) != std::future_status::ready) {
    ADD_FAILURE() << "Signing in never finished";
    return std::unexpected(SignInError::Unknown);
  }
  return result.get();
}

bool AchievementsTest::signInWithSavedToken() {
  credentials.saveCredentials({.username = USERNAME, .token = server.tokenOf(USERNAME)});
  return waitUntil([this] { return account().user().has_value(); });
}

IGameSession &AchievementsTest::startGame(const std::string &hash, const bool hardcore) {
  beginGame(hash, hardcore);
  if (!idleUntil([this] { return m_session->getLoadResult().has_value(); })) {
    ADD_FAILURE() << "The game never finished loading";
  }

  // An achievement only becomes active after a frame where its trigger is false
  frame();
  return *m_session;
}

IGameSession &AchievementsTest::beginGame(const std::string &hash, const bool hardcore) {
  m_session = service().startSession(hash, hardcore);
  return *m_session;
}

IGameSession &AchievementsTest::session() { return *m_session; }

void AchievementsTest::endGame() { m_session.reset(); }

void AchievementsTest::frame() { m_session->doFrame(memory); }

void AchievementsTest::unlock(const unsigned achievementId) {
  memory.set(server.triggerAddress(achievementId), 1);
  frame();
}

void AchievementsTest::dropConnectionAndUnlock(const unsigned achievementId) {
  server.disconnect();
  unlock(achievementId);
  if (!server.waitForUnanswered(ServerCall::AwardAchievement)) {
    ADD_FAILURE() << "The unlock never tried to reach the server";
  }

  // The gateway marks itself offline just after the server leaves it unanswered
  std::this_thread::sleep_for(SETTLE);
}

bool AchievementsTest::waitUntil(const std::function<bool()> &condition, const std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (!condition()) {
    if (std::chrono::steady_clock::now() >= deadline) {
      return false;
    }
    std::this_thread::sleep_for(POLL);
  }
  return true;
}

bool AchievementsTest::framesUntil(const std::function<bool()> &condition, const std::chrono::milliseconds timeout) {
  return waitUntil(
      [&] {
        frame();
        return condition();
      },
      timeout);
}

bool AchievementsTest::idleUntil(const std::function<bool()> &condition, const std::chrono::milliseconds timeout) {
  return waitUntil(
      [&] {
        m_session->idle(memory);
        return condition();
      },
      timeout);
}

} // namespace firelight::achievements
