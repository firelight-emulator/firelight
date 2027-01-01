#include <firelight/libretro/core_input_adapter.hpp>

#include <algorithm>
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
    for (const auto &[control, part, query, inverted] : device->encodings) {
      if (const auto slot = layout->indexOf(control, part)) {
        m_ports[port].answers[{query.device, query.index, query.id}].push_back({*slot, inverted});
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

  const auto &[layout, answers] = m_ports[port];
  const auto frame = m_input.getFrame(static_cast<int>(port));
  if (frame.layout != layout) {
    return 0;
  }

  const auto valueOf = [&](const Slot &slot) -> int16_t {
    const auto value = frame.values[slot.index];
    return slot.inverted ? static_cast<int16_t>(value == 0) : value;
  };

  if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD && id == RETRO_DEVICE_ID_JOYPAD_MASK) {
    uint16_t mask = 0;
    for (const auto &[query, querySlots] : answers) {
      const auto &[queryDevice, queryIndex, queryId] = query;
      if (queryDevice == RETRO_DEVICE_JOYPAD && queryIndex == 0 && queryId < 16 &&
          std::ranges::any_of(querySlots, [&](const Slot &slot) { return valueOf(slot) != 0; })) {
        mask |= static_cast<uint16_t>(1u << queryId);
      }
    }
    return static_cast<int16_t>(mask);
  }

  const auto found = answers.find({device & RETRO_DEVICE_MASK, index, id});
  if (found == answers.end()) {
    return 0;
  }

  for (const auto &slot : found->second) {
    if (const auto value = valueOf(slot); value != 0) {
      return value;
    }
  }
  return 0;
}

bool CoreInputAdapter::isMicrophoneButtonHeld() {
  if (!m_profile.microphoneControl) {
    return false;
  }

  if (!m_polled) {
    poll();
  }

  for (std::size_t port = 0; port < m_ports.size(); ++port) {
    const auto *layout = m_ports[port].layout;
    const auto frame = m_input.getFrame(static_cast<int>(port));
    if (layout == nullptr || frame.layout != layout) {
      continue;
    }

    if (const auto slot = layout->indexOf(*m_profile.microphoneControl, controls::Part::Value);
        slot && frame.values[*slot] != 0) {
      return true;
    }
  }

  return false;
}

std::optional<std::string> CoreInputAdapter::pinnedOption(const std::string &key) const {
  const auto it = m_profile.pinnedOptions.find(key);
  return it == m_profile.pinnedOptions.end() ? std::nullopt : std::optional(it->second);
}

} // namespace firelight::libretro
