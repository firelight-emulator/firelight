#pragma once
#include "service_accessor.hpp"

#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

#include <QObject>
#include <QSettings>
#include <optional>

namespace firelight::gui {

class QtAchievementServiceProxy : public QObject, public ServiceAccessor {
  Q_OBJECT
  Q_PROPERTY(bool loggedIn READ isLoggedIn NOTIFY loggedInChanged)
  Q_PROPERTY(QString displayName READ displayName NOTIFY loggedInChanged)
  Q_PROPERTY(QString avatarUrl READ avatarUrl NOTIFY loggedInChanged)
  Q_PROPERTY(int points READ points NOTIFY pointsChanged)
  Q_PROPERTY(bool inHardcoreSession READ inHardcoreSession NOTIFY inHardcoreSessionChanged)
  Q_PROPERTY(unsigned numCurrentSessionHardcoreUnlocks READ numCurrentSessionHardcoreUnlocks NOTIFY
                 numCurrentSessionHardcoreUnlocksChanged)
  Q_PROPERTY(bool inHardcoreMode READ inHardcoreMode NOTIFY inHardcoreModeChanged)
  Q_PROPERTY(bool defaultToHardcore READ defaultToHardcore WRITE setDefaultToHardcore NOTIFY defaultModeChanged)
  Q_PROPERTY(bool unlockNotificationsEnabled READ unlockNotificationsEnabled WRITE setUnlockNotificationsEnabled NOTIFY
                 notificationSettingsChanged)
  Q_PROPERTY(bool progressNotificationsEnabled READ progressNotificationsEnabled WRITE setProgressNotificationsEnabled
                 NOTIFY notificationSettingsChanged)
  Q_PROPERTY(bool challengeIndicatorsEnabled READ challengeIndicatorsEnabled WRITE setChallengeIndicatorsEnabled NOTIFY
                 notificationSettingsChanged)

public:
  explicit QtAchievementServiceProxy(QObject *parent = nullptr);

  [[nodiscard]] bool isLoggedIn() const;
  [[nodiscard]] QString displayName() const;
  [[nodiscard]] QString avatarUrl() const;
  [[nodiscard]] int points() const;

  [[nodiscard]] bool inHardcoreSession() const;
  [[nodiscard]] unsigned numCurrentSessionHardcoreUnlocks() const;

  [[nodiscard]] bool inHardcoreMode() const;
  [[nodiscard]] bool defaultToHardcore() const;
  void setDefaultToHardcore(bool hardcore);
  [[nodiscard]] bool unlockNotificationsEnabled() const;
  void setUnlockNotificationsEnabled(bool enabled);
  [[nodiscard]] bool progressNotificationsEnabled() const;
  void setProgressNotificationsEnabled(bool enabled);
  [[nodiscard]] bool challengeIndicatorsEnabled() const;
  void setChallengeIndicatorsEnabled(bool enabled);

public slots:
  void logInUserWithPassword(const QString &username, const QString &password);
  void logout();

signals:
  void loggedInChanged();
  void pointsChanged();
  void inHardcoreSessionChanged();
  void numCurrentSessionHardcoreUnlocksChanged();
  void inHardcoreModeChanged();
  void defaultModeChanged();
  void notificationSettingsChanged();

  void loginSucceeded();
  void loginFailedWithInvalidCredentials();
  void loginFailedWithExpiredToken();
  void loginFailedWithAccessDenied();
  void loginFailedWithInternalError();

  void gameLoadSucceeded(QString imageUrl, QString title, int numEarned, int numTotal);
  void achievementUnlocked(QString imageUrl, QString title, QString description);
  void gameBeaten(QString imageUrl, QString title, QString description);
  void gameMastered(QString imageUrl, QString title, QString description);
  void achievementProgressUpdated(QString imageUrl, int achievementId, QString title, QString description, int current,
                                  int desired);
  void showChallengeIndicator(int id, QString imageUrl, QString title, QString description);
  void hideChallengeIndicator(int id);

private:
  [[nodiscard]] std::optional<achievements::UserProfile> user() const;
  void setNotificationSetting(bool &setting, const QString &key, bool enabled);

  QSettings m_settings;
  bool m_defaultToHardcore = true;
  bool m_unlockNotificationsEnabled = true;
  bool m_progressNotificationsEnabled = true;
  bool m_challengeIndicatorsEnabled = true;

  ScopedConnection m_signedIn;
  ScopedConnection m_signedOut;
  ScopedConnection m_signInFailed;
  ScopedConnection m_scoresChanged;
  ScopedConnection m_emulationStarted;
  ScopedConnection m_emulationStopped;
  ScopedConnection m_gameLoaded;
  ScopedConnection m_gameLoadFailed;
  ScopedConnection m_hardcoreStateChanged;
  ScopedConnection m_achievementUnlocked;
  ScopedConnection m_gameCompleted;
  ScopedConnection m_progressShown;
  ScopedConnection m_challengeShown;
  ScopedConnection m_challengeHidden;
};

} // namespace firelight::gui
