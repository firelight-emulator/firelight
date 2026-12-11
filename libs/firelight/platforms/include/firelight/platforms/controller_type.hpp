#pragma once

#include <firelight/platforms/control.hpp>
#include <firelight/platforms/controller_input_descriptor.hpp>

#include <compare>
#include <string>
#include <vector>

namespace firelight::platforms {

/// Gets stored as part of mappings
struct ControllerTypeId {
  std::string value;
  auto operator<=>(const ControllerTypeId &) const = default;
};

struct ControllerType {
  unsigned id = 0;
  std::string name;
  std::string imageUrl;
  input::GamepadInputClass deviceClass = input::GamepadInputClass::Joypad;
  std::vector<PlatformInputDescriptor> inputs;

  // These will replace the stuff above
  ControllerTypeId typeId;
  std::vector<Control> controls;
};

} // namespace firelight::platforms
