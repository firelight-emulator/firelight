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
    case SourceType::MouseButton:
      return state.mouse && code >= 0 && code < static_cast<int>(state.mouse->buttons.size()) &&
                     state.mouse->buttons[code]
                 ? FULL
                 : 0;
    case SourceType::Pointer:
    case SourceType::MouseMotion:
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

bool hasSource(const BindingSet &bindings, const platforms::ControlId &control, const SourceType type) {
  const auto list = find(bindings, BindTarget{control});
  return list && std::ranges::any_of(*list, [type](const Binding &binding) { return binding.source.type == type; });
}

// A pointer or mouse binding is stored once on the control and drives all of its parts
int16_t evaluatePointer(const DeviceState &state, const BindingSet &bindings, const controls::ControlValue &value) {
  if (!state.mouse || !state.mouse->position || !hasSource(bindings, value.control, SourceType::Pointer)) {
    return 0;
  }

  switch (value.part) {
  case controls::Part::X:
    return state.mouse->position->first;
  case controls::Part::Y:
    return state.mouse->position->second;
  case controls::Part::OnScreen:
    return 1;
  case controls::Part::Value:
    return 0;
  }

  return 0;
}

int16_t evaluateRelative(const DeviceState &state, const BindingSet &bindings, const controls::ControlValue &value) {
  if (!state.mouse || !hasSource(bindings, value.control, SourceType::MouseMotion)) {
    return 0;
  }

  switch (value.part) {
  case controls::Part::X:
    return state.mouse->motionX;
  case controls::Part::Y:
    return state.mouse->motionY;
  case controls::Part::OnScreen:
  case controls::Part::Value:
    return 0;
  }

  return 0;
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
    return evaluatePointer(state, bindings, value);
  case platforms::ControlKind::Relative:
    return evaluateRelative(state, bindings, value);
  }

  return 0;
}

} // namespace firelight::input
