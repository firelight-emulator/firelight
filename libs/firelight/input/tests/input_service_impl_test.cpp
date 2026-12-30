#include "test_gamepad.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/input_service_impl.hpp>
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>();

  inputService.addGamepad(gamepad);
  ASSERT_EQ(gamepad->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, gamepad);
}

TEST_F(InputServiceImplTest, PlatformPreferredControllerPromotedToPlayerOne) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);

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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);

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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto keyboard = std::make_shared<input::TestGamepad>();

  inputService.setKeyboard(keyboard);
  ASSERT_EQ(keyboard->getPlayerIndex(), 0);

  auto retrieved = inputService.getPlayerGamepad(0);
  ASSERT_EQ(retrieved, keyboard);
}

TEST_F(InputServiceImplTest, AddKeyboardThenGamepadWithoutPreferGamepadTest) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  EXPECT_EQ(inputService.getPlayerGamepad(3), nullptr);
}

TEST_F(InputServiceImplTest, ChangeGamepadOrderSwapsSlots) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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

TEST_F(InputServiceImplTest, AGameLeavesEachDevicesProfileAlone) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(pad->getProfile());
  const auto profileId = pad->getProfile()->getId();

  inputService.applyGameContext("hashX", -1);
  EXPECT_EQ(pad->getProfile()->getId(), profileId);

  inputService.clearGameContext();
  EXPECT_EQ(pad->getProfile()->getId(), profileId);
}

TEST_F(InputServiceImplTest, AKeyboardSetToAPadProfileGetsItsOwnAndLeavesThePadProfileAlone) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  const auto padProfile = m_repo.createProfile("Pad");
  ASSERT_TRUE(padProfile);

  auto keyboard = std::make_shared<input::TestGamepad>(-2);
  keyboard->setDeviceType(DeviceType::Keyboard);
  m_repo.updateDeviceInfo(keyboard->getDeviceIdentifier(), input::DeviceInfo{"Keys", padProfile->getId()});

  inputService.setKeyboard(keyboard);

  ASSERT_TRUE(keyboard->getProfile());
  EXPECT_NE(keyboard->getProfile()->getId(), padProfile->getId());
  EXPECT_TRUE(keyboard->getProfile()->isKeyboardProfile());
  EXPECT_FALSE(padProfile->isKeyboardProfile());
  EXPECT_EQ(m_repo.getDeviceInfo(keyboard->getDeviceIdentifier())->profileId, keyboard->getProfile()->getId());
}

TEST_F(InputServiceImplTest, APadSetToAKeyboardProfileGetsItsOwn) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  const auto keyProfile = m_repo.createProfile("Keys", DeviceType::Keyboard);
  ASSERT_TRUE(keyProfile);

  auto pad = std::make_shared<input::TestGamepad>(1);
  m_repo.updateDeviceInfo(pad->getDeviceIdentifier(), input::DeviceInfo{"Pad", keyProfile->getId()});
  inputService.addGamepad(pad);

  ASSERT_TRUE(pad->getProfile());
  EXPECT_FALSE(pad->getProfile()->isKeyboardProfile());
  EXPECT_TRUE(keyProfile->isKeyboardProfile());
}

TEST_F(InputServiceImplTest, AGamesChangesAreKeptOnTheProfile) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  const auto profile = m_repo.createProfile("Pad");
  const auto other = m_repo.createProfile("Other");
  ASSERT_TRUE(profile && other);
  const platforms::ControllerTypeId n64{"n64.pad"};
  const input::BindTarget a{platforms::ControlId{"a"}};
  const input::Binding east{.source = {.type = input::SourceType::Button, .code = input::EastFace}};

  inputService.setGameBinding(profile->getId(), "hashX", n64, a, {east});

  EXPECT_EQ(inputService.getGameChanges(profile->getId(), "hashX", n64), (input::BindingSet{{a, {east}}}));
  EXPECT_EQ(inputService.gamesWithChanges(profile->getId()), std::vector<std::string>{"hashX"});
  EXPECT_TRUE(inputService.getGameChanges(other->getId(), "hashX", n64).empty());

  inputService.resetGameBinding(profile->getId(), "hashX", n64, a);
  EXPECT_TRUE(inputService.gamesWithChanges(profile->getId()).empty());
}

TEST_F(InputServiceImplTest, AddGamepadPublishesConnectedEvent) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);

  inputService.addGamepad(pad);

  ASSERT_EQ(m_connectedEvents.size(), 1u);
  EXPECT_EQ(m_connectedEvents[0].gamepad, pad);
  EXPECT_TRUE(m_disconnectedEvents.empty());
}

TEST_F(InputServiceImplTest, RemoveByInstanceIdPublishesDisconnectedWithSlot) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_EQ(pad->getPlayerIndex(), 0);

  inputService.removeGamepadByInstanceId(1);

  ASSERT_EQ(m_disconnectedEvents.size(), 1u);
  EXPECT_EQ(m_disconnectedEvents[0].playerIndex, 0);
  EXPECT_EQ(inputService.getPlayerGamepad(0), nullptr);
}

TEST_F(InputServiceImplTest, UnpluggingMiddleFreesSlotAndItIsReused) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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

TEST_F(InputServiceImplTest, GamepadsWithTheSameNameButDifferentIdsGetTheirOwnProfiles) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto usb = std::make_shared<input::TestGamepad>(1, 10, 1);
  auto bluetooth = std::make_shared<input::TestGamepad>(2, 10, 2);
  ASSERT_EQ(usb->getName(), bluetooth->getName());

  inputService.addGamepad(usb);
  inputService.addGamepad(bluetooth);

  ASSERT_TRUE(usb->getProfile());
  ASSERT_TRUE(bluetooth->getProfile());
  EXPECT_NE(usb->getProfile()->getId(), bluetooth->getProfile()->getId());
}

TEST_F(InputServiceImplTest, RemoveUnknownInstanceIsNoOp) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  m_disconnectedEvents.clear();

  inputService.removeGamepadByInstanceId(999);

  EXPECT_TRUE(m_disconnectedEvents.empty());
  EXPECT_EQ(inputService.getPlayerGamepad(0), pad);
}

TEST_F(InputServiceImplTest, RemoveEmptyPlayerIndexIsNoOp) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.removeGamepadByPlayerIndex(5);
  EXPECT_TRUE(m_disconnectedEvents.empty());
}

TEST_F(InputServiceImplTest, ChangeOrderPublishesOrderChangedEvent) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));

  inputService.changeGamepadOrder({{0, 1}, {1, 0}});

  EXPECT_FALSE(m_orderChangedEvents.empty());
}

TEST_F(InputServiceImplTest, SwapGamepadsExchangesSlotsAndPlayerIndices) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));
  m_orderChangedEvents.clear();

  inputService.moveGamepad(0, 1);

  ASSERT_EQ(m_orderChangedEvents.size(), 1u);
  EXPECT_EQ(m_orderChangedEvents.front().from, 0);
  EXPECT_EQ(m_orderChangedEvents.front().to, 1);
}

TEST_F(InputServiceImplTest, ChangeGamepadOrderPublishesWithoutAMove) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(1));
  inputService.addGamepad(std::make_shared<input::TestGamepad>(2));
  m_orderChangedEvents.clear();

  inputService.changeGamepadOrder({{0, 1}, {1, 0}});

  ASSERT_EQ(m_orderChangedEvents.size(), 1u);
  EXPECT_EQ(m_orderChangedEvents.front().from, -1);
  EXPECT_EQ(m_orderChangedEvents.front().to, -1);
}

TEST_F(InputServiceImplTest, MoveGamepadFromAnEmptySlotDoesNothing) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto padA = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(padA);
  m_orderChangedEvents.clear();

  inputService.moveGamepad(2, 0);

  EXPECT_EQ(inputService.getPlayerGamepad(0), padA);
  EXPECT_EQ(padA->getPlayerIndex(), 0);
  EXPECT_TRUE(m_orderChangedEvents.empty());
}

TEST_F(InputServiceImplTest, ListGamepadsTracksConnectAndDisconnect) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto a = std::make_shared<input::TestGamepad>(1);
  auto b = std::make_shared<input::TestGamepad>(2);
  inputService.addGamepad(a);
  inputService.addGamepad(b);
  EXPECT_EQ(inputService.listGamepads().size(), 2u);

  inputService.removeGamepadByInstanceId(1);
  EXPECT_EQ(inputService.listGamepads().size(), 1u);
}

TEST_F(InputServiceImplTest, ExtraDeviceBeyondMaxPlayersGetsNoSlotButConnects) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  constexpr int SLOTS = 16;

  std::atomic<bool> stop{false};
  std::thread reader([&] {
    while (!stop.load(std::memory_order_relaxed)) {
      for (int i = 0; i < SLOTS; ++i) {
        (void)(inputService.getPlayerGamepad(i) != nullptr);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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

namespace {
// Records every GamepadInputEvent while alive
struct InputEventLog {
  std::vector<input::GamepadInputEvent> events;
  ScopedConnection connection = EventDispatcher::instance().subscribe<input::GamepadInputEvent>(
      [this](const input::GamepadInputEvent &event) { events.push_back(event); });
};
} // namespace

TEST_F(InputServiceImplTest, AButtonPressAndReleasePublishOneEventEach) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(7));
  InputEventLog log;

  inputService.setInput(7, input::SouthFace, 32767);
  inputService.setInput(7, input::SouthFace, 32767);
  ASSERT_EQ(log.events.size(), 1u);
  EXPECT_EQ(log.events[0].input, input::SouthFace);
  EXPECT_TRUE(log.events[0].pressed);
  EXPECT_EQ(log.events[0].playerIndex, 0);

  inputService.setInput(7, input::SouthFace, 0);
  ASSERT_EQ(log.events.size(), 2u);
  EXPECT_FALSE(log.events[1].pressed);
}

TEST_F(InputServiceImplTest, AStickPublishesOnlyWhenItCrossesTheThreshold) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(7));
  InputEventLog log;

  inputService.setInput(7, input::LeftStickLeft, 4000);
  EXPECT_TRUE(log.events.empty());

  inputService.setInput(7, input::LeftStickLeft, 20000);
  inputService.setInput(7, input::LeftStickLeft, 25000);
  ASSERT_EQ(log.events.size(), 1u);
  EXPECT_EQ(log.events[0].input, input::LeftStickLeft);
  EXPECT_TRUE(log.events[0].pressed);

  inputService.setInput(7, input::LeftStickLeft, 1000);
  ASSERT_EQ(log.events.size(), 2u);
  EXPECT_FALSE(log.events[1].pressed);
}

TEST_F(InputServiceImplTest, InputFromAnUnknownDevicePublishesNothing) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  InputEventLog log;

  inputService.setInput(99, input::SouthFace, 32767);

  EXPECT_TRUE(log.events.empty());
}

TEST_F(InputServiceImplTest, ADeviceThatComesBackStartsWithNothingHeld) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(7));
  InputEventLog log;

  inputService.setInput(7, input::SouthFace, 32767);
  inputService.removeGamepadByInstanceId(7);
  inputService.addGamepad(std::make_shared<input::TestGamepad>(7));
  inputService.setInput(7, input::SouthFace, 32767);

  ASSERT_EQ(log.events.size(), 2u);
  EXPECT_TRUE(log.events[1].pressed);
}

TEST_F(InputServiceImplTest, AShortcutGoesFromGlobalToProfileToControllerTypeToGame) {
  input::ShortcutRegistry::instance().clear();
  input::ShortcutRegistry::instance().registerAction({.id = "pause", .scope = input::ScopeAlways});

  const auto target = input::shortcutTarget("pause");
  const platforms::ControllerTypeId n64{"n64.pad"};
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>(7);
  inputService.addGamepad(gamepad);
  const auto profile = gamepad->getProfile();
  const auto on = [](const input::GamepadInput input) {
    return std::vector<input::Binding>{{.source = {.type = input::SourceType::Button, .code = input}}};
  };
  const auto globalId = inputService.getGlobalShortcutsProfileId(DeviceType::Gamepad);
  profile->setBindings(n64, target, on(input::EastFace));
  profile->setGameBindings("game", n64, target, on(input::WestFace));

  int fired = 0;
  auto handler =
      EventDispatcher::instance().subscribe<input::ShortcutEvent>([&fired](const input::ShortcutEvent &) { ++fired; });
  const auto fires = [&](const input::GamepadInput input) {
    fired = 0;
    inputService.setInput(7, input, 32767);
    inputService.setInput(7, input, 0);
    return fired == 1;
  };

  inputService.setBindings(globalId, input::ANY_CONTROLLER, target, on(input::SouthFace));
  EXPECT_TRUE(fires(input::SouthFace));

  profile->setBindings(input::ANY_CONTROLLER, target, on(input::NorthFace));
  EXPECT_TRUE(fires(input::NorthFace));
  EXPECT_FALSE(fires(input::SouthFace));
  EXPECT_FALSE(fires(input::EastFace));

  m_portSetup.set({.ports = {controls::PortAssignment{platforms::ControllerTypeId{"snes.pad"}}}});
  EXPECT_TRUE(fires(input::NorthFace));

  m_portSetup.set({.ports = {controls::PortAssignment{n64}}});
  EXPECT_TRUE(fires(input::EastFace));
  EXPECT_FALSE(fires(input::NorthFace));

  inputService.applyGameContext("game", -1);
  EXPECT_TRUE(fires(input::WestFace));
  EXPECT_FALSE(fires(input::EastFace));

  input::ShortcutRegistry::instance().clear();
}

TEST_F(InputServiceImplTest, TheGameNeverSeesAButtonAHotkeyUsed) {
  input::ShortcutRegistry::instance().clear();
  input::ShortcutAction action;
  action.id = "pause";
  action.scope = input::ScopeInGame;
  input::ShortcutRegistry::instance().registerAction(action);

  m_portSetup.set({.ports = {controls::PortAssignment{platforms::ControllerTypeId{"n64.pad"}}}});
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>(7);
  inputService.addGamepad(gamepad);
  gamepad->getProfile()->setBindings(
      input::ANY_CONTROLLER, input::shortcutTarget("pause"),
      {{.source = {.type = input::SourceType::Button, .code = input::SouthFace, .modifiers = {input::Select}}}});

  const auto isAHeld = [&] {
    inputService.poll();
    const auto frame = inputService.getFrame(0);
    return frame.values[*frame.layout->indexOf(platforms::ControlId{"a"}, controls::Part::Value)] != 0;
  };

  inputService.setShortcutContext(input::ScopeInGame);
  inputService.setInput(7, input::SouthFace, 32767);
  EXPECT_TRUE(isAHeld());
  inputService.setInput(7, input::SouthFace, 0);

  inputService.setInput(7, input::Select, 32767);
  inputService.setInput(7, input::SouthFace, 32767);
  EXPECT_FALSE(isAHeld());

  inputService.setInput(7, input::SouthFace, 0);
  inputService.setInput(7, input::Select, 0);
  inputService.setInput(7, input::SouthFace, 32767);
  EXPECT_TRUE(isAHeld());

  input::ShortcutRegistry::instance().clear();
}

TEST_F(InputServiceImplTest, ADisabledActionNeverFiresOrTakesItsButton) {
  input::ShortcutRegistry::instance().clear();
  input::ShortcutAction action;
  action.id = "screenshot";
  action.scope = input::ScopeAlways;
  action.disabled = true;
  input::ShortcutRegistry::instance().registerAction(action);

  int fired = 0;
  auto handler =
      EventDispatcher::instance().subscribe<input::ShortcutEvent>([&fired](const input::ShortcutEvent &) { ++fired; });

  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>(7);
  inputService.addGamepad(gamepad);
  gamepad->getProfile()->setBindings(input::ANY_CONTROLLER, input::shortcutTarget("screenshot"),
                                     {{.source = {.type = input::SourceType::Button, .code = input::SouthFace}}});

  inputService.setInput(7, input::SouthFace, 32767);

  EXPECT_EQ(fired, 0);
  EXPECT_FALSE(gamepad->isSuppressed(input::SouthFace));

  input::ShortcutRegistry::instance().clear();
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

  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto gamepad = std::make_shared<input::TestGamepad>(7);
  inputService.addGamepad(gamepad);

  auto profile = std::make_shared<input::GamepadProfile>(1);
  input::InputSource trigger;
  trigger.type = input::SourceType::Button;
  trigger.code = input::RightTrigger;
  profile->setBindings(input::ANY_CONTROLLER, input::shortcutTarget("fast_forward"), {{.source = trigger}});
  gamepad->setProfile(profile);

  inputService.setInput(7, input::RightTrigger, 20000);
  ASSERT_EQ(fired.size(), 1u);
  EXPECT_EQ(fired[0].id, "fast_forward");
  EXPECT_EQ(fired[0].phase, input::ShortcutPhase::Started);

  inputService.setInput(7, input::RightTrigger, 25000);
  EXPECT_EQ(fired.size(), 1u);

  inputService.setInput(7, input::RightTrigger, 0);
  EXPECT_EQ(fired.size(), 1u);

  inputService.setInput(7, input::RightTrigger, 20000);
  EXPECT_EQ(fired.size(), 2u);

  input::ShortcutRegistry::instance().clear();
}

TEST_F(InputServiceImplTest, RumbleScaleReachesOnlyTheControllersUsingTheProfile) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
  auto pad = std::make_shared<input::TestGamepad>(1);
  inputService.addGamepad(pad);
  ASSERT_TRUE(pad->getProfile());

  inputService.setRumbleScale(pad->getProfile()->getId() + 100, 10);
  inputService.setLightColor(pad->getProfile()->getId() + 100, 0x00FF00);

  EXPECT_FALSE(pad->getLastRumbleScale().has_value());
  EXPECT_FALSE(pad->hasReceivedLightColor());
}

TEST_F(InputServiceImplTest, TheKeyboardIsNotTargeted) {
  input::InputServiceImpl inputService(m_layouts, m_portSetup, m_repo);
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

}
