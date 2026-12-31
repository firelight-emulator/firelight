#include "cli/launch_verifier.hpp"

#include <QCoreApplication>
#include <spdlog/spdlog.h>

namespace firelight::cli {

LaunchVerifier::LaunchVerifier(emulation::EmulationService &emulationService,
                               emulation::ShortcutActions &shortcutActions, const int frames, const bool exitsOnClose)
    : m_emulationService(emulationService), m_shortcutActions(shortcutActions), m_framesLeft(frames) {
  m_startedConnection = EventDispatcher::instance().subscribe<emulation::EmulationStartedEvent>(
      [this](const emulation::EmulationStartedEvent &) {
        m_emulationService.getCurrentEmulatorInstance()->setFrameListener([this] { frameRan(); });
      });

  m_failedConnection = EventDispatcher::instance().subscribe<emulation::GameLoadFailedEvent>(
      [this](const emulation::GameLoadFailedEvent &event) {
        spdlog::error("The launch failed: {}", event.reason);
        QMetaObject::invokeMethod(this, [] { QCoreApplication::quit(); }, Qt::QueuedConnection);
      });

  // Without --exit-on-close the app won't close itself after verifying so we do it
  if (!exitsOnClose) {
    m_stoppedConnection = EventDispatcher::instance().subscribe<emulation::EmulationStoppedEvent>(
        [this](const emulation::EmulationStoppedEvent &) {
          QMetaObject::invokeMethod(this, [] { QCoreApplication::quit(); }, Qt::QueuedConnection);
        });
  }
}

bool LaunchVerifier::passed() const { return m_framesLeft <= 0; }

void LaunchVerifier::frameRan() {
  if (--m_framesLeft == 0) {
    QMetaObject::invokeMethod(
        this, [this] { m_shortcutActions.handle("exit_game", input::ShortcutPhase::Started); }, Qt::QueuedConnection);
  }
}

} // namespace firelight::cli
