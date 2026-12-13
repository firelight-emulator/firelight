#include <firelight/controls/session_port_setup_source.hpp>

namespace firelight::controls {

SessionPortSetupSource::SessionPortSetupSource() : m_setup(std::make_shared<const PortSetup>()) {}

void SessionPortSetupSource::begin(platforms::ControllerTypeId defaultType) {
  std::lock_guard lock(m_mutex);
  m_defaultType = std::move(defaultType);
  m_setup = std::make_shared<const PortSetup>();
}

void SessionPortSetupSource::end() {
  std::lock_guard lock(m_mutex);
  m_defaultType.reset();
  m_setup = std::make_shared<const PortSetup>();
}

void SessionPortSetupSource::plugIn(const std::size_t port) {
  std::lock_guard lock(m_mutex);
  if (!m_defaultType) {
    return;
  }
  change(port, [this](PortAssignment &assignment) {
    if (!assignment.type) {
      assignment.type = m_defaultType;
    }
  });
}

void SessionPortSetupSource::setPortType(const std::size_t port, std::optional<platforms::ControllerTypeId> type) {
  std::lock_guard lock(m_mutex);
  change(port, [&type](PortAssignment &assignment) { assignment.type = std::move(type); });
}

std::shared_ptr<const PortSetup> SessionPortSetupSource::getCurrent() const {
  std::lock_guard lock(m_mutex);
  return m_setup;
}

void SessionPortSetupSource::change(const std::size_t port, const std::function<void(PortAssignment &)> &edit) {
  auto setup = *m_setup;
  if (setup.ports.size() <= port) {
    setup.ports.resize(port + 1);
  }
  edit(setup.ports[port]);
  m_setup = std::make_shared<const PortSetup>(std::move(setup));
}

} // namespace firelight::controls
