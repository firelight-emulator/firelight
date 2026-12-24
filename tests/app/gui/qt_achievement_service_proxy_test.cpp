#include "gui/qt_achievement_service_proxy.hpp"

#include "../achievements/fake_achievement_service.hpp"
#include "emulation/emulation_service.hpp"

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace firelight::gui {

namespace {

const achievements::UserProfile PLAYER{.username = "player",
                                       .displayName = "Player",
                                       .avatarUrl = "https://example.com/player.png",
                                       .score = 500,
                                       .casualScore = 20};

const achievements::AchievementInfo ACHIEVEMENT{.id = 42,
                                                .title = "Collector",
                                                .description = "Collect 100 coins",
                                                .badgeUrl = "https://example.com/badge.png",
                                                .badgeLockedUrl = "https://example.com/badge_lock.png"};

const achievements::GameSummary GAME{
    .gameId = 7,
    .title = "Coin Game",
    .iconUrl = "https://example.com/game.png",
    .sets = {{.setId = 1, .numAchievements = 30, .numEarned = 12, .numEarnedHardcore = 5},
             {.setId = 2, .type = achievements::SetType::Bonus, .numAchievements = 10, .numEarned = 3}}};

} // namespace

class QtAchievementServiceProxyTest : public testing::Test {
protected:
  void SetUp() override {
    QCoreApplication::setOrganizationName("firelight-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    ServiceAccessor::setAchievementService(&service);
  }

  void TearDown() override {
    ServiceAccessor::setAchievementService(nullptr);
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QCoreApplication::setOrganizationName({});
  }

  template <typename TEvent> static void publishFromAnotherThread(const TEvent &event) {
    std::thread([&event] { EventDispatcher::instance().publish(event); }).join();
  }

  void signInAsPlayer() {
    service.account.current = PLAYER;
    publishFromAnotherThread(achievements::SignedInEvent{PLAYER});
  }

  QTemporaryDir settingsDir;
  achievements::FakeAchievementService service;
};

TEST_F(QtAchievementServiceProxyTest, NobodyIsLoggedInAtFirst) {
  const QtAchievementServiceProxy proxy;

  EXPECT_FALSE(proxy.isLoggedIn());
  EXPECT_TRUE(proxy.displayName().isEmpty());
  EXPECT_EQ(proxy.points(), 0);
}

TEST_F(QtAchievementServiceProxyTest, UserSignedInBeforeItWasCreatedIsShown) {
  service.account.current = PLAYER;

  const QtAchievementServiceProxy proxy;

  EXPECT_TRUE(proxy.isLoggedIn());
  EXPECT_EQ(proxy.displayName(), "Player");
  EXPECT_EQ(proxy.avatarUrl(), "https://example.com/player.png");
}

TEST_F(QtAchievementServiceProxyTest, SigningInShowsTheUser) {
  const QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::loggedInChanged);
  const QSignalSpy succeeded(&proxy, &QtAchievementServiceProxy::loginSucceeded);

  signInAsPlayer();

  EXPECT_EQ(changed.count(), 1);
  EXPECT_EQ(succeeded.count(), 1);
  EXPECT_TRUE(proxy.isLoggedIn());
  EXPECT_EQ(proxy.displayName(), "Player");
}

TEST_F(QtAchievementServiceProxyTest, LogInPassesOnTheUsernameAndPassword) {
  QtAchievementServiceProxy proxy;

  proxy.logInUserWithPassword("player", "hunter2");

  ASSERT_EQ(service.account.signIns.size(), 1u);
  EXPECT_EQ(service.account.signIns[0], (std::pair<std::string, std::string>{"player", "hunter2"}));
}

TEST_F(QtAchievementServiceProxyTest, LogOutRemovesTheUser) {
  service.account.current = PLAYER;
  QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::loggedInChanged);

  proxy.logout();

  EXPECT_FALSE(service.account.current.has_value());
  EXPECT_FALSE(proxy.isLoggedIn());
  EXPECT_EQ(proxy.points(), 0);
  EXPECT_EQ(changed.count(), 1);
}

TEST_F(QtAchievementServiceProxyTest, EachSignInErrorHasItsSignal) {
  using achievements::SignInError;
  using Proxy = QtAchievementServiceProxy;
  const std::vector<std::pair<SignInError, void (Proxy::*)()>> cases = {
      {SignInError::WrongPassword, &Proxy::loginFailedWithInvalidCredentials},
      {SignInError::ExpiredToken, &Proxy::loginFailedWithExpiredToken},
      {SignInError::AccessDenied, &Proxy::loginFailedWithAccessDenied},
      {SignInError::Offline, &Proxy::loginFailedWithInternalError},
      {SignInError::ServerError, &Proxy::loginFailedWithInternalError},
      {SignInError::Unknown, &Proxy::loginFailedWithInternalError}};
  const Proxy proxy;

  for (const auto &[error, signal] : cases) {
    const QSignalSpy failed(&proxy, signal);

    publishFromAnotherThread(achievements::SignInFailedEvent{error, "message"});

    EXPECT_EQ(failed.count(), 1) << "Error " << static_cast<int>(error);
  }
}

TEST_F(QtAchievementServiceProxyTest, PointsFollowTheDefaultMode) {
  service.account.current = PLAYER;
  QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::pointsChanged);
  EXPECT_EQ(proxy.points(), 500);

  proxy.setDefaultToHardcore(false);

  EXPECT_EQ(proxy.points(), 20);
  EXPECT_EQ(changed.count(), 1);
}

TEST_F(QtAchievementServiceProxyTest, NewScoresUpdateThePoints) {
  service.account.current = PLAYER;
  const QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::pointsChanged);

  service.account.current->score = 510;
  publishFromAnotherThread(achievements::ScoresChangedEvent{.score = 510, .casualScore = 20});

  EXPECT_EQ(proxy.points(), 510);
  EXPECT_EQ(changed.count(), 1);
}

TEST_F(QtAchievementServiceProxyTest, SettingsAreKept) {
  {
    QtAchievementServiceProxy proxy;
    EXPECT_TRUE(proxy.defaultToHardcore());
    EXPECT_TRUE(proxy.unlockNotificationsEnabled());
    EXPECT_TRUE(proxy.progressNotificationsEnabled());
    EXPECT_TRUE(proxy.challengeIndicatorsEnabled());

    proxy.setDefaultToHardcore(false);
    proxy.setUnlockNotificationsEnabled(false);
    proxy.setProgressNotificationsEnabled(false);
    proxy.setChallengeIndicatorsEnabled(false);
  }

  const QtAchievementServiceProxy proxy;
  EXPECT_FALSE(proxy.defaultToHardcore());
  EXPECT_FALSE(proxy.unlockNotificationsEnabled());
  EXPECT_FALSE(proxy.progressNotificationsEnabled());
  EXPECT_FALSE(proxy.challengeIndicatorsEnabled());
}

TEST_F(QtAchievementServiceProxyTest, HardcoreModeNeedsARunningGame) {
  const QtAchievementServiceProxy proxy;

  EXPECT_TRUE(proxy.defaultToHardcore());
  EXPECT_FALSE(proxy.inHardcoreMode());
  EXPECT_FALSE(proxy.inHardcoreSession());
  EXPECT_EQ(proxy.numCurrentSessionHardcoreUnlocks(), 0u);
}

TEST_F(QtAchievementServiceProxyTest, HardcoreModeIsCheckedAgainWheneverItCouldChange) {
  const QtAchievementServiceProxy proxy;
  const QSignalSpy modeChanged(&proxy, &QtAchievementServiceProxy::inHardcoreModeChanged);
  const QSignalSpy sessionChanged(&proxy, &QtAchievementServiceProxy::inHardcoreSessionChanged);

  publishFromAnotherThread(emulation::EmulationStartedEvent{});
  publishFromAnotherThread(achievements::GameLoadedEvent{});
  publishFromAnotherThread(achievements::GameLoadFailedEvent{});
  publishFromAnotherThread(achievements::HardcoreStateChangedEvent{});
  publishFromAnotherThread(achievements::SignedOutEvent{});
  publishFromAnotherThread(emulation::EmulationStoppedEvent{});

  EXPECT_EQ(modeChanged.count(), 6);
  EXPECT_EQ(sessionChanged.count(), 6);
}

TEST_F(QtAchievementServiceProxyTest, LoadedGameShowsWhatWasEarnedInItsCoreSet) {
  const QtAchievementServiceProxy proxy;
  QSignalSpy loaded(&proxy, &QtAchievementServiceProxy::gameLoadSucceeded);

  publishFromAnotherThread(achievements::GameLoadedEvent{GAME, achievements::HardcoreState::OFF});
  publishFromAnotherThread(achievements::GameLoadedEvent{GAME, achievements::HardcoreState::ON});

  ASSERT_EQ(loaded.count(), 2);
  EXPECT_EQ(loaded[0], (QVariantList{"https://example.com/game.png", "Coin Game", 12, 30}));
  EXPECT_EQ(loaded[1], (QVariantList{"https://example.com/game.png", "Coin Game", 5, 30}));
}

TEST_F(QtAchievementServiceProxyTest, UnlockShowsTheAchievement) {
  const QtAchievementServiceProxy proxy;
  QSignalSpy unlocked(&proxy, &QtAchievementServiceProxy::achievementUnlocked);

  publishFromAnotherThread(achievements::AchievementUnlockedEvent{ACHIEVEMENT, true});

  ASSERT_EQ(unlocked.count(), 1);
  EXPECT_EQ(unlocked[0], (QVariantList{"https://example.com/badge.png", "Collector", "Collect 100 coins"}));
}

TEST_F(QtAchievementServiceProxyTest, CompletedGameIsMasteredOnlyInHardcore) {
  const QtAchievementServiceProxy proxy;
  QSignalSpy beaten(&proxy, &QtAchievementServiceProxy::gameBeaten);
  QSignalSpy mastered(&proxy, &QtAchievementServiceProxy::gameMastered);

  publishFromAnotherThread(achievements::GameCompletedEvent{GAME, false});
  EXPECT_EQ(beaten.count(), 1);
  EXPECT_EQ(mastered.count(), 0);

  publishFromAnotherThread(achievements::GameCompletedEvent{GAME, true});
  EXPECT_EQ(beaten.count(), 1);
  ASSERT_EQ(mastered.count(), 1);
  EXPECT_EQ(mastered[0], (QVariantList{"https://example.com/game.png", "Coin Game",
                                       "You got all the achievements in hardcore mode!"}));
}

TEST_F(QtAchievementServiceProxyTest, ProgressShowsTheCount) {
  const QtAchievementServiceProxy proxy;
  QSignalSpy progressed(&proxy, &QtAchievementServiceProxy::achievementProgressUpdated);

  publishFromAnotherThread(
      achievements::ProgressShownEvent{ACHIEVEMENT, {.value = 40, .target = 100, .text = "40/100"}});

  ASSERT_EQ(progressed.count(), 1);
  EXPECT_EQ(progressed[0],
            (QVariantList{"https://example.com/badge_lock.png", 42, "Collector", "Collect 100 coins", 40, 100}));
}

TEST_F(QtAchievementServiceProxyTest, ProgressMeasuredAsAPercentageIsNotShown) {
  const QtAchievementServiceProxy proxy;
  const QSignalSpy progressed(&proxy, &QtAchievementServiceProxy::achievementProgressUpdated);

  publishFromAnotherThread(achievements::ProgressShownEvent{ACHIEVEMENT, {.value = 40, .target = 100, .text = "40%"}});

  EXPECT_EQ(progressed.count(), 0);
}

TEST_F(QtAchievementServiceProxyTest, ChallengeIsShownThenHidden) {
  const QtAchievementServiceProxy proxy;
  QSignalSpy shown(&proxy, &QtAchievementServiceProxy::showChallengeIndicator);
  QSignalSpy hidden(&proxy, &QtAchievementServiceProxy::hideChallengeIndicator);

  publishFromAnotherThread(achievements::ChallengeShownEvent{ACHIEVEMENT});
  publishFromAnotherThread(achievements::ChallengeHiddenEvent{ACHIEVEMENT.id});

  ASSERT_EQ(shown.count(), 1);
  EXPECT_EQ(shown[0], (QVariantList{42, "https://example.com/badge.png", "Collector", "Collect 100 coins"}));
  ASSERT_EQ(hidden.count(), 1);
  EXPECT_EQ(hidden[0], (QVariantList{42}));
}

} // namespace firelight::gui
