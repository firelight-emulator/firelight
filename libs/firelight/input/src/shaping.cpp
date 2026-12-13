#include <firelight/input/shaping.hpp>

#include <cmath>

namespace firelight::input {
namespace {

constexpr float AXIS_MAX = 32767.0f;

float valueOf(const DeviceState &state, const GamepadInput input) {
  const auto it = state.inputValues.find(input);
  return it != state.inputValues.end() ? static_cast<float>(it->second) / AXIS_MAX : 0.0f;
}

void writeAxis(DeviceState &state, const GamepadInput negative, const GamepadInput positive, const float value) {
  const auto scaled = static_cast<int16_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * AXIS_MAX));
  state.inputValues[positive] = std::max<int16_t>(scaled, 0);
  state.inputValues[negative] = std::max<int16_t>(static_cast<int16_t>(-scaled), 0);
}

void shapeStick(DeviceState &state, const AxisSettings &settings, const GamepadInput left, const GamepadInput right,
                const GamepadInput up, const GamepadInput down) {
  if (!state.inputValues.contains(left) && !state.inputValues.contains(right) && !state.inputValues.contains(up) &&
      !state.inputValues.contains(down)) {
    return;
  }

  const float x = valueOf(state, right) - valueOf(state, left);
  const float y = valueOf(state, down) - valueOf(state, up);
  const float distance = std::hypot(x, y);
  const float scale = distance > 0.0f ? settings.shapeMagnitude(std::min(distance, 1.0f)) / distance : 0.0f;

  writeAxis(state, left, right, x * scale);
  writeAxis(state, up, down, y * scale);
}

void shapeTrigger(DeviceState &state, const TriggerSettings &settings, const GamepadInput trigger) {
  const auto it = state.inputValues.find(trigger);
  if (it == state.inputValues.end()) {
    return;
  }

  const float deadzone = std::clamp(settings.deadzone, 0.0f, 0.99f);
  const float value = std::max(valueOf(state, trigger) - deadzone, 0.0f) / (1.0f - deadzone);
  it->second = static_cast<int16_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * AXIS_MAX));
}

} // namespace

void shapeSticks(DeviceState &state, const AnalogSettings &settings) {
  shapeStick(state, settings.leftStick, LeftStickLeft, LeftStickRight, LeftStickUp, LeftStickDown);
  shapeStick(state, settings.rightStick, RightStickLeft, RightStickRight, RightStickUp, RightStickDown);
  shapeTrigger(state, settings.leftTrigger, LeftTrigger);
  shapeTrigger(state, settings.rightTrigger, RightTrigger);
}

} // namespace firelight::input
