#include "qt_emulation_service_proxy.hpp"

#include "emulation/emulation_service.hpp"

#include <qtconcurrentrun.h>
#include <spdlog/spdlog.h>

namespace firelight::gui {
QtEmulationServiceProxy::QtEmulationServiceProxy(QObject *parent)
    : QObject(parent), m_emulationService(emulation::EmulationService::getInstance()) {

  m_gameLoadFailedConnection = EventDispatcher::instance().subscribe<emulation::GameLoadFailedEvent>(
      [this](const emulation::GameLoadFailedEvent &event) {
        const auto reason = QString::fromStdString(event.reason);

        QMetaObject::invokeMethod(this, [this, reason] { emit gameLoadFailed(reason); }, Qt::QueuedConnection);
      });

  m_gameLoadedConnection =
      EventDispatcher::instance().subscribe<emulation::GameLoadedEvent>([this](emulation::GameLoadedEvent) {
        emit gameLoaded();
        emit currentGameNameChanged();
        emit rewindEnabledChanged();
        emit pictureModeChanged();
        emit aspectRatioModeChanged();
      });

  m_emulationStartedConnection = EventDispatcher::instance().subscribe<emulation::EmulationStartedEvent>(
      [this](const emulation::EmulationStartedEvent &) { emit gameRunningChanged(true); });

  m_emulationStoppedConnection =
      EventDispatcher::instance().subscribe<emulation::EmulationStoppedEvent>([this](emulation::EmulationStoppedEvent) {
        emit emulationStopped();
        emit gameRunningChanged(false);
        emit currentGameNameChanged();
      });

  m_emulationSettingChangedConnection = EventDispatcher::instance().subscribe<settings::EmulationSettingChangedEvent>(
      [this](const settings::EmulationSettingChangedEvent &e) {
        spdlog::info("Emulation setting changed: {} = {}", e.key, e.contentHash);
        if (e.key == "rewind-enabled") {
          emit rewindEnabledChanged();
        } else if (e.key == "picture-mode") {
          emit pictureModeChanged();
        } else if (e.key == "aspect-ratio") {
          emit aspectRatioModeChanged();
        } else if (e.key == "integer-scale") {
          emit integerScaleChanged();
        }
      });

  m_controllerDevicesConnection = EventDispatcher::instance().subscribe<emulation::ControllerDevicesEvent>(
      [this](const emulation::ControllerDevicesEvent &) { emit controllerDevicesChanged(); });

  m_suspendedConnection = EventDispatcher::instance().subscribe<emulation::GameSuspendedChangedEvent>(
      [this](const emulation::GameSuspendedChangedEvent &) {
        QMetaObject::invokeMethod(this, [this] { emit suspendedChanged(); });
      });

  m_undoLoadSuspendPointConnection = EventDispatcher::instance().subscribe<emulation::UndoLoadSuspendPointChangedEvent>(
      [this](const emulation::UndoLoadSuspendPointChangedEvent &) {
        QMetaObject::invokeMethod(this, [this] { emit canUndoLoadSuspendPointChanged(); }, Qt::QueuedConnection);
      });
}

QtEmulationServiceProxy::~QtEmulationServiceProxy() = default;

bool QtEmulationServiceProxy::isGameRunning() const { return m_emulationService->isGameRunning(); }

QString QtEmulationServiceProxy::getCurrentGameName() const {
  return QString::fromStdString(m_emulationService->getCurrentGameName().value_or(""));
}

QString QtEmulationServiceProxy::getCurrentContentHash() const {
  const auto entry = m_emulationService->getCurrentEntry();
  if (entry.has_value()) {
    return QString::fromStdString(entry->contentHash);
  }

  return "";
}

int QtEmulationServiceProxy::getCurrentEntryId() const {
  const auto entry = m_emulationService->getCurrentEntry();
  if (entry.has_value()) {
    return entry->id;
  }

  return -1;
}

int QtEmulationServiceProxy::getCurrentPlatformId() const {
  const auto entry = m_emulationService->getCurrentEntry();
  if (entry.has_value()) {
    return entry->platformId;
  }

  return -1;
}

QString QtEmulationServiceProxy::getCurrentPlatformName() const {
  const auto platform = m_emulationService->getCurrentPlatform();
  if (platform.has_value()) {
    return QString::fromStdString(platform->name);
  }

  return {};
}

int QtEmulationServiceProxy::getCurrentSaveSlotNumber() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return -1;
  }

  return instance->getSaveSlotNumber();
}

bool QtEmulationServiceProxy::isRewindEnabled() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return false;
  }

  return instance->isRewindEnabled();
}

QString QtEmulationServiceProxy::getPictureMode() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return "";
  }

  return QString::fromStdString(instance->getPictureMode());
}

QString QtEmulationServiceProxy::getAspectRatioMode() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return "";
  }

  return QString::fromStdString(instance->getAspectRatioMode());
}

int QtEmulationServiceProxy::getIntegerScale() const {

  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return 0;
  }

  return instance->getIntegerScale();
}

void QtEmulationServiceProxy::loadEntry(const int entryId) {
  emit gameLoadStarted();
  QThreadPool::globalInstance()->start([this, entryId] { m_emulationService->loadEntry(entryId); });
}

void QtEmulationServiceProxy::stopEmulation() { m_emulationService->stopEmulation(); }

void QtEmulationServiceProxy::resetGame() { m_emulationService->resetGame(); }

bool QtEmulationServiceProxy::isSuspended() const { return m_emulationService->isSuspended(); }

bool QtEmulationServiceProxy::canUndoLoadSuspendPoint() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  return instance != nullptr && instance->canUndoLoadSuspendPoint();
}

void QtEmulationServiceProxy::suspend() { m_emulationService->suspend(); }

void QtEmulationServiceProxy::resume() { m_emulationService->resume(); }

void QtEmulationServiceProxy::writeSuspendPoint(const int index) {
  m_emulationService->submitToCurrentEmulator(
      {.type = emulation::EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = index});
}

void QtEmulationServiceProxy::loadSuspendPoint(const int index) {
  m_emulationService->submitToCurrentEmulator(
      {.type = emulation::EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = index});
}

void QtEmulationServiceProxy::undoLoadSuspendPoint() {
  m_emulationService->submitToCurrentEmulator({.type = emulation::EmulatorCommandType::UndoLoadSuspendPoint});
}

void QtEmulationServiceProxy::openRewindMenu() {
  m_emulationService->submitToCurrentEmulator({.type = emulation::EmulatorCommandType::EmitRewindPoints});
}

int QtEmulationServiceProxy::controllerPortCount() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  return instance ? static_cast<int>(instance->getControllerPortCount()) : 0;
}

QVariantList QtEmulationServiceProxy::controllerVariantsForPort(const int port) const {
  QVariantList result;
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance || port < 0) {
    return result;
  }
  const auto p = static_cast<unsigned>(port);
  const auto selected = instance->getSelectedControllerVariant(p);
  for (const auto &variant : instance->getAvailableControllerVariants(p)) {
    QVariantMap entry;
    entry["coreDeviceId"] = static_cast<int>(variant.coreDeviceId);
    entry["name"] = QString::fromStdString(variant.friendlyName);
    entry["deviceClass"] = static_cast<int>(variant.deviceClass);
    entry["isCurrent"] = variant.coreDeviceId == selected;
    result.append(entry);
  }
  return result;
}

void QtEmulationServiceProxy::setControllerVariant(const int port, const int coreDeviceId) {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance || port < 0) {
    return;
  }
  instance->setPortControllerVariant(static_cast<unsigned>(port), static_cast<unsigned>(coreDeviceId));
  emit controllerDevicesChanged();
}

uint64_t QtEmulationServiceProxy::getSecondsSinceStart() const {
  const auto instance = m_emulationService->getCurrentEmulatorInstance();
  if (!instance) {
    return 0;
  }

  return instance->getSecondsSinceStart();
}
} // namespace firelight::gui
