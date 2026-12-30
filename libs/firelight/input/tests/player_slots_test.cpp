#include "test_gamepad.hpp"

#include <firelight/input/player_slots.hpp>

#include <gtest/gtest.h>

namespace firelight::input {
namespace {

std::shared_ptr<TestGamepad> pad(const int instanceId) { return std::make_shared<TestGamepad>(instanceId); }

void fillRemainingSlots(PlayerSlots &slots, const int firstInstanceId) {
  for (int id = firstInstanceId; slots.occupiedSlots().size() < PlayerSlots::MAX_PLAYERS; ++id) {
    slots.addGamepad(pad(id));
  }
}

TEST(PlayerSlotsTest, AGamepadTakesTheFirstFreeSlot) {
  PlayerSlots slots;
  const auto a = pad(1);
  const auto b = pad(2);

  EXPECT_TRUE(slots.addGamepad(a));
  EXPECT_TRUE(slots.addGamepad(b));

  EXPECT_EQ(a->getPlayerIndex(), 0);
  EXPECT_EQ(b->getPlayerIndex(), 1);
  EXPECT_EQ(slots.gamepadInSlot(1), b);
  EXPECT_EQ(slots.gamepadInSlot(2), nullptr);
}

TEST(PlayerSlotsTest, TheKeyboardKeepsItsSlotWhenGamepadsArentPreferred) {
  PlayerSlots slots;
  slots.setPreferGamepadOverKeyboard(false);
  const auto keyboard = pad(-2);
  const auto gamepad = pad(1);

  slots.setKeyboard(keyboard);
  slots.addGamepad(gamepad);

  EXPECT_EQ(keyboard->getPlayerIndex(), 0);
  EXPECT_EQ(gamepad->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, APreferredGamepadTakesTheKeyboardsSlot) {
  PlayerSlots slots;
  const auto keyboard = pad(-2);
  const auto gamepad = pad(1);

  slots.setKeyboard(keyboard);
  slots.addGamepad(gamepad);

  EXPECT_EQ(gamepad->getPlayerIndex(), 0);
  EXPECT_EQ(keyboard->getPlayerIndex(), 1);
  EXPECT_EQ(slots.gamepadInSlot(1), keyboard);
}

TEST(PlayerSlotsTest, APreferredGamepadTakesAnEarlierFreeSlotOverTheKeyboards) {
  PlayerSlots slots;
  const auto keyboard = pad(-2);
  slots.setKeyboard(keyboard);
  slots.addGamepad(pad(1));
  slots.removeGamepad(1);
  ASSERT_EQ(keyboard->getPlayerIndex(), 1);

  const auto gamepad = pad(2);
  slots.addGamepad(gamepad);

  EXPECT_EQ(gamepad->getPlayerIndex(), 0);
  EXPECT_EQ(keyboard->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, TheKeyboardLosesItsSlotWhenAPreferredGamepadNeedsTheLastOne) {
  PlayerSlots slots;
  const auto keyboard = pad(-2);
  slots.setKeyboard(keyboard);
  slots.setPreferGamepadOverKeyboard(false);
  fillRemainingSlots(slots, 1);
  slots.setPreferGamepadOverKeyboard(true);

  const auto gamepad = pad(100);
  EXPECT_TRUE(slots.addGamepad(gamepad));

  EXPECT_EQ(gamepad->getPlayerIndex(), 0);
  EXPECT_EQ(keyboard->getPlayerIndex(), -1);
}

TEST(PlayerSlotsTest, AGamepadBeyondTheLastSlotStaysConnectedWithoutOne) {
  PlayerSlots slots;
  fillRemainingSlots(slots, 1);

  const auto extra = pad(100);
  EXPECT_FALSE(slots.addGamepad(extra));

  EXPECT_EQ(extra->getPlayerIndex(), -1);
  EXPECT_EQ(slots.find(100), extra);
  EXPECT_EQ(slots.gamepads().size(), PlayerSlots::MAX_PLAYERS + 1);
}

TEST(PlayerSlotsTest, RemovingAGamepadFreesItsSlotForTheNextOne) {
  PlayerSlots slots;
  slots.addGamepad(pad(1));
  const auto b = pad(2);
  slots.addGamepad(b);
  slots.addGamepad(pad(3));

  const auto removed = slots.removeGamepad(2);

  ASSERT_TRUE(removed.has_value());
  EXPECT_EQ(removed->gamepad, b);
  EXPECT_EQ(removed->slot, 1);
  EXPECT_EQ(b->getPlayerIndex(), -1);
  EXPECT_EQ(slots.find(2), nullptr);

  const auto d = pad(4);
  slots.addGamepad(d);
  EXPECT_EQ(d->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, AReconnectedGamepadReturnsToItsSlotPastEmptyOnes) {
  PlayerSlots slots;
  slots.addGamepad(pad(1));
  ASSERT_TRUE(slots.move(0, 3));
  slots.removeGamepad(1);

  const auto again = pad(2);
  EXPECT_TRUE(slots.addGamepad(again));

  EXPECT_EQ(again->getPlayerIndex(), 3);
  EXPECT_EQ(slots.gamepadInSlot(3), again);
}

TEST(PlayerSlotsTest, GamepadsReconnectingInReverseOrderKeepTheirSlots) {
  PlayerSlots slots;
  slots.addGamepad(std::make_shared<TestGamepad>(1, 10));
  slots.addGamepad(std::make_shared<TestGamepad>(2, 20));
  slots.removeGamepad(1);
  slots.removeGamepad(2);

  const auto second = std::make_shared<TestGamepad>(3, 20);
  const auto first = std::make_shared<TestGamepad>(4, 10);
  slots.addGamepad(second);
  slots.addGamepad(first);

  EXPECT_EQ(first->getPlayerIndex(), 0);
  EXPECT_EQ(second->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, AReconnectedGamepadLeavesTheKeyboardAsPlayerOne) {
  PlayerSlots slots;
  const auto keyboard = pad(-2);
  slots.setKeyboard(keyboard);
  slots.addGamepad(pad(1));
  ASSERT_TRUE(slots.swap(0, 1));
  ASSERT_EQ(keyboard->getPlayerIndex(), 0);
  slots.removeGamepad(1);

  const auto again = pad(2);
  slots.addGamepad(again);

  EXPECT_EQ(keyboard->getPlayerIndex(), 0);
  EXPECT_EQ(again->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, AReconnectedGamepadTakesTheFirstFreeSlotWhenItsOwnWasTaken) {
  PlayerSlots slots;
  slots.addGamepad(std::make_shared<TestGamepad>(1, 10));
  slots.removeGamepad(1);
  const auto other = std::make_shared<TestGamepad>(2, 20);
  slots.addGamepad(other);

  const auto again = std::make_shared<TestGamepad>(3, 10);
  slots.addGamepad(again);

  EXPECT_EQ(other->getPlayerIndex(), 0);
  EXPECT_EQ(again->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, IdenticalGamepadsReturnToTheLowestRememberedSlotFirst) {
  PlayerSlots slots;
  slots.addGamepad(pad(1));
  slots.addGamepad(pad(2));
  slots.removeGamepad(2);
  slots.removeGamepad(1);

  const auto first = pad(3);
  const auto second = pad(4);
  slots.addGamepad(first);
  slots.addGamepad(second);

  EXPECT_EQ(first->getPlayerIndex(), 0);
  EXPECT_EQ(second->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, RemovingAnUnknownGamepadDoesNothing) {
  PlayerSlots slots;
  slots.addGamepad(pad(1));

  EXPECT_FALSE(slots.removeGamepad(99).has_value());
  EXPECT_EQ(slots.gamepads().size(), 1u);
}

TEST(PlayerSlotsTest, FindDoesNotReturnTheKeyboard) {
  PlayerSlots slots;
  slots.setKeyboard(pad(-2));

  EXPECT_EQ(slots.find(-2), nullptr);
  EXPECT_TRUE(slots.gamepads().empty());
}

TEST(PlayerSlotsTest, PromotingSwapsWithPlayerOne) {
  PlayerSlots slots;
  const auto a = pad(1);
  const auto b = pad(2);
  slots.addGamepad(a);
  slots.addGamepad(b);

  EXPECT_TRUE(slots.promoteToPlayerOne(b));

  EXPECT_EQ(b->getPlayerIndex(), 0);
  EXPECT_EQ(a->getPlayerIndex(), 1);
}

TEST(PlayerSlotsTest, PromotingPlayerOneChangesNothing) {
  PlayerSlots slots;
  const auto a = pad(1);
  slots.addGamepad(a);

  EXPECT_FALSE(slots.promoteToPlayerOne(a));
  EXPECT_EQ(a->getPlayerIndex(), 0);
}

TEST(PlayerSlotsTest, PromotingAGamepadWithNoSlotLeavesTheOldPlayerOneWithoutOneWhenAllAreTaken) {
  PlayerSlots slots;
  const auto first = pad(1);
  slots.addGamepad(first);
  fillRemainingSlots(slots, 2);
  const auto extra = pad(100);
  slots.addGamepad(extra);

  EXPECT_TRUE(slots.promoteToPlayerOne(extra));

  EXPECT_EQ(extra->getPlayerIndex(), 0);
  EXPECT_EQ(first->getPlayerIndex(), -1);
}

TEST(PlayerSlotsTest, MovingForwardShiftsTheSlotsBetweenBack) {
  PlayerSlots slots;
  const auto a = pad(1);
  const auto b = pad(2);
  const auto c = pad(3);
  slots.addGamepad(a);
  slots.addGamepad(b);
  slots.addGamepad(c);

  EXPECT_TRUE(slots.move(0, 2));

  EXPECT_EQ(slots.gamepadInSlot(0), b);
  EXPECT_EQ(slots.gamepadInSlot(1), c);
  EXPECT_EQ(slots.gamepadInSlot(2), a);
  EXPECT_EQ(a->getPlayerIndex(), 2);
}

TEST(PlayerSlotsTest, MovingBackwardShiftsTheSlotsBetweenForward) {
  PlayerSlots slots;
  const auto a = pad(1);
  const auto b = pad(2);
  const auto c = pad(3);
  slots.addGamepad(a);
  slots.addGamepad(b);
  slots.addGamepad(c);

  EXPECT_TRUE(slots.move(2, 0));

  EXPECT_EQ(slots.gamepadInSlot(0), c);
  EXPECT_EQ(slots.gamepadInSlot(1), a);
  EXPECT_EQ(slots.gamepadInSlot(2), b);
}

TEST(PlayerSlotsTest, MovingFromAnEmptyOrInvalidSlotDoesNothing) {
  PlayerSlots slots;
  const auto a = pad(1);
  slots.addGamepad(a);

  EXPECT_FALSE(slots.move(3, 0));
  EXPECT_FALSE(slots.move(0, 0));
  EXPECT_FALSE(slots.move(0, PlayerSlots::MAX_PLAYERS));
  EXPECT_FALSE(slots.move(-1, 0));
  EXPECT_EQ(a->getPlayerIndex(), 0);
}

TEST(PlayerSlotsTest, SwappingWithAnEmptySlotMovesTheGamepadThere) {
  PlayerSlots slots;
  const auto a = pad(1);
  slots.addGamepad(a);

  EXPECT_TRUE(slots.swap(0, 3));

  EXPECT_EQ(slots.gamepadInSlot(0), nullptr);
  EXPECT_EQ(slots.gamepadInSlot(3), a);
  EXPECT_EQ(a->getPlayerIndex(), 3);
}

TEST(PlayerSlotsTest, SwappingTwoEmptySlotsDoesNothing) {
  PlayerSlots slots;

  EXPECT_FALSE(slots.swap(2, 3));
  EXPECT_TRUE(slots.occupiedSlots().empty());
}

TEST(PlayerSlotsTest, ReorderingLeavesOutDevicesNotInTheOrder) {
  PlayerSlots slots;
  const auto a = pad(1);
  const auto b = pad(2);
  slots.addGamepad(a);
  slots.addGamepad(b);

  slots.reorder({{0, 1}});

  EXPECT_EQ(slots.gamepadInSlot(0), nullptr);
  EXPECT_EQ(slots.gamepadInSlot(1), a);
  EXPECT_EQ(a->getPlayerIndex(), 1);
  EXPECT_EQ(b->getPlayerIndex(), -1);
}

} // namespace
} // namespace firelight::input
