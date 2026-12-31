#pragma once
#include "emulation/emulation_service.hpp"
#include <firelight/event_dispatcher.hpp>

#include <QObject>
#include <firelight/settings/settings_service.hpp>

namespace firelight::gui {

class QtEmulationServiceProxy final : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool isGameRunning READ isGameRunning NOTIFY gameRunningChanged)
  Q_PROPERTY(QString currentGameName READ getCurrentGameName NOTIFY
                 currentGameNameChanged)
  Q_PROPERTY(
      int currentEntryId READ getCurrentEntryId NOTIFY currentGameNameChanged)
  Q_PROPERTY(QString currentContentHash READ getCurrentContentHash NOTIFY
                 gameRunningChanged)
  Q_PROPERTY(
      int currentPlatformId READ getCurrentPlatformId NOTIFY gameRunningChanged)
  Q_PROPERTY(QString currentPlatformName READ getCurrentPlatformName NOTIFY
                 gameRunningChanged)
  Q_PROPERTY(int currentSaveSlotNumber READ getCurrentSaveSlotNumber NOTIFY
                 gameRunningChanged)
  Q_PROPERTY(
      bool rewindEnabled READ isRewindEnabled NOTIFY rewindEnabledChanged)
  Q_PROPERTY(QString pictureMode READ getPictureMode NOTIFY pictureModeChanged)
  Q_PROPERTY(QString aspectRatioMode READ getAspectRatioMode NOTIFY
                 aspectRatioModeChanged)
  Q_PROPERTY(int integerScale READ getIntegerScale NOTIFY integerScaleChanged)
  Q_PROPERTY(bool suspended READ isSuspended NOTIFY suspendedChanged)
  Q_PROPERTY(bool canUndoLoadSuspendPoint READ canUndoLoadSuspendPoint NOTIFY canUndoLoadSuspendPointChanged)

public:
  explicit QtEmulationServiceProxy(QObject *parent = nullptr);
  ~QtEmulationServiceProxy() override;

  bool isGameRunning() const;
  QString getCurrentGameName() const;
  QString getCurrentContentHash() const;
  int getCurrentEntryId() const;
  int getCurrentPlatformId() const;
  QString getCurrentPlatformName() const;
  int getCurrentSaveSlotNumber() const;

  bool isRewindEnabled() const;
  QString getPictureMode() const;
  QString getAspectRatioMode() const;
  int getIntegerScale() const;
  bool isSuspended() const;
  bool canUndoLoadSuspendPoint() const;

  Q_INVOKABLE void loadEntry(int entryId);
  Q_INVOKABLE void loadFile(const QString &path, const firelight::emulation::LaunchOptions &options);
  Q_INVOKABLE void stopEmulation();
  Q_INVOKABLE void resetGame();
  Q_INVOKABLE void suspend();
  Q_INVOKABLE void resume();
  Q_INVOKABLE void writeSuspendPoint(int index);
  Q_INVOKABLE void loadSuspendPoint(int index);
  Q_INVOKABLE void undoLoadSuspendPoint();
  Q_INVOKABLE void openRewindMenu();

signals:
  void gameLoadStarted();
  void gameLoaded();
  void gameLoadFailed(QString reason);
  void emulationStopped(bool gameStarted);
  void gameRunningChanged(bool isGameRunning);
  void currentGameNameChanged();


  void rewindEnabledChanged();
  void pictureModeChanged();
  void aspectRatioModeChanged();
  void integerScaleChanged();
  void suspendedChanged();
  void canUndoLoadSuspendPointChanged();

private:
  emulation::EmulationService *m_emulationService;

  ScopedConnection m_gameLoadedConnection;
  ScopedConnection m_gameLoadFailedConnection;
  ScopedConnection m_emulationStartedConnection;
  ScopedConnection m_emulationStoppedConnection;

  ScopedConnection m_emulationSettingChangedConnection;
  ScopedConnection m_suspendedConnection;
  ScopedConnection m_undoLoadSuspendPointConnection;

  ScopedConnection m_achievementsLoadedConnection;
  ScopedConnection m_achievementsLoadFailedConnection;
  ScopedConnection m_hardcoreStateChangedConnection;
  ScopedConnection m_signedOutConnection;
};

} // namespace firelight::gui