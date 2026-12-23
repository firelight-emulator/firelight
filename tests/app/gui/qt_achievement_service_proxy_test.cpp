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
#include <rcheevos/ra_client.hpp>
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
    QCoreApplication::processEvents();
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

TEST_F(QtAchievementServiceProxyTest, EventsFromOtherThreadsWaitForTheEventLoop) {
  const QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::loggedInChanged);

  publishFromAnotherThread(achievements::SignedInEvent{PLAYER});

  EXPECT_FALSE(proxy.isLoggedIn());
  EXPECT_EQ(changed.count(), 0);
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
  QCoreApplication::processEvents();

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
    QCoreApplication::processEvents();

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

  publishFromAnotherThread(achievements::ScoresChangedEvent{.score = 510, .casualScore = 20});
  QCoreApplication::processEvents();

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
}

TEST_F(QtAchievementServiceProxyTest, HardcoreModeIsCheckedAgainWheneverItCouldChange) {
  const QtAchievementServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtAchievementServiceProxy::inHardcoreModeChanged);

  publishFromAnotherThread(emulation::EmulationStartedEvent{});
  publishFromAnotherThread(achievements::GameLoadedEvent{});
  publishFromAnotherThread(achievements::GameLoadFailedEvent{});
  publishFromAnotherThread(achievements::HardcoreStateChangedEvent{});
  publishFromAnotherThread(achievements::SignedOutEvent{});
  publishFromAnotherThread(emulation::EmulationStoppedEvent{});
  QCoreApplication::processEvents();

  EXPECT_EQ(changed.count(), 6);
}

TEST_F(QtAchievementServiceProxyTest, EmulatorSeesHardcoreOnlyWhileSignedIn) {
  const achievements::RAClient client;
  QtAchievementServiceProxy proxy;
  EXPECT_FALSE(client.hardcoreModeActive());

  service.account.current = PLAYER;
  EXPECT_TRUE(client.hardcoreModeActive());

  proxy.setDefaultToHardcore(false);
  EXPECT_FALSE(client.hardcoreModeActive());
}

} // namespace firelight::gui
