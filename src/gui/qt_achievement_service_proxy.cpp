#include "qt_achievement_service_proxy.hpp"

#include "emulation/emulation_service.hpp"

#include <firelight/achievements/achievement_service.hpp>

namespace firelight::gui {

namespace {

emulation::EmulatorInstance *currentEmulator() {
  const auto emulationService = emulation::EmulationService::getInstance();
  return emulationService ? emulationService->getCurrentEmulatorInstance() : nullptr;
}

} // namespace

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
        emit inHardcoreSessionChanged();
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

  const auto hardcoreModeMayHaveChanged = [this](const auto &) {
    emit inHardcoreModeChanged();
    emit inHardcoreSessionChanged();
  };
  m_emulationStarted =
      EventDispatcher::instance().subscribe<emulation::EmulationStartedEvent>(hardcoreModeMayHaveChanged);
  m_emulationStopped =
      EventDispatcher::instance().subscribe<emulation::EmulationStoppedEvent>(hardcoreModeMayHaveChanged);
  m_gameLoaded = EventDispatcher::instance().subscribe<achievements::GameLoadedEvent>(
      [this](const achievements::GameLoadedEvent &event) {
        emit inHardcoreModeChanged();
        emit inHardcoreSessionChanged();

        const auto core = event.game.sets.empty() ? achievements::SetSummary{} : event.game.sets.front();
        const auto numEarned =
            event.hardcore == achievements::HardcoreState::ON ? core.numEarnedHardcore : core.numEarned;
        emit gameLoadSucceeded(QString::fromStdString(event.game.iconUrl), QString::fromStdString(event.game.title),
                               static_cast<int>(numEarned), static_cast<int>(core.numAchievements));
      });
  m_gameLoadFailed =
      EventDispatcher::instance().subscribe<achievements::GameLoadFailedEvent>(hardcoreModeMayHaveChanged);
  m_hardcoreStateChanged =
      EventDispatcher::instance().subscribe<achievements::HardcoreStateChangedEvent>(hardcoreModeMayHaveChanged);

  m_achievementUnlocked = EventDispatcher::instance().subscribe<achievements::AchievementUnlockedEvent>(
      [this](const achievements::AchievementUnlockedEvent &event) {
        emit achievementUnlocked(QString::fromStdString(event.achievement.badgeUrl),
                                 QString::fromStdString(event.achievement.title),
                                 QString::fromStdString(event.achievement.description));
      });
  m_gameCompleted = EventDispatcher::instance().subscribe<achievements::GameCompletedEvent>(
      [this](const achievements::GameCompletedEvent &event) {
        const auto imageUrl = QString::fromStdString(event.game.iconUrl);
        const auto title = QString::fromStdString(event.game.title);
        if (event.hardcore) {
          emit gameMastered(imageUrl, title, "You got all the achievements in hardcore mode!");
        } else {
          emit gameBeaten(imageUrl, title, "You got all the achievements in the game!");
        }
      });
  m_progressShown = EventDispatcher::instance().subscribe<achievements::ProgressShownEvent>(
      [this](const achievements::ProgressShownEvent &event) {
        // The popup shows a count out of a target, so progress measured as a percentage is left out
        if (!event.progress.text.contains('/')) {
          return;
        }

        emit achievementProgressUpdated(
            QString::fromStdString(event.achievement.badgeLockedUrl), static_cast<int>(event.achievement.id),
            QString::fromStdString(event.achievement.title), QString::fromStdString(event.achievement.description),
            static_cast<int>(event.progress.value), static_cast<int>(event.progress.target));
      });
  m_challengeShown = EventDispatcher::instance().subscribe<achievements::ChallengeShownEvent>(
      [this](const achievements::ChallengeShownEvent &event) {
        emit showChallengeIndicator(
            static_cast<int>(event.achievement.id), QString::fromStdString(event.achievement.badgeUrl),
            QString::fromStdString(event.achievement.title), QString::fromStdString(event.achievement.description));
      });
  m_challengeHidden = EventDispatcher::instance().subscribe<achievements::ChallengeHiddenEvent>(
      [this](const achievements::ChallengeHiddenEvent &event) {
        emit hideChallengeIndicator(static_cast<int>(event.achievementId));
      });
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

bool QtAchievementServiceProxy::inHardcoreSession() const {
  const auto emulator = currentEmulator();
  return emulator && emulator->inHardcoreSession();
}

unsigned QtAchievementServiceProxy::numCurrentSessionHardcoreUnlocks() const {
  const auto emulator = currentEmulator();
  return emulator ? emulator->unconfirmedHardcoreUnlocks() : 0;
}

bool QtAchievementServiceProxy::inHardcoreMode() const {
  const auto emulator = currentEmulator();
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
