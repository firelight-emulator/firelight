#pragma once

#include "port_setup.hpp"

#include <cstddef>
#include <functional>
#include <mutex>

namespace firelight::controls {

/// The port setup of the running game. A port is plugged in when a player takes its slot, and keeps its controller
/// type until the session ends, so a pad that disconnects leaves a neutral controller behind rather than an unplugged
/// port
class SessionPortSetupSource final : public IPortSetupSource {
public:
  SessionPortSetupSource();

  /// Starts a session with nothing plugged in. Ports get this type when they're plugged in
  void begin(platforms::ControllerTypeId defaultType);
  void end();

  void plugIn(std::size_t port);

  void setPortType(std::size_t port, std::optional<platforms::ControllerTypeId> type);

  [[nodiscard]] std::shared_ptr<const PortSetup> getCurrent() const override;

private:
  void change(std::size_t port, const std::function<void(PortAssignment &)> &edit);

  mutable std::mutex m_mutex;
  std::optional<platforms::ControllerTypeId> m_defaultType;
  std::shared_ptr<const PortSetup> m_setup;
};

} // namespace firelight::controls
