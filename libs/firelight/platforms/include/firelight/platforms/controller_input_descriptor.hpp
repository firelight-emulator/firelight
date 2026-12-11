#pragma once
#include <firelight/input/gamepad_input.hpp>

#include <string>

namespace firelight::platforms {

struct PlatformInputDescriptor {
  std::string name;
  input::GamepadInput virtualInput;
};

} // namespace firelight::platforms
