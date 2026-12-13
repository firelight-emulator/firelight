#include <firelight/input/shaping.hpp>

#include <cmath>
#include <gtest/gtest.h>

namespace firelight::input {
namespace {

DeviceState leftStick(const int x, const int y) {
  DeviceState state;
  state.inputValues[LeftStickRight] = static_cast<int16_t>(std::max(x, 0));
  state.inputValues[LeftStickLeft] = static_cast<int16_t>(std::max(-x, 0));
  state.inputValues[LeftStickDown] = static_cast<int16_t>(std::max(y, 0));
  state.inputValues[LeftStickUp] = static_cast<int16_t>(std::max(-y, 0));
  return state;
}

int x(const DeviceState &state) { return state.inputValues.at(LeftStickRight) - state.inputValues.at(LeftStickLeft); }
int y(const DeviceState &state) { return state.inputValues.at(LeftStickDown) - state.inputValues.at(LeftStickUp); }

AnalogSettings withLeftStick(const AxisSettings &stick) {
  AnalogSettings settings;
  settings.leftStick = stick;
  return settings;
}

TEST(ShapingTest, DriftInsideTheDeadzoneIsZero) {
  auto state = leftStick(5000, -3000);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.25f}));

  EXPECT_EQ(x(state), 0);
  EXPECT_EQ(y(state), 0);
}

TEST(ShapingTest, TheDeadzoneIsRound) {
  // Each axis is under 25% on its own, but the stick is 28% from the centre
  auto state = leftStick(6500, 6500);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.25f}));

  EXPECT_GT(x(state), 0);
  EXPECT_GT(y(state), 0);
}

TEST(ShapingTest, FullyPushedStaysFull) {
  auto state = leftStick(32767, 0);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.25f}));

  EXPECT_EQ(x(state), 32767);
  EXPECT_EQ(y(state), 0);
}

TEST(ShapingTest, MovementStartsFromZeroAtTheDeadzoneEdge) {
  auto state = leftStick(static_cast<int>(0.26f * 32767), 0);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.25f}));

  EXPECT_GT(x(state), 0);
  EXPECT_LT(x(state), 1000);
}

TEST(ShapingTest, TheDirectionIsKept) {
  auto state = leftStick(20000, -10000);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.1f}));

  EXPECT_NEAR(static_cast<double>(y(state)) / x(state), -0.5, 0.001);
}

TEST(ShapingTest, TheOuterDeadzoneReachesFullEarly) {
  auto state = leftStick(0, static_cast<int>(0.9f * 32767));

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.0f, .outerDeadzone = 0.1f}));

  EXPECT_EQ(y(state), 32767);
}

TEST(ShapingTest, ADiagonalPastTheOuterDeadzoneStaysOnTheCircle) {
  auto state = leftStick(32767, 32767);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.0f}));

  EXPECT_NEAR(std::hypot(x(state), y(state)), 32767, 2);
  EXPECT_EQ(x(state), y(state));
}

TEST(ShapingTest, TheCurveBendsTheMiddle) {
  auto state = leftStick(16384, 0);

  shapeSticks(state, withLeftStick({.innerDeadzone = 0.0f, .curve = ResponseCurve::Exponential, .curveExponent = 2.0f}));

  EXPECT_NEAR(x(state), 32767 / 4, 2);
}

TEST(ShapingTest, EachStickUsesItsOwnSettings) {
  DeviceState state;
  state.inputValues[RightStickRight] = 5000;
  state.inputValues[LeftStickRight] = 5000;
  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.25f;
  settings.rightStick.innerDeadzone = 0.0f;

  shapeSticks(state, settings);

  EXPECT_EQ(state.inputValues[LeftStickRight], 0);
  EXPECT_GT(state.inputValues[RightStickRight], 0);
}

TEST(ShapingTest, TriggersHaveADeadzone) {
  DeviceState state;
  state.inputValues[LeftTrigger] = 3000;
  state.inputValues[RightTrigger] = 32767;
  AnalogSettings settings;
  settings.leftTrigger.deadzone = 0.1f;
  settings.rightTrigger.deadzone = 0.1f;

  shapeSticks(state, settings);

  EXPECT_EQ(state.inputValues[LeftTrigger], 0);
  EXPECT_EQ(state.inputValues[RightTrigger], 32767);
}

TEST(ShapingTest, ButtonsAreLeftAlone) {
  DeviceState state;
  state.inputValues[SouthFace] = 32767;

  shapeSticks(state, AnalogSettings{});

  EXPECT_EQ(state.inputValues[SouthFace], 32767);
}

TEST(ShapingTest, AnUntouchedStickAddsNothing) {
  DeviceState state;

  shapeSticks(state, AnalogSettings{});

  EXPECT_TRUE(state.inputValues.empty());
}

TEST(ShapingTest, TheOldPathStillShapesOneAxisAtATime) {
  const AxisSettings settings{.innerDeadzone = 0.25f};

  EXPECT_EQ(settings.apply(5000), 0);
  EXPECT_EQ(settings.apply(16384), 10923);
  EXPECT_EQ(settings.apply(-32767), -32767);
}

} // namespace
} // namespace firelight::input
