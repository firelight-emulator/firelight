#pragma once

#include "core_input_profile.hpp"

#include <firelight/controls/frame.hpp>
#include <firelight/controls/port_setup.hpp>

#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace firelight::libretro {

// What the adapter needs to tell a running core
class ICoreControl {
public:
  virtual ~ICoreControl() = default;
  virtual void setControllerPortDevice(unsigned port, unsigned device) = 0;
};

/// Given to a core to answer the input callbacks
class CoreInputAdapter {
public:
  CoreInputAdapter(CoreInputProfile profile, const controls::LayoutRegistry &layouts,
                   controls::IControllerInput &input);

  void applyPorts(const controls::PortSetup &setup, ICoreControl &core);

  void beginFrame();

  void poll();

  [[nodiscard]] int16_t getState(unsigned port, unsigned device, unsigned index, unsigned id);

private:
  using RetropadInputQueryValues = std::tuple<unsigned, unsigned, unsigned>; // device, index, id

  struct Port {
    const controls::ControllerLayout *layout = nullptr;
    std::map<RetropadInputQueryValues, uint16_t> slots; // which value in the frame answers each question
  };

  CoreInputProfile m_profile;
  const controls::LayoutRegistry &m_layouts;
  controls::IControllerInput &m_input;
  std::vector<Port> m_ports;
  bool m_polled = false;
};

} // namespace firelight::libretro
