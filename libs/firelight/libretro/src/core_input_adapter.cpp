#include <firelight/libretro/core_input_adapter.hpp>

#include <spdlog/spdlog.h>
#include <utility>

namespace firelight::libretro {

CoreInputAdapter::CoreInputAdapter(CoreInputProfile profile, const controls::LayoutRegistry &layouts,
                                   controls::IControllerInput &input, const controls::IPortSetupSource &ports)
    : m_profile(std::move(profile)), m_layouts(layouts), m_input(input), m_portSource(ports) {}

void CoreInputAdapter::applyPorts(const controls::PortSetup &setup, ICoreControl &core) {
  m_ports.assign(setup.ports.size(), {});

  for (unsigned port = 0; port < setup.ports.size(); ++port) {
    const auto &type = setup.ports[port].type;
    const auto *device = type ? m_profile.findDevice(*type) : nullptr;
    const auto *layout = type ? m_layouts.find(*type) : nullptr;

    if (device == nullptr || layout == nullptr || std::ranges::find(device->ports, port) == device->ports.end()) {
      if (type) {
        spdlog::warn("This core can't use a {} in port {}", type->value, port + 1);
      }
      core.setControllerPortDevice(port, m_profile.unpluggedDevice);
      continue;
    }

    m_ports[port].layout = layout;
    for (const auto &[control, part, query] : device->encodings) {
      if (const auto slot = layout->indexOf(control, part)) {
        m_ports[port].slots[{query.device, query.index, query.id}] = *slot;
      } else {
        spdlog::warn("{} has no control {}", type->value, control.value);
      }
    }

    core.setControllerPortDevice(port, device->retroDevice);
  }
}

void CoreInputAdapter::beginFrame(ICoreControl &core) {
  if (auto setup = m_portSource.getCurrent(); setup && setup != m_appliedSetup) {
    applyPorts(*setup, core);
    m_appliedSetup = std::move(setup);
  }
  m_polled = false;
}

void CoreInputAdapter::poll() {
  if (!m_polled) {
    m_input.poll();
    m_polled = true;
  }
}

int16_t CoreInputAdapter::getState(const unsigned port, const unsigned device, const unsigned index, const unsigned id) {
  if (!m_polled) {
    poll();
  }

  if (port >= m_ports.size()) {
    return 0;
  }

  const auto &[layout, slots] = m_ports[port];
  const auto frame = m_input.getFrame(static_cast<int>(port));
  if (frame.layout != layout) {
    return 0;
  }

  if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD && id == RETRO_DEVICE_ID_JOYPAD_MASK) {
    uint16_t mask = 0;
    for (const auto &[query, slot] : slots) {
      const auto &[queryDevice, queryIndex, queryId] = query;
      if (queryDevice == RETRO_DEVICE_JOYPAD && queryIndex == 0 && queryId < 16 && frame.values[slot] != 0) {
        mask |= static_cast<uint16_t>(1u << queryId);
      }
    }
    return static_cast<int16_t>(mask);
  }

  const auto slot = slots.find({device & RETRO_DEVICE_MASK, index, id});
  if (slot == slots.end()) {
    return 0;
  }

  return frame.values[slot->second];
}

} // namespace firelight::libretro
