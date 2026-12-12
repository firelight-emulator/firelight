#include <firelight/input/gamepad_input.hpp>

#include <gtest/gtest.h>
#include <string_view>

namespace firelight::input {

TEST(GamepadInputDisplayNameTest, JoypadLabels) {
  EXPECT_EQ(std::string_view(displayName(SouthFace)), "South Face");
  EXPECT_EQ(std::string_view(displayName(EastFace)), "East Face");
  EXPECT_EQ(std::string_view(displayName(WestFace)), "West Face");
  EXPECT_EQ(std::string_view(displayName(NorthFace)), "North Face");
  EXPECT_EQ(std::string_view(displayName(LeftBumper)), "Left Bumper");
  EXPECT_EQ(std::string_view(displayName(RightBumper)), "Right Bumper");
  EXPECT_EQ(std::string_view(displayName(Start)), "Start");
  EXPECT_EQ(std::string_view(displayName(Select)), "Select");
  EXPECT_EQ(std::string_view(displayName(DpadUp)), "D-Pad Up");
  EXPECT_EQ(std::string_view(displayName(DpadRight)), "D-Pad Right");
  EXPECT_EQ(std::string_view(displayName(LeftStickUp)), "Left Stick Up");
  EXPECT_EQ(std::string_view(displayName(RightStickRight)), "Right Stick Right");
}

TEST(GamepadInputDisplayNameTest, UnknownValueFallsBack) {
  EXPECT_EQ(std::string_view(displayName(static_cast<GamepadInput>(99999))), "Unknown");
}

}
