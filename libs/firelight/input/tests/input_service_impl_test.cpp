#include "test_gamepad.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/sdl_input_service.hpp>
#include <firelight/input/shortcut_mapping.hpp>
#include <firelight/input/shortcut_registry.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <atomic>
#include <gtest/gtest.h>
#include <thread>

namespace firelight::db {
class InputServiceImplTest : public testing::Test {
protected:
  InputServiceImplTest() {
    m_connectedHandler = EventDispatcher::instance().subscribe<input::GamepadConnectedEvent>(
        [this](const input::GamepadConnectedEvent &event) { m_connectedEvents.push_back(event); });

    m_disconnectedHandler = EventDispatcher::instance().subscribe<input::GamepadDisconnectedEvent>(
        [this](const input::GamepadDisconnectedEvent &event) { m_disconnectedEvents.push_back(event); });

    m_orderChangedHandler = EventDispatcher::instance().subscribe<input::GamepadOrderChangedEvent>(
        [this](const input::GamepadOrderChangedEvent &event) { m_orderChangedEvents.push_back(event); });
  }

  input::SqliteControllerRepository m_repo = input::SqliteControllerRepository(":memory:");
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::FixedPortSetupSource m_portSetup{controls::PortSetup{}};

  ScopedConnection m_connectedHandler;
  ScopedConnection m_disconnectedHandler;
  ScopedConnection m_orderChangedHandler;

  std::vector<input::GamepadConnectedEvent> m_connectedEvents;
  std::vector<input::GamepadDisconnectedEvent> m_disconnectedEvents;
  std::vector<input::GamepadOrderChangedEvent> m_orderChangedEvents;
};

TEST_F(InputServiceImplTest, AddGamepadTest) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>();

  inputService.addGamepad(gamepad);
  ASSERT_EQ(gamepad->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, gamepad);
}

TEST_F(InputServiceImplTest, PlatformPreferredControllerPromotedToPlayerOne) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);

  auto xboxPad = std::make_shared<input::TestGamepad>(1);
  xboxPad->setType(MICROSOFT_XBOX_ONE);
  auto n64Pad = std::make_shared<input::TestGamepad>(2);
  n64Pad->setType(NINTENDO_NSO_N64);

  inputService.addGamepad(xboxPad);
  inputService.addGamepad(n64Pad);
  ASSERT_EQ(xboxPad->getPlayerIndex(), 0);
  ASSERT_EQ(n64Pad->getPlayerIndex(), 1);

  constexpr int platformId = 5;
  m_repo.setPlatformPreferredType(platformId, NINTENDO_NSO_N64);

  inputService.applyGameContext(std::nullopt, platformId);

  ASSERT_EQ(n64Pad->getPlayerIndex(), 0);
  ASSERT_EQ(xboxPad->getPlayerIndex(), 1);
}

TEST_F(InputServiceImplTest, SessionPreferredControllerOverridesStoredPreference) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);

  auto xboxPad = std::make_shared<input::TestGamepad>(1);
  xboxPad->setType(MICROSOFT_XBOX_ONE);
  auto n64Pad = std::make_shared<input::TestGamepad>(2);
  n64Pad->setType(NINTENDO_NSO_N64);

  inputService.addGamepad(xboxPad);
  inputService.addGamepad(n64Pad);

  constexpr int platformId = 5;
  m_repo.setPlatformPreferredType(platformId, MICROSOFT_XBOX_ONE);
  inputService.setSessionPreferredControllerType(platformId, NINTENDO_NSO_N64);

  inputService.applyGameContext(std::nullopt, platformId);

  ASSERT_EQ(n64Pad->getPlayerIndex(), 0);
  ASSERT_EQ(xboxPad->getPlayerIndex(), 1);
}

TEST_F(InputServiceImplTest, AddKeyboardTest) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto keyboard = std::make_shared<input::TestGamepad>();

  inputService.setKeyboard(keyboard);
  ASSERT_EQ(keyboard->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, keyboard);
}

TEST_F(InputServiceImplTest, AddKeyboardThenGamepadWithoutPreferGamepadTest) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.setPreferGamepadOverKeyboard(false);
  auto keyboard = std::make_shared<input::TestGamepad>();

  inputService.setKeyboard(keyboard);
  ASSERT_EQ(keyboard->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, keyboard);

  auto gamepad = std::make_shared<input::TestGamepad>();
  inputService.addGamepad(gamepad);

  ASSERT_EQ(gamepad->getPlayerIndex(), 1);
  retrieved = inputService.getPlayerGamepad(1);
  ASSERT_EQ(retrieved, gamepad);

  ASSERT_EQ(keyboard->getPlayerIndex(), 0);

  ASSERT_EQ(inputService.listGamepads().size(), 2);
}

TEST_F(InputServiceImplTest, AddKeyboardThenGamepadWithPreferGamepadTest) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.setPreferGamepadOverKeyboard(true);
  auto keyboard = std::make_shared<input::TestGamepad>();

  inputService.setKeyboard(keyboard);
  ASSERT_EQ(keyboard->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, keyboard);

  auto gamepad = std::make_shared<input::TestGamepad>();
  inputService.addGamepad(gamepad);

  ASSERT_EQ(inputService.listGamepads().size(), 2);

  ASSERT_EQ(gamepad->getPlayerIndex(), 0);
  retrieved = inputService.getPlayerGamepad(1);
  ASSERT_EQ(retrieved, keyboard);

  ASSERT_EQ(keyboard->getPlayerIndex(), 1);

  inputService.removeGamepadByPlayerIndex(0);
  ASSERT_EQ(gamepad->getPlayerIndex(), -1);

  ASSERT_EQ(keyboard->getPlayerIndex(), 1);
  ASSERT_EQ(keyboard, inputService.getPlayerGamepad(1));

  inputService.addGamepad(gamepad);
  ASSERT_EQ(gamepad->getPlayerIndex(), 0);
  ASSERT_EQ(gamepad, inputService.getPlayerGamepad(0));
  ASSERT_EQ(keyboard, inputService.getPlayerGamepad(1));
}

TEST_F(InputServiceImplTest, RemoveGamepadByInstanceIdTest) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>();

  inputService.addGamepad(gamepad);
  ASSERT_EQ(gamepad->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, gamepad);

  inputService.removeGamepadByInstanceId(gamepad->getInstanceId());
  retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, nullptr);
  ASSERT_EQ(0, inputService.listGamepads().size());
}

TEST_F(InputServiceImplTest, RemoveGamepadByPlayerIndex) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>();

  inputService.addGamepad(gamepad);
  ASSERT_EQ(gamepad->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, gamepad);

  inputService.removeGamepadByPlayerIndex(0);
  retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, nullptr);
  ASSERT_EQ(0, inputService.listGamepads().size());
}

TEST_F(InputServiceImplTest, GetPlayerGamepadEmptySlotReturnsNull) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  EXPECT_EQ(inputService.getPlayerGamepad(3), nullptr);
}

TEST_F(InputServiceImplTest, ChangeGamepadOrderSwapsSlots) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  auto padB = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);
  ASSERT_EQ(padA->getPlayerIndex(), 0);
  ASSERT_EQ(padB->getPlayerIndex(), 1);

  inputService.changeGamepadOrder({{0, 1}, {1, 0}});
  EXPECT_EQ(inputService.getPlayerGamepad(0), padB);
  EXPECT_EQ(inputService.getPlayerGamepad(1), padA);
}

TEST_F(InputServiceImplTest, GameContextOverrideSwapsProfileAndRestores) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  const auto overrideProfile = m_repo.createProfile("GameOverride");
  ASSERT_TRUE(overrideProfile);
  m_repo.setGameProfileOverride("hashX", overrideProfile->getId());

  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(pad->getProfile());
  const auto deviceDefaultId = pad->getProfile()->getId();

  inputService.applyGameContext("hashX", -1);
  ASSERT_TRUE(pad->getProfile());
  EXPECT_EQ(pad->getProfile()->getId(), overrideProfile->getId());

  inputService.clearGameContext();
  EXPECT_EQ(pad->getProfile()->getId(), deviceDefaultId);
}

TEST_F(InputServiceImplTest, AddGamepadPublishesConnectedEvent) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);

  inputService.addGamepad(pad);

  ASSERT_EQ(m_connectedEvents.size(), 1u);
  EXPECT_EQ(m_connectedEvents[0].gamepad, pad);
  EXPECT_TRUE(m_disconnectedEvents.empty());
}

TEST_F(InputServiceImplTest, RemoveByInstanceIdPublishesDisconnectedWithSlot) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_EQ(pad->getPlayerIndex(), 0);

  inputService.removeGamepadByInstanceId(1);

  ASSERT_EQ(m_disconnectedEvents.size(), 1u);
  EXPECT_EQ(m_disconnectedEvents[0].playerIndex, 0);
  EXPECT_EQ(inputService.getPlayerGamepad(0), nullptr);
}

TEST_F(InputServiceImplTest, UnpluggingMiddleFreesSlotAndItIsReused) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto p0 = std::make_shared<input::TestGamepad>(1);
  auto p1 = std::make_shared<input::TestGamepad>(2);
  auto p2 = std::make_shared<input::TestGamepad>(3);
  inputService.addGamepad(p0);
  inputService.addGamepad(p1);
  inputService.addGamepad(p2);
  ASSERT_EQ(p1->getPlayerIndex(), 1);

  inputService.removeGamepadByInstanceId(2);

  EXPECT_EQ(inputService.getPlayerGamepad(0), p0);
  EXPECT_EQ(inputService.getPlayerGamepad(1), nullptr);
  EXPECT_EQ(inputService.getPlayerGamepad(2), p2);

  auto p3 = std::make_shared<input::TestGamepad>(4);
  inputService.addGamepad(p3);
  EXPECT_EQ(p3->getPlayerIndex(), 1);
}

TEST_F(InputServiceImplTest, ReplugSameDeviceReusesItsProfile) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto first = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(first);
  ASSERT_TRUE(first->getProfile());
  const auto profileId = first->getProfile()->getId();

  inputService.removeGamepadByInstanceId(1);

  auto again = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(again);
  ASSERT_TRUE(again->getProfile());
  EXPECT_EQ(again->getProfile()->getId(), profileId);
}

TEST_F(InputServiceImplTest, RemoveUnknownInstanceIsNoOp) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  m_disconnectedEvents.clear();

  inputService.removeGamepadByInstanceId(999);

  EXPECT_TRUE(m_disconnectedEvents.empty());
  EXPECT_EQ(inputService.getPlayerGamepad(0), pad);
}

TEST_F(InputServiceImplTest, RemoveEmptyPlayerIndexIsNoOp) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.removeGamepadByPlayerIndex(5);
  EXPECT_TRUE(m_disconnectedEvents.empty());
}

TEST_F(InputServiceImplTest, ChangeOrderPublishesOrderChangedEvent) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));

  inputService.changeGamepadOrder({{0, 1}, {1, 0}});

  EXPECT_FALSE(m_orderChangedEvents.empty());
}

TEST_F(InputServiceImplTest, SwapGamepadsExchangesSlotsAndPlayerIndices) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  auto padB = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);

  inputService.swapGamepads(0, 1);

  EXPECT_EQ(inputService.getPlayerGamepad(0), padB);
  EXPECT_EQ(inputService.getPlayerGamepad(1), padA);
  EXPECT_EQ(padA->getPlayerIndex(), 1);
  EXPECT_EQ(padB->getPlayerIndex(), 0);
}

TEST_F(InputServiceImplTest, SwapGamepadsWithAnEmptySlotMovesThePadThere) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(padA);

  inputService.swapGamepads(0, 2);

  EXPECT_EQ(inputService.getPlayerGamepad(0), nullptr);
  EXPECT_EQ(inputService.getPlayerGamepad(2), padA);
  EXPECT_EQ(padA->getPlayerIndex(), 2);

  auto padB = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(padB);
  EXPECT_EQ(padB->getPlayerIndex(), 0);
}

TEST_F(InputServiceImplTest, MoveGamepadForwardShiftsTheSlotsBetweenBack) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  auto padB = std::make_shared<input::TestGamepad>(2);
  auto padC = std::make_shared<input::TestGamepad>(3);
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);
  inputService.addGamepad(padC);

  inputService.moveGamepad(0, 2);

  EXPECT_EQ(inputService.getPlayerGamepad(0), padB);
  EXPECT_EQ(inputService.getPlayerGamepad(1), padC);
  EXPECT_EQ(inputService.getPlayerGamepad(2), padA);
  EXPECT_EQ(padB->getPlayerIndex(), 0);
  EXPECT_EQ(padC->getPlayerIndex(), 1);
  EXPECT_EQ(padA->getPlayerIndex(), 2);
}

TEST_F(InputServiceImplTest, MoveGamepadBackwardShiftsTheSlotsBetweenForward) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  auto padB = std::make_shared<input::TestGamepad>(2);
  auto padC = std::make_shared<input::TestGamepad>(3);
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);
  inputService.addGamepad(padC);

  inputService.moveGamepad(2, 0);

  EXPECT_EQ(inputService.getPlayerGamepad(0), padC);
  EXPECT_EQ(inputService.getPlayerGamepad(1), padA);
  EXPECT_EQ(inputService.getPlayerGamepad(2), padB);
  EXPECT_EQ(padC->getPlayerIndex(), 0);
  EXPECT_EQ(padA->getPlayerIndex(), 1);
  EXPECT_EQ(padB->getPlayerIndex(), 2);
}

TEST_F(InputServiceImplTest, MoveGamepadCarriesAnEmptySlotAlong) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  auto padB = std::make_shared<input::TestGamepad>(2);
  auto padC = std::make_shared<input::TestGamepad>(3);
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);
  inputService.addGamepad(padC);
  inputService.removeGamepadByInstanceId(2);
  ASSERT_EQ(inputService.getPlayerGamepad(1), nullptr);

  inputService.moveGamepad(0, 2);

  EXPECT_EQ(inputService.getPlayerGamepad(0), nullptr);
  EXPECT_EQ(inputService.getPlayerGamepad(1), padC);
  EXPECT_EQ(inputService.getPlayerGamepad(2), padA);
  EXPECT_EQ(padC->getPlayerIndex(), 1);
  EXPECT_EQ(padA->getPlayerIndex(), 2);
}

TEST_F(InputServiceImplTest, MoveGamepadPublishesWhereItMovedFromAndTo) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));
  m_orderChangedEvents.clear();

  inputService.moveGamepad(0, 1);

  ASSERT_EQ(m_orderChangedEvents.size(), 1u);
  EXPECT_EQ(m_orderChangedEvents.front().from, 0);
  EXPECT_EQ(m_orderChangedEvents.front().to, 1);
}

TEST_F(InputServiceImplTest, ChangeGamepadOrderPublishesWithoutAMove) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));
  m_orderChangedEvents.clear();

  inputService.changeGamepadOrder({{0, 1}, {1, 0}});

  ASSERT_EQ(m_orderChangedEvents.size(), 1u);
  EXPECT_EQ(m_orderChangedEvents.front().from, -1);
  EXPECT_EQ(m_orderChangedEvents.front().to, -1);
}

TEST_F(InputServiceImplTest, MoveGamepadFromAnEmptySlotDoesNothing) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(padA);
  m_orderChangedEvents.clear();

  inputService.moveGamepad(2, 0);

  EXPECT_EQ(inputService.getPlayerGamepad(0), padA);
  EXPECT_EQ(padA->getPlayerIndex(), 0);
  EXPECT_TRUE(m_orderChangedEvents.empty());
}

TEST_F(InputServiceImplTest, ListGamepadsTracksConnectAndDisconnect) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto a = std::make_shared<input::TestGamepad>(1);
  auto b = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(a);
  inputService.addGamepad(b);
  EXPECT_EQ(inputService.listGamepads().size(), 2u);

  inputService.removeGamepadByInstanceId(1);
  EXPECT_EQ(inputService.listGamepads().size(), 1u);
}

TEST_F(InputServiceImplTest, ExtraDeviceBeyondMaxPlayersGetsNoSlotButConnects) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  std::vector<std::shared_ptr<input::TestGamepad>> pads;
  for (int i = 1; i <= 16; ++i) {
    auto pad = std::make_shared<input::TestGamepad>(i);
    pads.push_back(pad);
    inputService.addGamepad(pad);
  }
  for (int i = 0; i < 16; ++i) {
    EXPECT_EQ(pads[i]->getPlayerIndex(), i);
  }

  auto overflow = std::make_shared<input::TestGamepad>(17);
  inputService.addGamepad(overflow);

  EXPECT_EQ(overflow->getPlayerIndex(), -1);
  EXPECT_EQ(m_connectedEvents.size(), 17u);
  EXPECT_EQ(inputService.listGamepads().size(), 17u);
}

TEST_F(InputServiceImplTest, RapidConnectDisconnectCyclesKeepBalancedEvents) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  for (int i = 1; i <= 20; ++i) {
    auto pad = std::make_shared<input::TestGamepad>(i);
    inputService.addGamepad(pad);
    inputService.removeGamepadByInstanceId(i);
  }

  EXPECT_EQ(m_connectedEvents.size(), 20u);
  EXPECT_EQ(m_disconnectedEvents.size(), 20u);
  EXPECT_TRUE(inputService.listGamepads().empty());
  EXPECT_EQ(inputService.getPlayerGamepad(0), nullptr);
}

TEST_F(InputServiceImplTest, UnpluggingGamepadLeavesKeyboardConnected) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  inputService.setPreferGamepadOverKeyboard(true);
  auto keyboard = std::make_shared<input::TestGamepad>(-2);
  inputService.setKeyboard(keyboard);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);

  ASSERT_EQ(pad->getPlayerIndex(), 0);
  ASSERT_EQ(keyboard->getPlayerIndex(), 1);

  inputService.removeGamepadByInstanceId(1);

  EXPECT_EQ(inputService.getPlayerGamepad(1), keyboard);
  bool keyboardStillListed = false;
  for (const auto &g : inputService.listGamepads()) {
    if (g == keyboard) {
      keyboardStillListed = true;
    }
  }
  EXPECT_TRUE(keyboardStillListed);
}

TEST_F(InputServiceImplTest, ConcurrentReadsDuringConnectDisconnectAreSafe) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  constexpr int SLOTS = 16;

  std::atomic<bool> stop{false};
  std::thread reader([&] {
    while (!stop.load(std::memory_order_relaxed)) {
      for (int i = 0; i < SLOTS; ++i) {
        (void)(inputService.getPlayerGamepad(i) != nullptr);
        (void)inputService.getRetropadForPlayerIndex(i);
      }
      const auto all = inputService.listGamepads();
      for (const auto &g : all) {
        if (g) {
          (void)g->getInstanceId();
        }
      }
    }
  });

  for (int round = 0; round < 500; ++round) {
    std::vector<std::shared_ptr<input::TestGamepad>> pads;
    for (int i = 0; i < 4; ++i) {
      auto pad = std::make_shared<input::TestGamepad>(round * 4 + i + 1);
      pads.push_back(pad);
      inputService.addGamepad(pad);
    }
    for (const auto &pad : pads) {
      inputService.removeGamepadByInstanceId(pad->getInstanceId());
    }
  }

  stop.store(true, std::memory_order_relaxed);
  reader.join();

  EXPECT_TRUE(inputService.listGamepads().empty());
  for (int i = 0; i < SLOTS; ++i) {
    EXPECT_EQ(inputService.getPlayerGamepad(i), nullptr);
  }
}

TEST_F(InputServiceImplTest, ConcurrentReadsDuringOrderChangesAreSafe) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto a = std::make_shared<input::TestGamepad>(1);
  auto b = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(a);
  inputService.addGamepad(b);

  std::atomic<bool> stop{false};
  std::thread reader([&] {
    while (!stop.load(std::memory_order_relaxed)) {
      (void)inputService.getPlayerGamepad(0);
      (void)inputService.getPlayerGamepad(1);
      (void)inputService.listGamepads();
    }
  });

  for (int i = 0; i < 2000; ++i) {
    inputService.changeGamepadOrder({{0, 1}, {1, 0}});
  }

  stop.store(true, std::memory_order_relaxed);
  reader.join();

  EXPECT_EQ(inputService.listGamepads().size(), 2u);
  EXPECT_NE(inputService.getPlayerGamepad(0), nullptr);
  EXPECT_NE(inputService.getPlayerGamepad(1), nullptr);
  EXPECT_NE(inputService.getPlayerGamepad(0), inputService.getPlayerGamepad(1));
}

TEST_F(InputServiceImplTest, AxisDecodeSetsBothStickDirections) {
  using input::SDLInputService;

  const auto centered = SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_LEFTX, 0);
  ASSERT_EQ(centered.size(), 2u);
  EXPECT_EQ(centered[0], std::make_pair(input::LeftStickLeft, false));
  EXPECT_EQ(centered[1], std::make_pair(input::LeftStickRight, false));

  const auto right = SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_LEFTX, 20000);
  EXPECT_EQ(right[0], std::make_pair(input::LeftStickLeft, false));
  EXPECT_EQ(right[1], std::make_pair(input::LeftStickRight, true));

  const auto left = SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_LEFTX, -20000);
  EXPECT_EQ(left[0], std::make_pair(input::LeftStickLeft, true));
  EXPECT_EQ(left[1], std::make_pair(input::LeftStickRight, false));
}

TEST_F(InputServiceImplTest, AxisDecodeTreatsTriggersAsOneDirection) {
  using input::SDLInputService;

  const auto released = SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0);
  ASSERT_EQ(released.size(), 1u);
  EXPECT_EQ(released[0], std::make_pair(input::RightTrigger, false));

  const auto pulled = SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 20000);
  ASSERT_EQ(pulled.size(), 1u);
  EXPECT_EQ(pulled[0], std::make_pair(input::RightTrigger, true));

  EXPECT_TRUE(SDLInputService::decodeAxisMotion(SDL_CONTROLLER_AXIS_MAX, 20000).empty());
}

TEST_F(InputServiceImplTest, TriggerAxisFiresShortcutBoundToIt) {
  input::ShortcutRegistry::instance().clear();
  input::ShortcutAction action;
  action.id = "fast_forward";
  action.activation = input::ActivationType::Press;
  action.scope = input::ScopeAlways;
  input::ShortcutRegistry::instance().registerAction(action);

  std::vector<input::ShortcutEvent> fired;
  auto handler = EventDispatcher::instance().subscribe<input::ShortcutEvent>(
      [&fired](const input::ShortcutEvent &event) { fired.push_back(event); });

  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>(7);
  inputService.addGamepad(gamepad);

  auto profile = std::make_shared<input::GamepadProfile>(1);
  auto mapping = std::make_shared<input::ShortcutMapping>();
  input::InputSource trigger;
  trigger.type = input::SourceType::AxisPositive;
  trigger.code = input::RightTrigger;
  mapping->setBindings("fast_forward", {trigger});
  profile->setShortcutMapping(mapping);
  gamepad->setProfile(profile);

  inputService.handleAxisMotion(7, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 20000);
  ASSERT_EQ(fired.size(), 1u);
  EXPECT_EQ(fired[0].id, "fast_forward");
  EXPECT_EQ(fired[0].phase, input::ShortcutPhase::Started);

  inputService.handleAxisMotion(7, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 25000);
  EXPECT_EQ(fired.size(), 1u);

  inputService.handleAxisMotion(7, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0);
  EXPECT_EQ(fired.size(), 1u);

  inputService.handleAxisMotion(7, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 20000);
  EXPECT_EQ(fired.size(), 2u);

  input::ShortcutRegistry::instance().clear();
}

TEST_F(InputServiceImplTest, RumbleScaleReachesOnlyTheControllersUsingTheProfile) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1, 10);
  auto padASibling = std::make_shared<input::TestGamepad>(2, 10);
  auto padB = std::make_shared<input::TestGamepad>(3, 20);
  const auto profileB = m_repo.createProfile("Profile B");
  ASSERT_TRUE(profileB);
  m_repo.updateDeviceInfo(padB->getDeviceIdentifier(), input::DeviceInfo{"Pad B", profileB->getId()});
  inputService.addGamepad(padA);
  inputService.addGamepad(padASibling);
  inputService.addGamepad(padB);
  ASSERT_TRUE(padA->getProfile());
  ASSERT_TRUE(padASibling->getProfile());
  ASSERT_TRUE(padB->getProfile());
  const auto profileA = padA->getProfile()->getId();
  ASSERT_EQ(padASibling->getProfile()->getId(), profileA);
  ASSERT_NE(padB->getProfile()->getId(), profileA);

  inputService.setRumbleScale(profileA, 40);

  EXPECT_EQ(padA->getLastRumbleScale(), 40);
  EXPECT_EQ(padASibling->getLastRumbleScale(), 40);
  EXPECT_FALSE(padB->getLastRumbleScale().has_value());
}

TEST_F(InputServiceImplTest, LightColorReachesOnlyTheControllersUsingTheProfile) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1, 10);
  auto padB = std::make_shared<input::TestGamepad>(2, 20);
  const auto profileB = m_repo.createProfile("Profile B");
  ASSERT_TRUE(profileB);
  m_repo.updateDeviceInfo(padB->getDeviceIdentifier(), input::DeviceInfo{"Pad B", profileB->getId()});
  inputService.addGamepad(padA);
  inputService.addGamepad(padB);
  ASSERT_TRUE(padA->getProfile());
  ASSERT_TRUE(padB->getProfile());
  const auto profileA = padA->getProfile()->getId();
  ASSERT_NE(padB->getProfile()->getId(), profileA);

  inputService.setLightColor(profileA, 0xFF8000);

  EXPECT_TRUE(padA->hasReceivedLightColor());
  EXPECT_EQ(padA->getLastLightColor(), 0xFF8000u);
  EXPECT_FALSE(padB->hasReceivedLightColor());

  inputService.setLightColor(profileA, std::nullopt);

  EXPECT_FALSE(padA->getLastLightColor().has_value());
  EXPECT_FALSE(padB->hasReceivedLightColor());
}

TEST_F(InputServiceImplTest, AProfileWithNoControllerTouchesNothing) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(pad->getProfile());

  inputService.setRumbleScale(pad->getProfile()->getId() + 100, 10);
  inputService.setLightColor(pad->getProfile()->getId() + 100, 0x00FF00);

  EXPECT_FALSE(pad->getLastRumbleScale().has_value());
  EXPECT_FALSE(pad->hasReceivedLightColor());
}

TEST_F(InputServiceImplTest, TheGameOverrideProfileIsTargetedWhileTheGameContextIsApplied) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  const auto overrideProfile = m_repo.createProfile("GameOverride");
  ASSERT_TRUE(overrideProfile);
  m_repo.setGameProfileOverride("hashX", overrideProfile->getId());

  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(pad->getProfile());
  const auto deviceDefaultId = pad->getProfile()->getId();
  ASSERT_NE(deviceDefaultId, overrideProfile->getId());

  inputService.applyGameContext("hashX", -1);
  inputService.setRumbleScale(deviceDefaultId, 30);
  inputService.setLightColor(deviceDefaultId, 0x00FF00);

  EXPECT_FALSE(pad->getLastRumbleScale().has_value());
  EXPECT_FALSE(pad->hasReceivedLightColor());

  inputService.setRumbleScale(overrideProfile->getId(), 60);
  inputService.setLightColor(overrideProfile->getId(), 0x0000FF);

  EXPECT_EQ(pad->getLastRumbleScale(), 60);
  EXPECT_EQ(pad->getLastLightColor(), 0x0000FFu);

  inputService.clearGameContext();
  inputService.setRumbleScale(overrideProfile->getId(), 10);

  EXPECT_EQ(pad->getLastRumbleScale(), 60);

  inputService.setRumbleScale(deviceDefaultId, 20);

  EXPECT_EQ(pad->getLastRumbleScale(), 20);
}

TEST_F(InputServiceImplTest, TheKeyboardIsNotTargeted) {
  input::SDLInputService inputService(m_layouts, m_portSetup, m_repo);
  auto keyboard = std::make_shared<input::TestGamepad>(-2);
  inputService.setKeyboard(keyboard);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(keyboard->getProfile());
  ASSERT_TRUE(pad->getProfile());
  const auto profileId = pad->getProfile()->getId();
  ASSERT_EQ(keyboard->getProfile()->getId(), profileId);

  inputService.setRumbleScale(profileId, 50);
  inputService.setLightColor(profileId, 0xFF0000);

  EXPECT_EQ(pad->getLastRumbleScale(), 50);
  EXPECT_TRUE(pad->hasReceivedLightColor());
  EXPECT_FALSE(keyboard->getLastRumbleScale().has_value());
  EXPECT_FALSE(keyboard->hasReceivedLightColor());
}

TEST_F(InputServiceImplTest, ScaleRumbleScalesByAClampedPercent) {
  using input::SdlController;

  EXPECT_EQ(SdlController::scaleRumble(65535, 100), 65535);
  EXPECT_EQ(SdlController::scaleRumble(65535, 50), 32767);
  EXPECT_EQ(SdlController::scaleRumble(40000, 25), 10000);
  EXPECT_EQ(SdlController::scaleRumble(40000, 0), 0);
  EXPECT_EQ(SdlController::scaleRumble(0, 100), 0);
  EXPECT_EQ(SdlController::scaleRumble(40000, 150), 40000);
  EXPECT_EQ(SdlController::scaleRumble(40000, -20), 0);
}

TEST_F(InputServiceImplTest, PlayerLightColorFollowsSdlsPlayerTable) {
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

}
