#include "qt_achievement_service_proxy.hpp"

#include "emulation/emulation_service.hpp"

#include <firelight/achievements/achievement_service.hpp>

namespace firelight::gui {

QtAchievementServiceProxy::QtAchievementServiceProxy(QObject *parent) : QObject(parent) {
  m_settings.beginGroup("RetroAchievements");
  m_defaultToHardcore = m_settings.value("DefaultToHardcore", true).toBool();
  m_unlockNotificationsEnabled = m_settings.value("UnlockNotificationsEnabled", true).toBool();
  m_progressNotificationsEnabled = m_settings.value("ProgressNotificationsEnabled", true).toBool();
  m_challengeIndicatorsEnabled = m_settings.value("ChallengeIndicatorsEnabled", true).toBool();

  m_signedIn =
      EventDispatcher::instance().subscribe<achievements::SignedInEvent>([this](const achievements::SignedInEvent &) {
        emit loggedInChanged();
        emit pointsChanged();
        emit loginSucceeded();
      });
  m_signedOut =
      EventDispatcher::instance().subscribe<achievements::SignedOutEvent>([this](const achievements::SignedOutEvent &) {
        emit loggedInChanged();
        emit pointsChanged();
        emit inHardcoreModeChanged();
      });
  m_signInFailed = EventDispatcher::instance().subscribe<achievements::SignInFailedEvent>(
      [this](const achievements::SignInFailedEvent &event) {
        switch (event.reason) {
        case achievements::SignInError::WrongPassword:
          emit loginFailedWithInvalidCredentials();
          break;
        case achievements::SignInError::ExpiredToken:
          emit loginFailedWithExpiredToken();
          break;
        case achievements::SignInError::AccessDenied:
          emit loginFailedWithAccessDenied();
          break;
        case achievements::SignInError::Offline:
        case achievements::SignInError::ServerError:
        case achievements::SignInError::Unknown:
          emit loginFailedWithInternalError();
          break;
        }
      });
  m_scoresChanged = EventDispatcher::instance().subscribe<achievements::ScoresChangedEvent>(
      [this](const achievements::ScoresChangedEvent &) { emit pointsChanged(); });

  const auto hardcoreModeMayHaveChanged = [this](const auto &) { emit inHardcoreModeChanged(); };
  m_emulationStarted =
      EventDispatcher::instance().subscribe<emulation::EmulationStartedEvent>(hardcoreModeMayHaveChanged);
  m_emulationStopped =
      EventDispatcher::instance().subscribe<emulation::EmulationStoppedEvent>(hardcoreModeMayHaveChanged);
  m_gameLoaded = EventDispatcher::instance().subscribe<achievements::GameLoadedEvent>(hardcoreModeMayHaveChanged);
  m_gameLoadFailed =
      EventDispatcher::instance().subscribe<achievements::GameLoadFailedEvent>(hardcoreModeMayHaveChanged);
  m_hardcoreStateChanged =
      EventDispatcher::instance().subscribe<achievements::HardcoreStateChangedEvent>(hardcoreModeMayHaveChanged);
}

std::optional<achievements::UserProfile> QtAchievementServiceProxy::user() const {
  return getAchievementService()->getAccount().user();
}

bool QtAchievementServiceProxy::isLoggedIn() const { return user().has_value(); }

QString QtAchievementServiceProxy::displayName() const {
  const auto profile = user();
  return profile ? QString::fromStdString(profile->displayName) : QString();
}

QString QtAchievementServiceProxy::avatarUrl() const {
  const auto profile = user();
  return profile ? QString::fromStdString(profile->avatarUrl) : QString();
}

int QtAchievementServiceProxy::points() const {
  const auto profile = user();
  if (!profile) {
    return 0;
  }
  return static_cast<int>(m_defaultToHardcore ? profile->score : profile->casualScore);
}

void QtAchievementServiceProxy::logInUserWithPassword(const QString &username, const QString &password) {
  getAchievementService()->getAccount().signIn(username.toStdString(), password.toStdString(), {});
}

void QtAchievementServiceProxy::logout() { getAchievementService()->getAccount().signOut(); }

bool QtAchievementServiceProxy::inHardcoreSession() const { return false; }

unsigned QtAchievementServiceProxy::numCurrentSessionHardcoreUnlocks() const { return 0; }

bool QtAchievementServiceProxy::inHardcoreMode() const {
  const auto emulationService = emulation::EmulationService::getInstance();
  const auto emulator = emulationService ? emulationService->getCurrentEmulatorInstance() : nullptr;
  return emulator && emulator->hardcoreModeActive();
}

bool QtAchievementServiceProxy::defaultToHardcore() const { return m_defaultToHardcore; }

void QtAchievementServiceProxy::setDefaultToHardcore(const bool hardcore) {
  if (m_defaultToHardcore == hardcore) {
    return;
  }

  m_defaultToHardcore = hardcore;
  m_settings.setValue("DefaultToHardcore", hardcore);
  emit defaultModeChanged();
  emit pointsChanged();
}

bool QtAchievementServiceProxy::unlockNotificationsEnabled() const { return m_unlockNotificationsEnabled; }

void QtAchievementServiceProxy::setUnlockNotificationsEnabled(const bool enabled) {
  setNotificationSetting(m_unlockNotificationsEnabled, "UnlockNotificationsEnabled", enabled);
}

bool QtAchievementServiceProxy::progressNotificationsEnabled() const { return m_progressNotificationsEnabled; }

void QtAchievementServiceProxy::setProgressNotificationsEnabled(const bool enabled) {
  setNotificationSetting(m_progressNotificationsEnabled, "ProgressNotificationsEnabled", enabled);
}

bool QtAchievementServiceProxy::challengeIndicatorsEnabled() const { return m_challengeIndicatorsEnabled; }

void QtAchievementServiceProxy::setChallengeIndicatorsEnabled(const bool enabled) {
  setNotificationSetting(m_challengeIndicatorsEnabled, "ChallengeIndicatorsEnabled", enabled);
}

void QtAchievementServiceProxy::setNotificationSetting(bool &setting, const QString &key, const bool enabled) {
  if (setting == enabled) {
    return;
  }

  setting = enabled;
  m_settings.setValue(key, enabled);
  emit notificationSettingsChanged();
}

} // namespace firelight::gui
