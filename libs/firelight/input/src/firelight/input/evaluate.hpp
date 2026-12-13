#pragma once

#include <firelight/controls/layout.hpp>
#include <firelight/input/binding.hpp>
#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/key.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace firelight::input {

struct MouseState {
  std::optional<std::pair<int16_t, int16_t>> position;
  std::array<bool, 3> buttons{}; // left, right, middle
  int16_t motionX = 0; // since the previous poll
  int16_t motionY = 0;
};

/// What one device has held right now
struct DeviceState {
  std::map<GamepadInput, int16_t> inputValues;
  std::map<GamepadInput, bool> pressed; // last pressed state seen by hotkeys and menu navigation
  std::vector<Key> pressedKeys;
  std::optional<MouseState> mouse; // only on the port the mouse drives
};

/// What a toggle or turbo binding remembers between polls
struct BindingMemory {
  bool wasHeld = false;
  bool latched = false;       // a toggle's state
  uint64_t pressedAtPoll = 0; // when turbo's on/off pattern started
};

/// Keyed by device instance id, target and the binding's index in its list
using BindingMemories = std::map<std::tuple<int, BindTarget, std::size_t>, BindingMemory>;

/// The value of one layout entry for one device, as the frame wants it: 0 or 1 for a button, -32767 to 32767 for an
/// axis or stick part, and 0 for anything a binding can't drive yet (pointers, relative movement)
///
/// Several bindings on one target combine: a button is pressed if any of them is, and each half of an axis takes
/// its strongest binding before the negative half is taken from the positive one
///
/// @param poll The number of this poll, which turbo counts in
[[nodiscard]] int16_t evaluate(int instanceId, const DeviceState &state, const BindingSet &bindings,
                               const controls::ControlValue &value, BindingMemories &memories, uint64_t poll);

} // namespace firelight::input
