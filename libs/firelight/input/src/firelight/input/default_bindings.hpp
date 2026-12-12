#pragma once

#include <firelight/input/binding.hpp>
#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/gamepad_type.hpp>
#include <firelight/platforms/controller_type.hpp>

#include <vector>

namespace firelight::input {

struct DefaultBinding {
  BindTarget target;
  GamepadInput input;
};

[[nodiscard]] const std::vector<DefaultBinding> &defaultPadBindings(const platforms::ControllerTypeId &type);

[[nodiscard]] BindingSet defaultBindings(const platforms::ControllerTypeId &type, DeviceType device);

} // namespace firelight::input
