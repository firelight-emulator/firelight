#pragma once

#include "app/emulation/emulation_service.hpp"
#include "app/emulation/shortcut_actions.hpp"

#include <firelight/event_dispatcher.hpp>

#include <QObject>
#include <atomic>

namespace firelight::cli {

class LaunchVerifier final : public QObject {
public:
  LaunchVerifier(emulation::EmulationService &emulationService, emulation::ShortcutActions &shortcutActions, int frames,
                 bool exitsOnClose);

  [[nodiscard]] bool passed() const;

private:
  void frameRan();

  emulation::EmulationService &m_emulationService;
  emulation::ShortcutActions &m_shortcutActions;
  std::atomic<int> m_framesLeft;

  ScopedConnection m_startedConnection;
  ScopedConnection m_failedConnection;
  ScopedConnection m_stoppedConnection;
};

} // namespace firelight::cli
