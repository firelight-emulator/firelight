#pragma once

#include <firelight/controls/feedback.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/input_service.hpp>

namespace firelight::input {

/// Tells input about the running game: its bindings, and a controller in each player's port
class SessionInput {
public:
  SessionInput(controls::SessionPortSetupSource &ports, InputService &input, controls::IControllerFeedback &feedback);

private:
  void plugInPlayers();

  controls::SessionPortSetupSource &m_ports;
  InputService &m_input;
  controls::IControllerFeedback &m_feedback;
  ScopedConnection m_started;
  ScopedConnection m_stopped;
  ScopedConnection m_connected;
  ScopedConnection m_reordered;
  ScopedConnection m_paused;
};

} // namespace firelight::input
