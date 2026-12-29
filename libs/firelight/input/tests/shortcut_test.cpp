#include "test_gamepad.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/shortcut_engine.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <gtest/gtest.h>

namespace firelight::input {

namespace {
InputSource btn(const int code, std::vector<int> modifiers = {}) {
  InputSource source;
  source.type = SourceType::Button;
  source.code = code;
  source.modifiers = std::move(modifiers);
  return source;
}

void bind(GamepadProfile &profile, const ShortcutId &id, const std::vector<InputSource> &sources) {
  std::vector<Binding> bindings;
  for (const auto &source : sources) {
    bindings.push_back({.source = source});
  }
  profile.setBindings(ANY_CONTROLLER, shortcutTarget(id), bindings);
}

BindingSet bindingsOf(const IGamepad &pad) {
  return pad.getProfile() ? *pad.getProfile()->effectiveBindings(ANY_CONTROLLER) : BindingSet{};
}
}

class ShortcutTest : public testing::Test {
protected:
  void SetUp() override { ShortcutRegistry::instance().clear(); }

  void TearDown() override { ShortcutRegistry::instance().clear(); }

  static void addAction(const char *id, const ActivationType activation, const int scope) {
    ShortcutAction action;
    action.id = id;
    action.activation = activation;
    action.scope = scope;
    ShortcutRegistry::instance().registerAction(action);
  }

  static std::shared_ptr<GamepadProfile> makeProfile() {
    auto profile = std::make_shared<GamepadProfile>(1);
    return profile;
  }
};

TEST_F(ShortcutTest, PressFiresOnRisingEdgeOnly) {
  addAction("ss", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ss", {btn(GamepadInput::Select)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, false);

  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "ss");
  EXPECT_EQ(events[0].phase, ShortcutPhase::Started);
}

TEST_F(ShortcutTest, HoldFiresStartedAndEnded) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[0].phase, ShortcutPhase::Started);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
}

TEST_F(ShortcutTest, EveryPressFiresOnEveryDevice) {
  addAction("mute", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "mute", {btn(GamepadInput::Home)});

  TestGamepad padOne;
  TestGamepad padTwo;
  padOne.setProfile(profile);
  padTwo.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &padOne, bindingsOf(padOne), GamepadInput::Home, true);
  engine.onInput(0, &padOne, bindingsOf(padOne), GamepadInput::Home, false);
  engine.onInput(1, &padTwo, bindingsOf(padTwo), GamepadInput::Home, true);
  engine.onInput(1, &padTwo, bindingsOf(padTwo), GamepadInput::Home, false);
  engine.onInput(0, &padOne, bindingsOf(padOne), GamepadInput::Home, true);

  ASSERT_EQ(events.size(), 3u);
  EXPECT_EQ(events[0].playerIndex, 0);
  EXPECT_EQ(events[1].playerIndex, 1);
  EXPECT_EQ(events[2].playerIndex, 0);
  for (const auto &event : events) {
    EXPECT_EQ(event.phase, ShortcutPhase::Started);
  }
}

TEST_F(ShortcutTest, ComboWithholdsItsTriggerButABarePressStillReachesTheGame) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::EastFace, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::EastFace));
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, false);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  EXPECT_TRUE(pad.isSuppressed(GamepadInput::EastFace));

  EXPECT_FALSE(pad.isSuppressed(GamepadInput::Select));

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, false);
  EXPECT_TRUE(pad.isSuppressed(GamepadInput::EastFace));

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, false);
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::EastFace));
}

TEST_F(ShortcutTest, LeavingGameplayDropsEveryMask) {
  addAction("screenshot", ActivationType::Press, ScopeAlways);
  auto profile = makeProfile();
  bind(*profile, "screenshot", {btn(GamepadInput::WestFace, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::WestFace, true);
  ASSERT_TRUE(pad.isSuppressed(GamepadInput::WestFace));

  engine.setContext(ScopeInMenu);
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::WestFace));
}

TEST_F(ShortcutTest, ForgettingADeviceDropsItsMasks) {
  addAction("pause", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "pause", {btn(GamepadInput::SouthFace, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::SouthFace, true);
  ASSERT_TRUE(pad.isSuppressed(GamepadInput::SouthFace));

  engine.forgetDevice(&pad);
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::SouthFace));
}

TEST_F(ShortcutTest, HotkeysOffSilencesEverythingButTheWayBack) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  addAction(TOGGLE_HOTKEYS_ID, ActivationType::Press, ScopeAlways);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::EastFace)});
  bind(*profile, TOGGLE_HOTKEYS_ID, {btn(GamepadInput::Home)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  EXPECT_TRUE(engine.hotkeysEnabled(&pad));
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  EXPECT_EQ(events.size(), 1u);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, false);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Home, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Home, false);
  EXPECT_FALSE(engine.hotkeysEnabled(&pad));

  events.clear();
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  EXPECT_TRUE(events.empty());
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::EastFace));
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, false);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Home, true);
  EXPECT_TRUE(engine.hotkeysEnabled(&pad));
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Home, false);

  events.clear();
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  EXPECT_EQ(events.size(), 1u) << "hotkeys come back on";
}

TEST_F(ShortcutTest, HotkeysOffAppliesOnlyToTheDeviceThatDidIt) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::EastFace)});
  TestGamepad padOne;
  TestGamepad padTwo;
  padOne.setProfile(profile);
  padTwo.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.setHotkeysEnabled(&padOne, false);
  EXPECT_FALSE(engine.hotkeysEnabled(&padOne));
  EXPECT_TRUE(engine.hotkeysEnabled(&padTwo));

  engine.onInput(0, &padOne, bindingsOf(padOne), GamepadInput::EastFace, true);
  EXPECT_TRUE(events.empty());

  engine.onInput(1, &padTwo, bindingsOf(padTwo), GamepadInput::EastFace, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].playerIndex, 1);
}

TEST_F(ShortcutTest, TurningHotkeysOffHandsBackAnythingWithheld) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::EastFace, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::EastFace, true);
  ASSERT_TRUE(pad.isSuppressed(GamepadInput::EastFace));

  engine.setHotkeysEnabled(&pad, false);
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::EastFace));
}

TEST_F(ShortcutTest, ScopeGatesActivation) {
  addAction("menu_only", ActivationType::Press, ScopeInMenu);
  auto profile = makeProfile();
  bind(*profile, "menu_only", {btn(GamepadInput::WestFace)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::WestFace, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::WestFace, false);
  EXPECT_TRUE(events.empty());

  engine.setContext(ScopeInMenu);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::WestFace, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "menu_only");
}

TEST_F(ShortcutTest, ComboRequiresModifierHeld) {
  addAction("ff", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start, {GamepadInput::LeftTrigger})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  EXPECT_TRUE(events.empty());
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, false);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::LeftTrigger, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "ff");
}

TEST_F(ShortcutTest, AModifierPressedLastDoesNotFireTheCombo) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::RightBumper, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  EXPECT_TRUE(events.empty());
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::RightBumper));

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, false);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, true);
  EXPECT_EQ(events.size(), 1u);
}

TEST_F(ShortcutTest, AComboDoesNotAlsoFireItsTriggersOwnShortcut) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  addAction("load_state", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::RightBumper)});
  bind(*profile, "load_state", {btn(GamepadInput::RightBumper, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "load_state");

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, false);
  EXPECT_EQ(events.size(), 1u);

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, false);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, true);
  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1].id, "save_state");
}

TEST_F(ShortcutTest, AComboOutOfScopeDoesNotBlockItsTriggersOwnShortcut) {
  addAction("save_state", ActivationType::Press, ScopeInGame);
  addAction("load_state", ActivationType::Press, ScopeInMenu);
  auto profile = makeProfile();
  bind(*profile, "save_state", {btn(GamepadInput::RightBumper)});
  bind(*profile, "load_state", {btn(GamepadInput::RightBumper, {GamepadInput::Select})});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::RightBumper, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "save_state");
}

TEST_F(ShortcutTest, OnlyPlayerOneHotkeysLeavesOtherPlayersButtonsAlone) {
  addAction("pause", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "pause", {btn(GamepadInput::SouthFace)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  engine.setOnlyPlayerOneHotkeys(true);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::SouthFace, true);
  EXPECT_TRUE(events.empty());
  EXPECT_FALSE(pad.isSuppressed(GamepadInput::SouthFace));
  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::SouthFace, false);

  for (const auto player : {0, -1}) {
    events.clear();
    engine.onInput(player, &pad, bindingsOf(pad), GamepadInput::SouthFace, true);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_TRUE(pad.isSuppressed(GamepadInput::SouthFace));
    engine.onInput(player, &pad, bindingsOf(pad), GamepadInput::SouthFace, false);
  }
}

TEST_F(ShortcutTest, AHoldStillEndsAfterOnlyPlayerOneIsTurnedOn) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.setOnlyPlayerOneHotkeys(true);
  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
}

TEST_F(ShortcutTest, AlternateSourcesEitherFires) {
  addAction("ss", ActivationType::Press, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ss", {btn(GamepadInput::Select), btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].id, "ss");
}

TEST_F(ShortcutTest, HoldEndsEvenAfterScopeChange) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.setContext(ScopeInMenu);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[0].phase, ShortcutPhase::Started);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
}

TEST_F(ShortcutTest, ForgettingADeviceEndsItsActiveHolds) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.forgetDevice(&pad);
  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[0].phase, ShortcutPhase::Started);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
}

TEST_F(ShortcutTest, TurningHotkeysOffEndsActiveHolds) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.setHotkeysEnabled(&pad, false);
  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
  EXPECT_EQ(events[1].playerIndex, 1);
}

TEST_F(ShortcutTest, TheToggleHotkeysShortcutEndsActiveHolds) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  addAction(TOGGLE_HOTKEYS_ID, ActivationType::Press, ScopeAlways);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  bind(*profile, TOGGLE_HOTKEYS_ID, {btn(GamepadInput::Home)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Home, true);
  engine.onInput(1, &pad, bindingsOf(pad), GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 3u);
  EXPECT_EQ(events[2].id, "ff");
  EXPECT_EQ(events[2].phase, ShortcutPhase::Ended);
  EXPECT_EQ(events[2].playerIndex, 1);
}

TEST_F(ShortcutTest, AHeldShortcutEndsAfterItIsUnbound) {
  addAction("ff", ActivationType::Hold, ScopeInGame);
  auto profile = makeProfile();
  bind(*profile, "ff", {btn(GamepadInput::Start)});
  TestGamepad pad;
  pad.setProfile(profile);

  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Start, true);
  engine.onInput(0, &pad, {}, GamepadInput::Start, false);

  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1].phase, ShortcutPhase::Ended);
}

TEST_F(ShortcutTest, NullProfileIsSafe) {
  addAction("ss", ActivationType::Press, ScopeInGame);
  TestGamepad pad;
  ShortcutEngine engine;
  engine.setContext(ScopeInGame);
  std::vector<ShortcutEvent> events;
  const auto conn =
      EventDispatcher::instance().subscribe<ShortcutEvent>([&events](const ShortcutEvent &e) { events.push_back(e); });

  EXPECT_NO_THROW(engine.onInput(0, &pad, bindingsOf(pad), GamepadInput::Select, true));
  EXPECT_TRUE(events.empty());
}

}
