#pragma once

#include "libretro/libretro.h"

#include <firelight/controls/layout.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace firelight::libretro {

/// These are the values that the core will pass to the input callback for a given control
/// For example we will encode that in Gambatte the "A" button is device RETRO_DEVICE_JOYPAD, index 0, id RETRO_DEVICE_ID_JOYPAD_A
/// So when the core calls the input callback we just do a lookup on a port device's encodings to get the relevant
/// control id and part
struct RetropadInputQueryValues {
  unsigned device;
  unsigned index;
  unsigned id;
};

struct Encoding {
  platforms::ControlId control;
  controls::Part part;
  RetropadInputQueryValues queryValues;
  bool inverted = false;
};

struct PortDevice {
  platforms::ControllerTypeId type;
  unsigned retroDevice;
  std::vector<unsigned> ports; /// The ports this device can be plugged into (starts at 0)
  std::vector<Encoding> encodings;
};

// How one core reads the controllers of one platform
struct CoreInputProfile {
  std::vector<PortDevice> devices;
  unsigned unpluggedDevice = RETRO_DEVICE_NONE;
  std::map<std::string, std::string> pinnedOptions;
  std::optional<platforms::ControlId> microphoneControl;

  [[nodiscard]] const PortDevice *findDevice(const platforms::ControllerTypeId &type) const {
    const auto it = std::ranges::find(devices, type, &PortDevice::type);
    return it == devices.end() ? nullptr : &*it;
  }
};

} // namespace firelight::libretro
