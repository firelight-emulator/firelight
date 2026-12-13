#include "test_gamepad.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <algorithm>
#include <gtest/gtest.h>

namespace firelight::input {
namespace {

using controls::PortAssignment;
using controls::PortSetup;
using platforms::ControllerTypeId;

const ControllerTypeId N64_PAD{"n64.pad"};
const ControllerTypeId GBA_PAD{"gba.pad"};

PortSetup portsOf(std::initializer_list<std::optional<ControllerTypeId>> types) {
  PortSetup setup;
  for (const auto &type : types) {
    setup.ports.push_back(PortAssignment{type});
  }
  return setup;
}

int16_t valueOf(const controls::ControllerFrame &frame, const std::string &control,
                const controls::Part part = controls::Part::Value) {
  const auto index = frame.layout->indexOf(platforms::ControlId{control}, part);
  return index ? frame.values[*index] : int16_t{-1};
}

bool allNeutral(const controls::ControllerFrame &frame) {
  return std::ranges::all_of(frame.values, [](const int16_t v) { return v == 0; });
}

class ControllerInputTest : public testing::Test {
protected:
  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::FixedPortSetupSource m_portSetup{PortSetup{}};
  InputServiceImpl m_service{m_layouts, m_portSetup, m_repo};
};

TEST_F(ControllerInputTest, NoFrameBeforeTheFirstPoll) {
  m_portSetup.set(portsOf({N64_PAD}));

  const auto frame = m_service.getFrame(0);

  EXPECT_EQ(frame.layout, nullptr);
  EXPECT_TRUE(frame.values.empty());
}

TEST_F(ControllerInputTest, NoPortsGiveNoFrames) {
  m_service.poll();

  EXPECT_EQ(m_service.getFrame(0).layout, nullptr);
}

TEST_F(ControllerInputTest, EachPortGetsTheLayoutOfItsControllerType) {
  m_portSetup.set(portsOf({N64_PAD, GBA_PAD}));

  m_service.poll();

  const auto n64 = m_service.getFrame(0);
  ASSERT_NE(n64.layout, nullptr);
  EXPECT_EQ(n64.layout->type(), N64_PAD);
  EXPECT_EQ(n64.values.size(), n64.layout->size());

  const auto gba = m_service.getFrame(1);
  ASSERT_NE(gba.layout, nullptr);
  EXPECT_EQ(gba.layout->type(), GBA_PAD);
  EXPECT_EQ(gba.values.size(), gba.layout->size());
}

TEST_F(ControllerInputTest, AnEmptyPortHasNoLayoutOrValues) {
  m_portSetup.set(portsOf({N64_PAD, std::nullopt, N64_PAD}));

  m_service.poll();

  const auto empty = m_service.getFrame(1);
  EXPECT_EQ(empty.layout, nullptr);
  EXPECT_TRUE(empty.values.empty());
  EXPECT_NE(m_service.getFrame(2).layout, nullptr);
}

TEST_F(ControllerInputTest, AnUnknownControllerTypeHasNoLayoutOrValues) {
  m_portSetup.set(portsOf({ControllerTypeId{"n64.nothing"}}));

  m_service.poll();

  const auto frame = m_service.getFrame(0);
  EXPECT_EQ(frame.layout, nullptr);
  EXPECT_TRUE(frame.values.empty());
}

TEST_F(ControllerInputTest, PortsOutsideTheSetupHaveNoFrame) {
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  EXPECT_EQ(m_service.getFrame(-1).layout, nullptr);
  EXPECT_EQ(m_service.getFrame(1).layout, nullptr);
  EXPECT_TRUE(m_service.getFrame(1).values.empty());
}

TEST_F(ControllerInputTest, APortWithNoDeviceIsNeutral) {
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.poll();

  EXPECT_TRUE(allNeutral(m_service.getFrame(0)));
}

TEST_F(ControllerInputTest, AConnectedPadWithNothingHeldIsNeutral) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_TRUE(allNeutral(frame));
}

TEST_F(ControllerInputTest, AHeldButtonReachesTheFrameThroughTheDefaults) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_EQ(valueOf(frame, "a"), 1);
  EXPECT_EQ(valueOf(frame, "b"), 0);
}

TEST_F(ControllerInputTest, AHeldStickReachesTheFrame) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.setInput(7, LeftStickLeft, 32767);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "stick", controls::Part::X), -32767);
}

TEST_F(ControllerInputTest, StickDriftDoesNotReachTheFrame) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.setInput(7, LeftStickLeft, 3000);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "stick", controls::Part::X), 0);
}

TEST_F(ControllerInputTest, ChangingTheProfilesDeadzoneAppliesOnTheNextPoll) {
  const auto pad = std::make_shared<TestGamepad>(7);
  m_service.addGamepad(pad);
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.setInput(7, LeftStickLeft, 3000);
  m_service.poll();
  ASSERT_EQ(valueOf(m_service.getFrame(0), "stick", controls::Part::X), 0);

  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.0f;
  pad->getProfile()->setDefaultAnalogSettings(settings);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "stick", controls::Part::X), -3000);
}

TEST_F(ControllerInputTest, TheProfilesBindingsAreUsed) {
  const auto pad = std::make_shared<TestGamepad>(7);
  m_service.addGamepad(pad);
  m_portSetup.set(portsOf({N64_PAD}));
  ASSERT_TRUE(pad->getProfile());
  pad->getProfile()->setBindings(N64_PAD, BindTarget{platforms::ControlId{"a"}},
                                 {Binding{.source = {.type = SourceType::Button, .code = EastFace}}});

  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);

  m_service.setInput(7, EastFace, 32767);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 1);
}

TEST_F(ControllerInputTest, AGamesChangesGoOnTopOfTheProfile) {
  const auto pad = std::make_shared<TestGamepad>(7);
  m_service.addGamepad(pad);
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.setGameBinding(pad->getProfile()->getId(), "zelda", N64_PAD, BindTarget{platforms::ControlId{"a"}},
                           {Binding{.source = {.type = SourceType::Button, .code = EastFace}}});
  m_service.applyGameContext("zelda", -1);

  m_service.setInput(7, SouthFace, 32767);
  m_service.setInput(7, WestFace, 32767);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0); // the game moved A
  EXPECT_EQ(valueOf(m_service.getFrame(0), "b"), 1); // B is still the profile's

  m_service.setInput(7, EastFace, 32767);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 1);

  m_service.clearGameContext();
  m_service.setInput(7, EastFace, 0);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 1); // back to south
}

TEST_F(ControllerInputTest, ChangingTheRunningGamesBindingsAppliesOnTheNextPoll) {
  const auto pad = std::make_shared<TestGamepad>(7);
  m_service.addGamepad(pad);
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.applyGameContext("zelda", -1);
  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();
  ASSERT_EQ(valueOf(m_service.getFrame(0), "a"), 1);

  m_service.setGameBinding(pad->getProfile()->getId(), "zelda", N64_PAD, BindTarget{platforms::ControlId{"a"}}, {});
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);
}

TEST_F(ControllerInputTest, AGamesChangesOnlyReachPadsUsingThatProfile) {
  const auto first = std::make_shared<TestGamepad>(7, 1);
  const auto second = std::make_shared<TestGamepad>(8, 2);
  m_service.addGamepad(first);
  m_service.addGamepad(second);
  ASSERT_NE(first->getProfile()->getId(), second->getProfile()->getId());
  m_portSetup.set(portsOf({N64_PAD, N64_PAD}));
  const BindTarget a{platforms::ControlId{"a"}};
  m_service.setGameBinding(first->getProfile()->getId(), "zelda", N64_PAD, a, {});
  m_service.setGameBinding(second->getProfile()->getId(), "mario", N64_PAD, a, {});
  m_service.applyGameContext("zelda", -1);

  m_service.setInput(7, SouthFace, 32767);
  m_service.setInput(8, SouthFace, 32767);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);
  EXPECT_EQ(valueOf(m_service.getFrame(1), "a"), 1);
}

TEST_F(ControllerInputTest, AHeldKeyReachesTheFrame) {
  const auto keyboard = std::make_shared<TestGamepad>(-2);
  keyboard->setDeviceType(DeviceType::Keyboard);
  m_service.setKeyboard(keyboard);
  m_portSetup.set(portsOf({N64_PAD}));

  EventDispatcher::instance().publish(KeyboardKeyEvent{.playerIndex = 0, .key = Key::Z, .pressed = true});
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 1);

  EventDispatcher::instance().publish(KeyboardKeyEvent{.playerIndex = 0, .key = Key::Z, .pressed = false});
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);
}

TEST_F(ControllerInputTest, HeldKeysDriveTheStick) {
  const auto keyboard = std::make_shared<TestGamepad>(-2);
  keyboard->setDeviceType(DeviceType::Keyboard);
  m_service.setKeyboard(keyboard);
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.setKey(-2, Key::J, true);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "stick", controls::Part::X), -32767);
}

TEST_F(ControllerInputTest, EachPadDrivesItsOwnPort) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_service.addGamepad(std::make_shared<TestGamepad>(8));
  m_portSetup.set(portsOf({N64_PAD, N64_PAD}));

  m_service.setInput(8, SouthFace, 32767);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);
  EXPECT_EQ(valueOf(m_service.getFrame(1), "a"), 1);
}

TEST_F(ControllerInputTest, ADeviceThatComesBackHasNothingLatched) {
  const auto pad = std::make_shared<TestGamepad>(7);
  m_service.addGamepad(pad);
  m_portSetup.set(portsOf({N64_PAD}));
  ASSERT_TRUE(pad->getProfile());
  pad->getProfile()->setBindings(
      N64_PAD, BindTarget{platforms::ControlId{"a"}},
      {Binding{.source = {.type = SourceType::Button, .code = SouthFace}, .toggle = true}});

  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();
  m_service.setInput(7, SouthFace, 0);
  m_service.poll();
  ASSERT_EQ(valueOf(m_service.getFrame(0), "a"), 1); // latched on

  m_service.removeGamepadByInstanceId(7);
  m_service.poll();
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "a"), 0);
}

TEST_F(ControllerInputTest, APortSetupChangeAppliesOnTheNextPoll) {
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  m_portSetup.set(portsOf({GBA_PAD}));
  EXPECT_EQ(m_service.getFrame(0).layout->type(), N64_PAD);

  m_service.poll();
  EXPECT_EQ(m_service.getFrame(0).layout->type(), GBA_PAD);
}

TEST_F(ControllerInputTest, RemovingPortsDropsTheirFrames) {
  m_portSetup.set(portsOf({N64_PAD, N64_PAD}));
  m_service.poll();

  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  EXPECT_NE(m_service.getFrame(0).layout, nullptr);
  EXPECT_EQ(m_service.getFrame(1).layout, nullptr);
}

} // namespace
namespace {
const ControllerTypeId NES_PAD{"nes.pad"};
const ControllerTypeId ZAPPER{"nes.zapper"};
const ControllerTypeId SNES_PAD{"snes.pad"};
const ControllerTypeId SNES_MOUSE{"snes.mouse"};
const ControllerTypeId DS{"nds.pad"};
} // namespace

TEST_F(ControllerInputTest, TheMouseAimsTheFirstPointerPort) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_service.addGamepad(std::make_shared<TestGamepad>(8));
  m_service.addGamepad(std::make_shared<TestGamepad>(9));
  m_portSetup.set(portsOf({NES_PAD, ZAPPER, ZAPPER}));

  m_service.updateMouseState(0.5, -0.25, false);
  m_service.updateMouseButtons(true, false, false);
  m_service.poll();

  EXPECT_TRUE(allNeutral(m_service.getFrame(0)));

  const auto first = m_service.getFrame(1);
  EXPECT_EQ(valueOf(first, "aim", controls::Part::X), 16383);
  EXPECT_EQ(valueOf(first, "aim", controls::Part::Y), -8191);
  EXPECT_EQ(valueOf(first, "aim", controls::Part::OnScreen), 1);
  EXPECT_EQ(valueOf(first, "trigger"), 1);

  EXPECT_TRUE(allNeutral(m_service.getFrame(2)));
}

TEST_F(ControllerInputTest, AMousePlayerNeedsNoPad) {
  m_portSetup.set(portsOf({ZAPPER}));

  m_service.updateMouseState(-0.5, 0.5, false);
  m_service.updateMouseButtons(true, false, false);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  EXPECT_EQ(valueOf(frame, "aim", controls::Part::X), -16383);
  EXPECT_EQ(valueOf(frame, "aim", controls::Part::OnScreen), 1);
  EXPECT_EQ(valueOf(frame, "trigger"), 1);
}

TEST_F(ControllerInputTest, ThePadInAPointerPortStillWorks) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({ZAPPER}));

  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "trigger"), 1);
}

TEST_F(ControllerInputTest, AMouseOffTheGameIsOffScreen) {
  m_portSetup.set(portsOf({ZAPPER}));

  m_service.updateMouseState(0.5, 0.5, false);
  m_service.updateMouseOffscreen(true);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  EXPECT_EQ(valueOf(frame, "aim", controls::Part::X), 0);
  EXPECT_EQ(valueOf(frame, "aim", controls::Part::OnScreen), 0);
}

TEST_F(ControllerInputTest, TheAimIsOffScreenUntilTheMouseIsOverTheGame) {
  m_portSetup.set(portsOf({ZAPPER}));

  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "aim", controls::Part::OnScreen), 0);

  m_service.updateMouseState(0.0, 0.0, false);
  m_service.poll();
  EXPECT_EQ(valueOf(m_service.getFrame(0), "aim", controls::Part::OnScreen), 1);
}

TEST_F(ControllerInputTest, MouseMotionIsCountedOncePerPoll) {
  m_portSetup.set(portsOf({SNES_PAD, SNES_MOUSE}));

  m_service.updateMouseMotion(5, -3);
  m_service.updateMouseMotion(5, -3);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(1), "motion", controls::Part::X), 10);
  EXPECT_EQ(valueOf(m_service.getFrame(1), "motion", controls::Part::Y), -6);

  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(1), "motion", controls::Part::X), 0);
}

TEST_F(ControllerInputTest, TheRightButtonClicksTheMousesRightButton) {
  m_portSetup.set(portsOf({SNES_MOUSE}));

  m_service.updateMouseButtons(false, true, false);
  m_service.poll();

  EXPECT_EQ(valueOf(m_service.getFrame(0), "left"), 0);
  EXPECT_EQ(valueOf(m_service.getFrame(0), "right"), 1);
}

TEST_F(ControllerInputTest, TheMouseTouchesTheDsScreen) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({DS}));

  m_service.updateMouseState(0.25, 0.75, false);
  m_service.updateMouseButtons(true, false, false);
  m_service.setInput(7, EastFace, 32767);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  EXPECT_EQ(valueOf(frame, "touchscreen", controls::Part::X), 8191);
  EXPECT_EQ(valueOf(frame, "touchscreen", controls::Part::Y), 24575);
  EXPECT_EQ(valueOf(frame, "touch"), 1);
  EXPECT_EQ(valueOf(frame, "a"), 1);
}

TEST_F(ControllerInputTest, TheOldPointerPathStillSeesTheMouse) {
  m_portSetup.set(portsOf({ZAPPER}));

  m_service.updateMouseState(0.5, -0.25, true);
  m_service.poll();

  EXPECT_EQ(m_service.getPointerPosition(), (std::pair<int16_t, int16_t>{16383, -8191}));
  EXPECT_TRUE(m_service.isPressed());
}

} // namespace firelight::input

