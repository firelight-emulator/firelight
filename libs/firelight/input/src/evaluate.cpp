#include <firelight/input/evaluate.hpp>

#include <algorithm>
#include <cmath>

namespace firelight::input {
namespace {

constexpr int FULL = 32767;

int sourceValue(const DeviceState &state, const InputSource &source) {
  const auto read = [&](const int code) -> int {
    switch (source.type) {
    case SourceType::Button: {
      const auto it = state.inputValues.find(static_cast<GamepadInput>(code));
      return it == state.inputValues.end() ? 0 : std::clamp<int>(it->second, 0, FULL);
    }
    case SourceType::Key:
      return std::ranges::find(state.pressedKeys, static_cast<Key>(code)) != state.pressedKeys.end() ? FULL : 0;
    case SourceType::None:
      return 0;
    }

    return 0;
  };

  for (const auto modifier : source.modifiers) {
    if (read(modifier) < FULL / 2) {
      return 0;
    }
  }

  return read(source.code);
}

bool isHeld(const DeviceState &state, const Binding &binding) {
  const auto value = sourceValue(state, binding.source);
  return value > 0 && value >= binding.threshold * FULL;
}

/// Applies toggle and turbo to whether a binding's source is held
bool applyModes(const Binding &binding, const bool held, BindingMemory &memory, const uint64_t poll) {
  const bool pressedNow = held && !memory.wasHeld;
  memory.wasHeld = held;

  bool active = held;
  if (binding.toggle) {
    if (pressedNow) {
      memory.latched = !memory.latched;
    }
    active = memory.latched;
  }

  if (pressedNow) {
    memory.pressedAtPoll = poll;
  }

  if (binding.turbo.enabled && active) {
    // On for N polls, then off for N, counted from the press so the first frame always registers
    const double rate = binding.turbo.rateHz > 0.0f ? binding.turbo.rateHz : 10.0;
    const auto halfPeriod = std::max<uint64_t>(1, std::llround(60.0 / rate / 2.0));
    active = (poll - memory.pressedAtPoll) / halfPeriod % 2 == 0;
  }

  return active;
}

const std::vector<Binding> *find(const BindingSet &bindings, const BindTarget &target) {
  const auto it = bindings.find(target);
  return it == bindings.end() ? nullptr : &it->second;
}

int16_t evaluateButton(const int instanceId, const DeviceState &state, const BindingSet &bindings,
                       const BindTarget &target, BindingMemories &memories, const uint64_t poll) {
  const auto list = find(bindings, target);
  if (!list) {
    return 0;
  }

  bool pressed = false;
  for (std::size_t i = 0; i < list->size(); ++i) {
    auto &memory = memories[{instanceId, target, i}];
    pressed |= applyModes((*list)[i], isHeld(state, (*list)[i]), memory, poll);
  }

  return pressed ? 1 : 0;
}

int strongest(const DeviceState &state, const BindingSet &bindings, const BindTarget &target) {
  const auto list = find(bindings, target);
  if (!list) {
    return 0;
  }

  int value = 0;
  for (const auto &binding : *list) {
    value = std::max(value, sourceValue(state, binding.source));
  }

  return value;
}

int16_t evaluateAxis(const DeviceState &state, const BindingSet &bindings, const controls::ControlValue &value) {
  const auto positive = strongest(state, bindings, {value.control, value.part, Sign::Positive});
  const auto negative = strongest(state, bindings, {value.control, value.part, Sign::Negative});

  return static_cast<int16_t>(std::clamp(positive - negative, -FULL, FULL));
}

} // namespace

int16_t evaluate(const int instanceId, const DeviceState &state, const BindingSet &bindings,
                 const controls::ControlValue &value, BindingMemories &memories, const uint64_t poll) {
  switch (value.kind) {
  case platforms::ControlKind::Button:
    return evaluateButton(instanceId, state, bindings, {value.control, value.part, Sign::Positive}, memories, poll);
  case platforms::ControlKind::Axis:
  case platforms::ControlKind::Stick:
    return evaluateAxis(state, bindings, value);
  case platforms::ControlKind::Pointer:
  case platforms::ControlKind::Relative:
    return 0; // these need a mouse source
  }

  return 0;
}

} // namespace firelight::input
