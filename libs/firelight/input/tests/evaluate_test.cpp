#include <firelight/input/evaluate.hpp>

#include <gtest/gtest.h>

namespace firelight::input {

namespace {
using controls::ControlValue;
using controls::Part;
using platforms::ControlId;
using platforms::ControlKind;

const ControlValue A{ControlId{"a"}, Part::Value, ControlKind::Button};
const ControlValue STICK_X{ControlId{"stick"}, Part::X, ControlKind::Stick};
const ControlValue STICK_Y{ControlId{"stick"}, Part::Y, ControlKind::Stick};

const BindTarget A_TARGET{ControlId{"a"}};
const BindTarget LEFT{ControlId{"stick"}, Part::X, Sign::Negative};
const BindTarget RIGHT{ControlId{"stick"}, Part::X, Sign::Positive};
const BindTarget UP{ControlId{"stick"}, Part::Y, Sign::Negative};

Binding pad(const GamepadInput input) { return Binding{.source = {.type = SourceType::Button, .code = input}}; }

const ControlValue AIM_X{ControlId{"aim"}, Part::X, ControlKind::Pointer};
const ControlValue AIM_Y{ControlId{"aim"}, Part::Y, ControlKind::Pointer};
const ControlValue AIM_ON_SCREEN{ControlId{"aim"}, Part::OnScreen, ControlKind::Pointer};
const ControlValue MOTION_X{ControlId{"motion"}, Part::X, ControlKind::Relative};
const ControlValue MOTION_Y{ControlId{"motion"}, Part::Y, ControlKind::Relative};
const BindTarget AIM{ControlId{"aim"}};
const BindTarget MOTION{ControlId{"motion"}};

Binding mouse(const SourceType type, const int code = 0) { return Binding{.source = {.type = type, .code = code}}; }

Binding key(const Key code, const std::vector<Key> &modifiers = {}) {
  Binding binding{.source = {.type = SourceType::Key, .code = static_cast<int>(code)}};
  for (const auto modifier : modifiers) {
    binding.source.modifiers.push_back(static_cast<int>(modifier));
  }
  return binding;
}

class EvaluateTest : public testing::Test {
protected:
  int16_t read(const ControlValue &value, const int instanceId = 7) {
    return evaluate(instanceId, m_state, m_bindings, value, m_memories, m_poll);
  }

  /// Reads a value once per poll, for things that change over time
  std::vector<int16_t> readPolls(const ControlValue &value, const int polls) {
    std::vector<int16_t> values;
    for (int i = 0; i < polls; ++i) {
      ++m_poll;
      values.push_back(read(value));
    }
    return values;
  }

  DeviceState m_state;
  BindingSet m_bindings;
  BindingMemories m_memories;
  uint64_t m_poll = 1;
};
} // namespace

TEST_F(EvaluateTest, AHeldPadButtonPressesTheButtonItIsBoundTo) {
  m_bindings[A_TARGET] = {pad(SouthFace)};
  EXPECT_EQ(read(A), 0);

  m_state.inputValues[SouthFace] = 32767;
  EXPECT_EQ(read(A), 1);
}

TEST_F(EvaluateTest, AKeyPressesTheButtonOnlyWithItsModifierHeld) {
  m_bindings[A_TARGET] = {key(Key::X, {Key::LeftShift})};

  m_state.pressedKeys = {Key::X};
  EXPECT_EQ(read(A), 0);

  m_state.pressedKeys = {Key::X, Key::LeftShift};
  EXPECT_EQ(read(A), 1);
}

TEST_F(EvaluateTest, AnAnalogSourceHasToPassItsThreshold) {
  m_bindings[A_TARGET] = {pad(RightTrigger)};

  m_state.inputValues[RightTrigger] = 10000;
  EXPECT_EQ(read(A), 0);
  m_state.inputValues[RightTrigger] = 20000;
  EXPECT_EQ(read(A), 1);

  m_bindings[A_TARGET].front().threshold = 0.9f;
  EXPECT_EQ(read(A), 0);
}

TEST_F(EvaluateTest, AStickReadsBothDirectionsOfItsBindings) {
  m_bindings[LEFT] = {pad(LeftStickLeft)};
  m_bindings[RIGHT] = {pad(LeftStickRight)};
  m_bindings[UP] = {pad(LeftStickUp)};

  m_state.inputValues[LeftStickLeft] = 20000;
  EXPECT_EQ(read(STICK_X), -20000);

  m_state.inputValues[LeftStickLeft] = 0;
  m_state.inputValues[LeftStickRight] = 30000;
  EXPECT_EQ(read(STICK_X), 30000);

  m_state.inputValues[LeftStickUp] = 32767;
  EXPECT_EQ(read(STICK_Y), -32767); // up is negative
}

TEST_F(EvaluateTest, OppositeKeysCancelOut) {
  m_bindings[LEFT] = {key(Key::J)};
  m_bindings[RIGHT] = {key(Key::L)};

  m_state.pressedKeys = {Key::J};
  EXPECT_EQ(read(STICK_X), -32767);

  m_state.pressedKeys = {Key::J, Key::L};
  EXPECT_EQ(read(STICK_X), 0);
}

TEST_F(EvaluateTest, TheStrongestBindingOnATargetWins) {
  m_bindings[RIGHT] = {pad(LeftStickRight), pad(DpadRight)};

  m_state.inputValues[LeftStickRight] = 10000;
  EXPECT_EQ(read(STICK_X), 10000);

  m_state.inputValues[DpadRight] = 32767;
  EXPECT_EQ(read(STICK_X), 32767); // not added up past full
}

TEST_F(EvaluateTest, AnyBindingOnAButtonPressesIt) {
  m_bindings[A_TARGET] = {pad(SouthFace), key(Key::Z)};

  m_state.pressedKeys = {Key::Z};
  EXPECT_EQ(read(A), 1);
}

TEST_F(EvaluateTest, AToggleFlipsOnEachPress) {
  auto binding = pad(SouthFace);
  binding.toggle = true;
  m_bindings[A_TARGET] = {binding};

  const auto press = [this](const bool held) {
    m_state.inputValues[SouthFace] = held ? 32767 : 0;
    return readPolls(A, 1).front();
  };

  EXPECT_EQ(press(true), 1);
  EXPECT_EQ(press(true), 1);  // still held: no change
  EXPECT_EQ(press(false), 1); // released: stays on
  EXPECT_EQ(press(true), 0);  // pressed again: off
  EXPECT_EQ(press(false), 0);
}

TEST_F(EvaluateTest, TurboStartsOnAndAlternatesEveryFewPolls) {
  auto binding = pad(SouthFace);
  binding.turbo = {.enabled = true, .rateHz = 10.0f}; // 6 polls a cycle at 60 a second: 3 on, 3 off
  m_bindings[A_TARGET] = {binding};

  m_state.inputValues[SouthFace] = 32767;
  EXPECT_EQ(readPolls(A, 8), (std::vector<int16_t>{1, 1, 1, 0, 0, 0, 1, 1}));

  m_state.inputValues[SouthFace] = 0;
  EXPECT_EQ(readPolls(A, 2), (std::vector<int16_t>{0, 0}));
}

TEST_F(EvaluateTest, AToggleIsKeptPerDevice) {
  auto binding = pad(SouthFace);
  binding.toggle = true;
  m_bindings[A_TARGET] = {binding};

  m_state.inputValues[SouthFace] = 32767;
  EXPECT_EQ(read(A, 1), 1);
  m_state.inputValues[SouthFace] = 0;
  EXPECT_EQ(read(A, 1), 1);

  // Another device pressing the same binding turns on its own toggle, not device 1's off
  m_state.inputValues[SouthFace] = 32767;
  EXPECT_EQ(read(A, 2), 1);
  m_state.inputValues[SouthFace] = 0;
  EXPECT_EQ(read(A, 1), 1);
}

TEST_F(EvaluateTest, AnUnboundTargetIsNeutral) {
  m_state.inputValues[SouthFace] = 32767;
  EXPECT_EQ(read(A), 0);

  m_bindings[A_TARGET] = {};
  EXPECT_EQ(read(A), 0);
  EXPECT_EQ(read(STICK_X), 0);
}

TEST_F(EvaluateTest, PointerAndRelativePartsAreNeutral) {
  m_bindings[BindTarget{ControlId{"aim"}, Part::X}] = {pad(SouthFace)};
  m_state.inputValues[SouthFace] = 32767;

  EXPECT_EQ(read(ControlValue{ControlId{"aim"}, Part::X, ControlKind::Pointer}), 0);
  EXPECT_EQ(read(ControlValue{ControlId{"aim"}, Part::OnScreen, ControlKind::Pointer}), 0);
  EXPECT_EQ(read(ControlValue{ControlId{"motion"}, Part::X, ControlKind::Relative}), 0);
}

TEST_F(EvaluateTest, APointerFollowsTheMouse) {
  m_bindings[AIM] = {mouse(SourceType::Pointer)};
  m_state.mouse = MouseState{.position = std::pair<int16_t, int16_t>{1000, -2000}};

  EXPECT_EQ(read(AIM_X), 1000);
  EXPECT_EQ(read(AIM_Y), -2000);
  EXPECT_EQ(read(AIM_ON_SCREEN), 1);
}

TEST_F(EvaluateTest, AMouseOffTheImageIsOffScreen) {
  m_bindings[AIM] = {mouse(SourceType::Pointer)};
  m_state.mouse = MouseState{};

  EXPECT_EQ(read(AIM_X), 0);
  EXPECT_EQ(read(AIM_Y), 0);
  EXPECT_EQ(read(AIM_ON_SCREEN), 0);
}

TEST_F(EvaluateTest, AnUnboundPointerIsOffScreen) {
  m_state.mouse = MouseState{.position = std::pair<int16_t, int16_t>{1000, -2000}};

  EXPECT_EQ(read(AIM_X), 0);
  EXPECT_EQ(read(AIM_ON_SCREEN), 0);
}

TEST_F(EvaluateTest, RelativeControlsGetTheMouseMotion) {
  m_bindings[MOTION] = {mouse(SourceType::MouseMotion)};
  m_state.mouse = MouseState{.motionX = 12, .motionY = -5};

  EXPECT_EQ(read(MOTION_X), 12);
  EXPECT_EQ(read(MOTION_Y), -5);
}

TEST_F(EvaluateTest, AMouseButtonPressesAButton) {
  m_bindings[A_TARGET] = {mouse(SourceType::MouseButton, 1)};
  m_state.mouse = MouseState{};
  EXPECT_EQ(read(A), 0);

  m_state.mouse->buttons[1] = true;
  EXPECT_EQ(read(A), 1);
}

TEST_F(EvaluateTest, AMouseButtonCanToggle) {
  auto binding = mouse(SourceType::MouseButton, 0);
  binding.toggle = true;
  m_bindings[A_TARGET] = {binding};
  m_state.mouse = MouseState{};

  m_state.mouse->buttons[0] = true;
  ++m_poll;
  EXPECT_EQ(read(A), 1);
  m_state.mouse->buttons[0] = false;
  ++m_poll;
  EXPECT_EQ(read(A), 1);
}

TEST_F(EvaluateTest, MouseSourcesGiveNothingWithoutTheMouse) {
  m_bindings[AIM] = {mouse(SourceType::Pointer)};
  m_bindings[MOTION] = {mouse(SourceType::MouseMotion)};
  m_bindings[A_TARGET] = {mouse(SourceType::MouseButton, 0)};

  EXPECT_EQ(read(AIM_ON_SCREEN), 0);
  EXPECT_EQ(read(MOTION_X), 0);
  EXPECT_EQ(read(A), 0);
}

TEST_F(EvaluateTest, MouseSourcesKeepTheirTypeInJson) {
  for (const auto type : {SourceType::Pointer, SourceType::MouseMotion, SourceType::MouseButton}) {
    const InputSource source{.type = type, .code = 2};

    EXPECT_EQ(nlohmann::json(source).get<InputSource>(), source);
  }
}

} // namespace firelight::input
