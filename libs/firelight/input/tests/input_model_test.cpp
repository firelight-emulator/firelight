#include <firelight/input/analog_settings.hpp>
#include <firelight/input/binding.hpp>
#include <firelight/input/input_source.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace firelight::input {

TEST(InputModelTest, InputSourceJsonRoundTrip) {
  InputSource source;
  source.type = SourceType::Button;
  source.code = GamepadInput::EastFace;
  source.modifiers = {GamepadInput::LeftTrigger, GamepadInput::RightTrigger};

  const nlohmann::json j = source;
  const auto restored = j.get<InputSource>();

  EXPECT_EQ(restored, source);
}

TEST(InputModelTest, InputSourceOmitsEmptyModifiers) {
  InputSource source;
  source.type = SourceType::Button;
  source.code = GamepadInput::LeftStickUp;

  const nlohmann::json j = source;
  EXPECT_FALSE(j.contains("modifiers"));
  EXPECT_EQ(j.get<InputSource>(), source);
}

TEST(InputModelTest, BindingDefaultsRoundTrip) {
  Binding binding;
  binding.source.type = SourceType::Button;
  binding.source.code = GamepadInput::SouthFace;

  const nlohmann::json j = binding;
  EXPECT_FALSE(j.contains("toggle"));
  EXPECT_FALSE(j.contains("turbo"));
  EXPECT_FALSE(j.contains("threshold"));

  EXPECT_EQ(j.get<Binding>(), binding);
}

TEST(InputModelTest, BindingWithOptionsRoundTrip) {
  Binding binding;
  binding.source.type = SourceType::Button;
  binding.source.code = GamepadInput::WestFace;
  binding.toggle = true;
  binding.turbo.enabled = true;
  binding.turbo.rateHz = 15.0f;
  binding.threshold = 0.8f;

  const nlohmann::json j = binding;
  EXPECT_TRUE(j.contains("toggle"));
  EXPECT_TRUE(j.contains("turbo"));

  EXPECT_EQ(j.get<Binding>(), binding);
}

TEST(InputModelTest, BindTargetIsSavedReadably) {
  const BindTarget target{platforms::ControlId{"stick"}, controls::Part::Y, Sign::Negative};

  const nlohmann::json j = target;
  EXPECT_EQ(j, nlohmann::json::parse(R"({"control": "stick", "part": "y", "sign": "neg"})"));
  EXPECT_EQ(j.get<BindTarget>(), target);
}

TEST(InputModelTest, BindingSetRoundTrip) {
  Binding key;
  key.source = {.type = SourceType::Key, .code = 0x41, .modifiers = {0x01000021}};
  key.turbo.enabled = true;

  BindingSet set;
  set[BindTarget{platforms::ControlId{"a"}}] = {key};
  set[BindTarget{platforms::ControlId{"stick"}, controls::Part::X, Sign::Positive}] = {key, key};

  EXPECT_EQ(bindingSetFromJson(bindingSetToJson(set)), set);
}

TEST(InputModelTest, UnboundTargetStaysDifferentFromAMissingOne) {
  BindingSet set;
  set[BindTarget{platforms::ControlId{"a"}}] = {};

  const auto restored = bindingSetFromJson(bindingSetToJson(set));
  ASSERT_TRUE(restored.contains(BindTarget{platforms::ControlId{"a"}}));
  EXPECT_TRUE(restored.at(BindTarget{platforms::ControlId{"a"}}).empty());
  EXPECT_FALSE(restored.contains(BindTarget{platforms::ControlId{"b"}}));
}

TEST(InputModelTest, BindingSetSkipsEntriesItCannotRead) {
  const auto j = nlohmann::json::parse(R"([{"bindings": []}, 5, {"target": {"control": "a"}}])");

  const auto set = bindingSetFromJson(j);
  ASSERT_EQ(set.size(), 1u);
  EXPECT_TRUE(set.contains(BindTarget{platforms::ControlId{"a"}}));
}

TEST(InputModelTest, AnalogSettingsRoundTrip) {
  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.1f;
  settings.leftStick.curve = ResponseCurve::Exponential;
  settings.leftStick.curveExponent = 1.5f;
  settings.rightStick.sensitivity = 1.3f;
  settings.leftTrigger.threshold = 0.3f;

  const nlohmann::json j = settings;
  EXPECT_EQ(j.get<AnalogSettings>(), settings);
}

TEST(InputModelTest, ApplyAxisSettingsZerosInsideDeadzone) {
  AxisSettings settings;
  EXPECT_EQ(settings.apply(8000), 0);
  EXPECT_EQ(settings.apply(-8000), 0);
}

TEST(InputModelTest, ApplyAxisSettingsPassesFullDeflection) {
  AxisSettings settings;
  EXPECT_EQ(settings.apply(32767), 32767);
  EXPECT_LT(settings.apply(-32767), -32000);
}

TEST(InputModelTest, ApplyAxisSettingsRescalesAfterDeadzone) {
  AxisSettings settings;
  settings.innerDeadzone = 0.5f;
  const auto justPast = settings.apply(static_cast<int>(0.51f * 32767));
  EXPECT_GT(justPast, 0);
  EXPECT_LT(justPast, 2000);
}

TEST(InputModelTest, ApplyAxisSettingsNoDeadzoneIsLinear) {
  AxisSettings settings;
  settings.innerDeadzone = 0.0f;
  const auto half = settings.apply(16383);
  EXPECT_NEAR(half, 16383, 2);
}

TEST(InputModelTest, ApplyAxisSettingsSensitivityClampsToFull) {
  AxisSettings settings;
  settings.innerDeadzone = 0.0f;
  settings.sensitivity = 2.0f;
  EXPECT_EQ(settings.apply(20000), 32767);
}

TEST(InputModelTest, ApplyAxisSettingsOuterDeadzoneReachesFullEarly) {
  AxisSettings settings;
  settings.innerDeadzone = 0.0f;
  settings.outerDeadzone = 0.2f;
  EXPECT_EQ(settings.apply(static_cast<int>(0.85f * 32767)), 32767);
}

TEST(InputModelTest, ApplyAxisSettingsExponentialLowersMidRange) {
  AxisSettings linear;
  linear.innerDeadzone = 0.0f;
  AxisSettings expo;
  expo.innerDeadzone = 0.0f;
  expo.curve = ResponseCurve::Exponential;
  expo.curveExponent = 2.0f;

  const auto half = static_cast<int>(0.5f * 32767);
  EXPECT_LT(expo.apply(half), linear.apply(half));
}

TEST(InputModelTest, ApplyAxisSettingsAntiDeadzoneLiftsSmallInputs) {
  AxisSettings settings;
  settings.innerDeadzone = 0.0f;
  settings.antiDeadzone = 0.5f;
  const auto out = settings.apply(static_cast<int>(0.01f * 32767));
  EXPECT_GT(out, static_cast<int>(0.45f * 32767));
}

TEST(InputModelTest, ApplyAxisSettingsPreservesNegativeSign) {
  AxisSettings settings;
  EXPECT_LT(settings.apply(-20000), 0);
}

}
