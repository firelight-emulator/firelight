#pragma once

#include <firelight/input/binding.hpp>
#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/key.hpp>
#include <firelight/platforms/controller_type.hpp>

#include <map>
#include <optional>
#include <vector>

namespace firelight::input {

struct DefaultBinding {
  BindTarget target;
  GamepadInput input;
};

[[nodiscard]] const std::vector<DefaultBinding> &defaultPadBindings(const platforms::ControllerTypeId &type);

[[nodiscard]] const std::map<GamepadInput, Key> &defaultKeys();
[[nodiscard]] std::optional<Key> defaultKey(GamepadInput input);

[[nodiscard]] BindingSet defaultBindings(const platforms::ControllerTypeId &type, DeviceType device);

} // namespace firelight::input
