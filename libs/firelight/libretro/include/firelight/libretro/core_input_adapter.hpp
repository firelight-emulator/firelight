#pragma once

#include "core_control.hpp"
#include "core_input_profile.hpp"

#include <firelight/controls/frame.hpp>
#include <firelight/controls/port_setup.hpp>

#include <memory>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace firelight::libretro {

/// Given to a core to answer the input callbacks
class CoreInputAdapter {
public:
  CoreInputAdapter(CoreInputProfile profile, const controls::LayoutRegistry &layouts,
                   controls::IControllerInput &input, const controls::IPortSetupSource &ports);

  void beginFrame(ICoreControl &core);

  void poll();

  [[nodiscard]] int16_t getState(unsigned port, unsigned device, unsigned index, unsigned id);

  [[nodiscard]] bool isMicrophoneButtonHeld();

  [[nodiscard]] std::optional<std::string> pinnedOption(const std::string &key) const;

private:
  void applyPorts(const controls::PortSetup &setup, ICoreControl &core);

  using RetropadInputQueryValues = std::tuple<unsigned, unsigned, unsigned>; // device, index, id

  struct Slot {
    uint16_t index;
    bool inverted;
  };

  struct Port {
    const controls::ControllerLayout *layout = nullptr;
    std::map<RetropadInputQueryValues, std::vector<Slot>> answers; // the frame values that answer each question
  };

  CoreInputProfile m_profile;
  const controls::LayoutRegistry &m_layouts;
  controls::IControllerInput &m_input;
  const controls::IPortSetupSource &m_portSource;
  std::shared_ptr<const controls::PortSetup> m_appliedSetup;
  std::vector<Port> m_ports;
  bool m_polled = false;
};

} // namespace firelight::libretro
