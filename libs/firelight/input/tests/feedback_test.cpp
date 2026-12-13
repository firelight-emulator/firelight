#include "test_gamepad.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>

namespace firelight::input {
namespace {

using controls::Motor;
using Sent = std::vector<std::pair<uint16_t, uint16_t>>;

class FeedbackTest : public testing::Test {
protected:
  std::shared_ptr<TestGamepad> addPad(const int instanceId) {
    auto pad = std::make_shared<TestGamepad>(instanceId);
    m_service.addGamepad(pad);
    return pad;
  }

  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::FixedPortSetupSource m_portSetup{controls::PortSetup{}};
  InputServiceImpl m_service{m_layouts, m_portSetup, m_repo};
};

TEST_F(FeedbackTest, RumbleReachesThePadPlayingThatPort) {
  const auto first = addPad(1);
  const auto second = addPad(2);

  m_service.setRumble(1, Motor::Strong, 40000);

  EXPECT_TRUE(first->rumbleSent().empty());
  EXPECT_EQ(second->rumbleSent(), (Sent{{40000, 0}}));
}

TEST_F(FeedbackTest, SettingOneMotorKeepsTheOther) {
  const auto pad = addPad(1);

  m_service.setRumble(0, Motor::Strong, 40000);
  m_service.setRumble(0, Motor::Weak, 1000);

  EXPECT_EQ(pad->rumbleSent(), (Sent{{40000, 0}, {40000, 1000}}));
}

TEST_F(FeedbackTest, TheSameLevelAgainDoesNothing) {
  const auto pad = addPad(1);
  m_service.setRumble(0, Motor::Strong, 40000);

  m_service.setRumble(0, Motor::Strong, 40000);

  EXPECT_EQ(pad->rumbleSent().size(), 1u);
}

TEST_F(FeedbackTest, StopAllFeedbackStopsEveryPad) {
  const auto first = addPad(1);
  const auto second = addPad(2);
  m_service.setRumble(0, Motor::Strong, 40000);
  m_service.setRumble(1, Motor::Weak, 2000);

  m_service.stopAllFeedback();

  EXPECT_EQ(first->rumbleSent(), (Sent{{40000, 0}, {0, 0}}));
  EXPECT_EQ(second->rumbleSent(), (Sent{{0, 2000}, {0, 0}}));
}

TEST_F(FeedbackTest, WhenAnotherPadTakesThePortTheRumbleMovesWithIt) {
  const auto first = addPad(1);
  const auto second = addPad(2);
  m_service.setRumble(0, Motor::Strong, 40000);

  m_service.swapGamepads(0, 1);

  EXPECT_EQ(first->rumbleSent(), (Sent{{40000, 0}, {0, 0}}));
  EXPECT_EQ(second->rumbleSent(), (Sent{{40000, 0}}));
}

TEST_F(FeedbackTest, AnUnpluggedPadIsSentNothing) {
  const auto pad = addPad(1);
  m_service.setRumble(0, Motor::Strong, 40000);

  m_service.removeGamepadByInstanceId(1);

  EXPECT_EQ(pad->rumbleSent(), (Sent{{40000, 0}}));
}

TEST_F(FeedbackTest, APadPluggedIntoARumblingPortStartsRumbling) {
  m_service.setRumble(0, Motor::Weak, 3000);

  const auto pad = addPad(1);

  EXPECT_EQ(pad->rumbleSent(), (Sent{{0, 3000}}));
}

TEST_F(FeedbackTest, APadPluggedBackInRumblesAgain) {
  const auto pad = addPad(1);
  m_service.setRumble(0, Motor::Strong, 40000);
  m_service.removeGamepadByInstanceId(1);

  const auto again = addPad(1);

  EXPECT_EQ(again->rumbleSent(), (Sent{{40000, 0}}));
}

TEST_F(FeedbackTest, ResendingSendsEachRumblingPadItsLevelAgain) {
  const auto pad = addPad(1);
  m_service.setRumble(0, Motor::Strong, 40000);

  m_service.resendRumble();

  EXPECT_EQ(pad->rumbleSent(), (Sent{{40000, 0}, {40000, 0}}));
}

TEST_F(FeedbackTest, ResendingLeavesStillPadsAlone) {
  const auto rumbling = addPad(1);
  const auto still = addPad(2);
  m_service.setRumble(0, Motor::Strong, 40000);
  m_service.setRumble(0, Motor::Strong, 0);

  m_service.resendRumble();

  EXPECT_EQ(rumbling->rumbleSent(), (Sent{{40000, 0}, {0, 0}}));
  EXPECT_TRUE(still->rumbleSent().empty());
}

} // namespace
} // namespace firelight::input
