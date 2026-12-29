#include "app/input/gui/gamepad_status_item.hpp"

#include "../../../libs/firelight/input/tests/test_gamepad.hpp"

#include <firelight/controls/layout.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <QCoreApplication>
#include <QSignalSpy>
#include <gtest/gtest.h>
#include <memory>

namespace firelight::input {

class GamepadStatusItemTest : public testing::Test {
protected:
  SqliteControllerRepository controllers{":memory:"};
  controls::LayoutRegistry layouts{platforms::controllerTypes()};
  controls::SessionPortSetupSource ports;
  InputServiceImpl inputService{layouts, ports, controllers};

  void SetUp() override { ServiceAccessor::setInputService(&inputService); }

  void TearDown() override { ServiceAccessor::setInputService(nullptr); }
};

TEST_F(GamepadStatusItemTest, FollowsItsGamepadDisconnectingAndReturning) {
  inputService.addGamepad(std::make_shared<TestGamepad>(7));
  GamepadStatusItem item;
  item.setPlayerNumber(0);
  ASSERT_TRUE(item.isConnected());
  const auto profileId = item.getProfileId();
  QSignalSpy spy(&item, &GamepadStatusItem::isConnectedChanged);

  inputService.removeGamepadByInstanceId(7);
  QCoreApplication::processEvents();
  EXPECT_FALSE(item.isConnected());
  EXPECT_EQ(spy.count(), 1);

  inputService.addGamepad(std::make_shared<TestGamepad>(8));
  QCoreApplication::processEvents();
  EXPECT_TRUE(item.isConnected());
  EXPECT_EQ(item.getProfileId(), profileId);
}

TEST_F(GamepadStatusItemTest, IgnoresAnotherPlayersGamepadDisconnecting) {
  inputService.addGamepad(std::make_shared<TestGamepad>(7));
  inputService.addGamepad(std::make_shared<TestGamepad>(8));
  GamepadStatusItem item;
  item.setPlayerNumber(0);

  inputService.removeGamepadByInstanceId(8);
  QCoreApplication::processEvents();

  EXPECT_TRUE(item.isConnected());
}

} // namespace firelight::input
