#include "qt_achievement_service_proxy.hpp"

#include "emulation/emulation_service.hpp"

#include <firelight/achievements/achievement_service.hpp>

#include <utility>

namespace firelight::gui {

QtAchievementServiceProxy::QtAchievementServiceProxy(QObject *parent) : QObject(parent) {
  m_settings.beginGroup("RetroAchievements");
  m_defaultToHardcore = m_settings.value("DefaultToHardcore", true).toBool();
  m_unlockNotificationsEnabled = m_settings.value("UnlockNotificationsEnabled", true).toBool();
  m_progressNotificationsEnabled = m_settings.value("ProgressNotificationsEnabled", true).toBool();
  m_challengeIndicatorsEnabled = m_settings.value("ChallengeIndicatorsEnabled", true).toBool();

  m_signedIn = onUiThread<achievements::SignedInEvent>([this](const auto &event) {
    setUser(event.user);
    emit loginSucceeded();
  });
  m_signedOut = onUiThread<achievements::SignedOutEvent>([this](const auto &) {
    setUser(std::nullopt);
    emit inHardcoreModeChanged();
  });
  m_signInFailed = onUiThread<achievements::SignInFailedEvent>([this](const auto &event) {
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
  m_scoresChanged = onUiThread<achievements::ScoresChangedEvent>([this](const auto &event) {
    if (m_user) {
      m_user->score = event.score;
      m_user->casualScore = event.casualScore;
      emit pointsChanged();
    }
  });

  const auto hardcoreModeMayHaveChanged = [this](const auto &) { emit inHardcoreModeChanged(); };
  m_emulationStarted = onUiThread<emulation::EmulationStartedEvent>(hardcoreModeMayHaveChanged);
  m_emulationStopped = onUiThread<emulation::EmulationStoppedEvent>(hardcoreModeMayHaveChanged);
  m_gameLoaded = onUiThread<achievements::GameLoadedEvent>(hardcoreModeMayHaveChanged);
  m_gameLoadFailed = onUiThread<achievements::GameLoadFailedEvent>(hardcoreModeMayHaveChanged);
  m_hardcoreStateChanged = onUiThread<achievements::HardcoreStateChangedEvent>(hardcoreModeMayHaveChanged);

  // The saved sign-in can finish before this exists
  m_user = getAchievementService()->getAccount().user();
}

template <typename TEvent>
ScopedConnection QtAchievementServiceProxy::onUiThread(std::function<void(const TEvent &)> handle) {
  return EventDispatcher::instance().subscribe<TEvent>([this, handle = std::move(handle)](const TEvent &event) {
    QMetaObject::invokeMethod(this, [handle, event] { handle(event); }, Qt::QueuedConnection);
  });
}

bool QtAchievementServiceProxy::isLoggedIn() const { return m_user.has_value(); }

QString QtAchievementServiceProxy::displayName() const {
  return m_user ? QString::fromStdString(m_user->displayName) : QString();
}

QString QtAchievementServiceProxy::avatarUrl() const {
  return m_user ? QString::fromStdString(m_user->avatarUrl) : QString();
}

int QtAchievementServiceProxy::points() const {
  if (!m_user) {
    return 0;
  }
  return static_cast<int>(m_defaultToHardcore ? m_user->score : m_user->casualScore);
}

void QtAchievementServiceProxy::setUser(std::optional<achievements::UserProfile> user) {
  m_user = std::move(user);
  emit loggedInChanged();
  emit pointsChanged();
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
