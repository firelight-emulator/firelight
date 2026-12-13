#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/input/cursor_glide.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>

namespace firelight::input {

TEST(AnalogCursorTest, GlideDeltaIsZeroWhenStickCentered) { EXPECT_EQ(cursorGlideDelta(0, 0.025), 0); }

TEST(AnalogCursorTest, GlideDeltaScalesWithDeflection) {
  const int full = cursorGlideDelta(32767, 0.025);
  const int half = cursorGlideDelta(16384, 0.025);
  EXPECT_GT(full, 0);
  EXPECT_NEAR(half, full / 2, 2);
}

TEST(AnalogCursorTest, GlideDeltaSignFollowsStick) {
  EXPECT_LT(cursorGlideDelta(-32767, 0.025), 0);
  EXPECT_GT(cursorGlideDelta(32767, 0.025), 0);
}

TEST(AnalogCursorTest, GlideDeltaFasterSpeedMovesFarther) {
  EXPECT_GT(cursorGlideDelta(32767, 0.040), cursorGlideDelta(32767, 0.015));
}

class NudgeCursorTest : public testing::Test {
protected:
  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::FixedPortSetupSource m_portSetup{controls::PortSetup{}};
  InputServiceImpl m_service{m_layouts, m_portSetup, m_repo};
};

TEST_F(NudgeCursorTest, MovesCursorAndClearsOffscreen) {
  m_service.updateMouseOffscreen(true);
  m_service.nudgeCursor(100, -50);
  const auto [x, y] = m_service.getPointerPosition();
  EXPECT_EQ(x, 100);
  EXPECT_EQ(y, -50);
  EXPECT_FALSE(m_service.isPointerOffscreen());
}

TEST_F(NudgeCursorTest, AccumulatesAcrossFrames) {
  m_service.nudgeCursor(100, 100);
  m_service.nudgeCursor(100, 100);
  const auto [x, y] = m_service.getPointerPosition();
  EXPECT_EQ(x, 200);
  EXPECT_EQ(y, 200);
}

TEST_F(NudgeCursorTest, ClampsToPointerRange) {
  m_service.nudgeCursor(40000, -40000);
  const auto [x, y] = m_service.getPointerPosition();
  EXPECT_EQ(x, 32767);
  EXPECT_EQ(y, -32767);
}

TEST_F(NudgeCursorTest, FeedsRelativeMotionForMouseDevices) {
  m_service.nudgeCursor(30, -20);
  const auto [dx, dy] = m_service.getRelativeMotion();
  EXPECT_EQ(dx, 30);
  EXPECT_EQ(dy, -20);
}

TEST_F(NudgeCursorTest, ZeroNudgeLeavesTheCursorAlone) {
  m_service.updateMouseState(0.5, 0.5, false);
  m_service.nudgeCursor(0, 0);
  const auto [x, y] = m_service.getPointerPosition();
  EXPECT_EQ(x, static_cast<int16_t>(0.5 * 32767));
  EXPECT_EQ(y, static_cast<int16_t>(0.5 * 32767));
}

}
