#include "../../../libs/firelight/input/tests/test_gamepad.hpp"

#include <emulation/emulation_service.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>
#include <input/session_input.hpp>

#include <gtest/gtest.h>

namespace firelight::input {
namespace {

using emulation::EmulationStartedEvent;
using emulation::EmulationStoppedEvent;
using platforms::ControllerTypeId;

const ControllerTypeId NES_PAD{"nes.pad"};

class SessionInputTest : public testing::Test {
protected:
  void start(const std::string &hash, const int platformId) {
    EventDispatcher::instance().publish(
        EmulationStartedEvent{.contentHash = hash, .saveSlotNumber = 0, .platformId = platformId});
  }

  [[nodiscard]] std::vector<controls::PortAssignment> ports() const { return m_ports.getCurrent()->ports; }

  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::SessionPortSetupSource m_ports;
  InputServiceImpl m_service{m_layouts, m_ports, m_repo};
  SessionInput m_session{m_ports, m_service, m_service};
};

TEST_F(SessionInputTest, AGameStartingPlugsInEachPlayersPort) {
  m_service.addGamepad(std::make_shared<TestGamepad>(1));
  m_service.addGamepad(std::make_shared<TestGamepad>(2));

  start("mario", platforms::PLATFORM_ID_NES);

  ASSERT_EQ(ports().size(), 2u);
  EXPECT_EQ(ports()[0].type, NES_PAD);
  EXPECT_EQ(ports()[1].type, NES_PAD);
}

TEST_F(SessionInputTest, APadConnectingMidGameIsPluggedIn) {
  start("mario", platforms::PLATFORM_ID_NES);

  m_service.addGamepad(std::make_shared<TestGamepad>(1));

  ASSERT_EQ(ports().size(), 1u);
  EXPECT_EQ(ports()[0].type, NES_PAD);
}

TEST_F(SessionInputTest, AGameStoppingUnplugsEverything) {
  m_service.addGamepad(std::make_shared<TestGamepad>(1));
  start("mario", platforms::PLATFORM_ID_NES);

  EventDispatcher::instance().publish(EmulationStoppedEvent{});

  EXPECT_TRUE(ports().empty());
}

TEST_F(SessionInputTest, APlatformWithNoControllerTypesPlugsInNothing) {
  m_service.addGamepad(std::make_shared<TestGamepad>(1));
  start("mario", platforms::PLATFORM_ID_NES);

  start("zelda", platforms::PLATFORM_ID_GAMECUBE);

  EXPECT_TRUE(ports().empty());
}

TEST_F(SessionInputTest, AGameStartingAppliesItsBindings) {
  const auto pad = std::make_shared<TestGamepad>(1);
  m_service.addGamepad(pad);
  m_service.setGameBinding(pad->getProfile()->getId(), "mario", NES_PAD, BindTarget{platforms::ControlId{"a"}},
                           {Binding{.source = {.type = SourceType::Button, .code = NorthFace}}});

  start("mario", platforms::PLATFORM_ID_NES);
  m_service.setInput(1, NorthFace, 32767);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_EQ(frame.values[*frame.layout->indexOf(platforms::ControlId{"a"})], 1);
}

TEST_F(SessionInputTest, TheNextGameDoesNotUseTheLastGamesBindings) {
  const auto pad = std::make_shared<TestGamepad>(1);
  m_service.addGamepad(pad);
  m_service.setGameBinding(pad->getProfile()->getId(), "mario", NES_PAD, BindTarget{platforms::ControlId{"a"}},
                           {Binding{.source = {.type = SourceType::Button, .code = NorthFace}}});
  start("mario", platforms::PLATFORM_ID_NES);

  EventDispatcher::instance().publish(EmulationStoppedEvent{});
  start("tetris", platforms::PLATFORM_ID_NES);
  m_service.setInput(1, NorthFace, 32767);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_EQ(frame.values[*frame.layout->indexOf(platforms::ControlId{"a"})], 0);
}

TEST_F(SessionInputTest, AGameStoppingStopsRumble) {
  const auto pad = std::make_shared<TestGamepad>(1);
  m_service.addGamepad(pad);
  start("mario", platforms::PLATFORM_ID_NES);
  m_service.setRumble(0, controls::Motor::Strong, 40000);

  EventDispatcher::instance().publish(EmulationStoppedEvent{});

  ASSERT_FALSE(pad->rumbleSent().empty());
  EXPECT_EQ(pad->rumbleSent().back(), (std::pair<uint16_t, uint16_t>{0, 0}));
}

TEST_F(SessionInputTest, PausingStopsRumble) {
  const auto pad = std::make_shared<TestGamepad>(1);
  m_service.addGamepad(pad);
  start("mario", platforms::PLATFORM_ID_NES);
  m_service.setRumble(0, controls::Motor::Strong, 40000);

  EventDispatcher::instance().publish(emulation::GamePausedChangedEvent{.paused = true});

  ASSERT_FALSE(pad->rumbleSent().empty());
  EXPECT_EQ(pad->rumbleSent().back(), (std::pair<uint16_t, uint16_t>{0, 0}));
}

} // namespace
} // namespace firelight::input
