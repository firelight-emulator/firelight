#include "session_input.hpp"

#include <emulation/emulation_service.hpp>
#include <firelight/platforms/platform_catalog.hpp>

namespace firelight::input {

SessionInput::SessionInput(controls::SessionPortSetupSource &ports, InputService &input,
                           controls::IControllerFeedback &feedback)
    : m_ports(ports), m_input(input), m_feedback(feedback) {
  m_started = EventDispatcher::instance().subscribe<emulation::EmulationStartedEvent>(
      [this](const emulation::EmulationStartedEvent &event) {
        const auto platform = platforms::getPlatform(event.platformId);
        if (platform && !platform->controllerTypes.empty()) {
          m_ports.begin(platform->controllerTypes.front().typeId);
        } else {
          m_ports.end();
        }
        m_input.applyGameContext(event.contentHash, event.platformId);
        plugInPlayers();
      });

  m_stopped = EventDispatcher::instance().subscribe<emulation::EmulationStoppedEvent>(
      [this](const emulation::EmulationStoppedEvent &) {
        m_feedback.stopAllFeedback();
        m_input.clearGameContext();
        m_ports.end();
      });

  m_paused = EventDispatcher::instance().subscribe<emulation::GamePausedChangedEvent>(
      [this](const emulation::GamePausedChangedEvent &event) {
        if (event.paused) {
          m_feedback.stopAllFeedback();
        }
      });

  m_connected = EventDispatcher::instance().subscribe<GamepadConnectedEvent>(
      [this](const GamepadConnectedEvent &) { plugInPlayers(); });

  m_reordered = EventDispatcher::instance().subscribe<GamepadOrderChangedEvent>(
      [this](const GamepadOrderChangedEvent &) { plugInPlayers(); });
}

void SessionInput::plugInPlayers() {
  for (const auto &gamepad : m_input.listGamepads()) {
    if (gamepad && gamepad->getPlayerIndex() >= 0) {
      m_ports.plugIn(static_cast<std::size_t>(gamepad->getPlayerIndex()));
    }
  }
}

} // namespace firelight::input
