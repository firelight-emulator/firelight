#include <firelight/input/sdl_controller.hpp>
#include <firelight/input/sdl_devices.hpp>

#include <SDL_gamecontroller.h>
#include <gtest/gtest.h>

namespace firelight {

TEST(SdlDevicesTest, AxisSplitsIntoBothStickDirections) {
  using input::SdlDevices;
  using Inputs = std::vector<std::pair<input::GamepadInput, int16_t>>;

  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_LEFTX, 0),
            (Inputs{{input::LeftStickLeft, 0}, {input::LeftStickRight, 0}}));
  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_LEFTX, 20000),
            (Inputs{{input::LeftStickLeft, 0}, {input::LeftStickRight, 20000}}));
  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_LEFTY, -20000),
            (Inputs{{input::LeftStickUp, 20000}, {input::LeftStickDown, 0}}));
  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_RIGHTX, 300),
            (Inputs{{input::RightStickLeft, 0}, {input::RightStickRight, 300}}));
  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_RIGHTY, 300),
            (Inputs{{input::RightStickUp, 0}, {input::RightStickDown, 300}}));
}

TEST(SdlDevicesTest, AxisClampsTheFullNegativeValue) {
  using Inputs = std::vector<std::pair<input::GamepadInput, int16_t>>;

  EXPECT_EQ(input::SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_LEFTX, -32768),
            (Inputs{{input::LeftStickLeft, 32767}, {input::LeftStickRight, 0}}));
}

TEST(SdlDevicesTest, TriggersAreOneDirection) {
  using input::SdlDevices;
  using Inputs = std::vector<std::pair<input::GamepadInput, int16_t>>;

  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 0), (Inputs{{input::LeftTrigger, 0}}));
  EXPECT_EQ(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 20000),
            (Inputs{{input::RightTrigger, 20000}}));
  EXPECT_TRUE(SdlDevices::sdlAxisToInputs(SDL_CONTROLLER_AXIS_MAX, 20000).empty());
}

TEST(SdlControllerTest, ScaleRumbleScalesByAClampedPercent) {
  using input::SdlController;

  EXPECT_EQ(SdlController::scaleRumble(65535, 100), 65535);
  EXPECT_EQ(SdlController::scaleRumble(65535, 50), 32767);
  EXPECT_EQ(SdlController::scaleRumble(40000, 25), 10000);
  EXPECT_EQ(SdlController::scaleRumble(40000, 0), 0);
  EXPECT_EQ(SdlController::scaleRumble(0, 100), 0);
  EXPECT_EQ(SdlController::scaleRumble(40000, 150), 40000);
  EXPECT_EQ(SdlController::scaleRumble(40000, -20), 0);
}

TEST(SdlControllerTest, PlayerLightColorFollowsSdlsPlayerTable) {
  using input::SdlController;

  EXPECT_EQ(SdlController::playerLightColor(0), 0x000040u);
  EXPECT_EQ(SdlController::playerLightColor(1), 0x400000u);
  EXPECT_EQ(SdlController::playerLightColor(2), 0x004000u);
  EXPECT_EQ(SdlController::playerLightColor(3), 0x200020u);
  EXPECT_EQ(SdlController::playerLightColor(4), 0x201000u);
  EXPECT_EQ(SdlController::playerLightColor(5), 0x001010u);
  EXPECT_EQ(SdlController::playerLightColor(6), 0x101010u);
  EXPECT_EQ(SdlController::playerLightColor(7), 0x000040u);
  EXPECT_EQ(SdlController::playerLightColor(8), 0x400000u);
  EXPECT_EQ(SdlController::playerLightColor(-1), 0x000040u);
}

} // namespace firelight
