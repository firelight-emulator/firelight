#include <firelight/input/key.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <gtest/gtest.h>

namespace firelight::input {

class ShortcutRegistryTest : public testing::Test {
protected:
  void SetUp() override { ShortcutRegistry::instance().clear(); }

  void TearDown() override { ShortcutRegistry::instance().clear(); }

  static ShortcutAction make(const char *id, const char *name, const char *category) {
    ShortcutAction action;
    action.id = id;
    action.displayName = name;
    action.category = category;
    return action;
  }
};

TEST_F(ShortcutRegistryTest, RegisterAndGet) {
  auto &registry = ShortcutRegistry::instance();
  registry.registerAction(make("save_state", "Create suspend point", "Suspend Points"));

  const auto *action = registry.getAction("save_state");
  ASSERT_NE(action, nullptr);
  EXPECT_EQ(action->displayName, "Create suspend point");
  EXPECT_EQ(registry.getAction("does_not_exist"), nullptr);
}

TEST_F(ShortcutRegistryTest, RegisterOverwritesById) {
  auto &registry = ShortcutRegistry::instance();
  registry.registerAction(make("ff", "Fast forward", "Speed"));
  registry.registerAction(make("ff", "Turbo", "Speed"));

  ASSERT_NE(registry.getAction("ff"), nullptr);
  EXPECT_EQ(registry.getAction("ff")->displayName, "Turbo");
  EXPECT_EQ(registry.listActions().size(), 1u);
}

TEST_F(ShortcutRegistryTest, ListAndClear) {
  auto &registry = ShortcutRegistry::instance();
  registry.registerAction(make("a", "A", "X"));
  registry.registerAction(make("b", "B", "X"));
  EXPECT_EQ(registry.listActions().size(), 2u);

  registry.clear();
  EXPECT_TRUE(registry.listActions().empty());
}

TEST_F(ShortcutRegistryTest, ParsesBareInputAndCombo) {
  const auto bare = parseInputSource("R3", DeviceType::Gamepad);
  ASSERT_TRUE(bare.has_value());
  EXPECT_EQ(bare->type, SourceType::Button);
  EXPECT_EQ(bare->code, GamepadInput::R3);
  EXPECT_TRUE(bare->modifiers.empty());

  const auto combo = parseInputSource("Select+RightTrigger", DeviceType::Gamepad);
  ASSERT_TRUE(combo.has_value());
  EXPECT_EQ(combo->code, GamepadInput::RightTrigger);
  ASSERT_EQ(combo->modifiers.size(), 1u);
  EXPECT_EQ(combo->modifiers[0], GamepadInput::Select);

  const auto key = parseInputSource("F1", DeviceType::Keyboard);
  ASSERT_TRUE(key.has_value());
  EXPECT_EQ(key->type, SourceType::Key);
  EXPECT_EQ(key->code, static_cast<int>(Key::F1));
}

TEST_F(ShortcutRegistryTest, RejectsNamesTheDeviceDoesNotHave) {
  EXPECT_FALSE(parseInputSource("F1", DeviceType::Gamepad).has_value());
  EXPECT_FALSE(parseInputSource("R3", DeviceType::Keyboard).has_value());
  EXPECT_FALSE(parseInputSource("Nonsense", DeviceType::Gamepad).has_value());
  EXPECT_FALSE(parseInputSource("", DeviceType::Gamepad).has_value());
  EXPECT_FALSE(parseInputSource("Nope+R3", DeviceType::Gamepad).has_value());
}

TEST_F(ShortcutRegistryTest, LoadsActionsAndDefaults) {
  auto &registry = ShortcutRegistry::instance();
  ASSERT_TRUE(registry.loadFromString(R"({
    "actions": [
      {"id": "fast_forward", "label": "Fast forward", "category": "Speed",
       "activation": "hold", "scope": "in-game"},
      {"id": "screenshot", "label": "Screenshot", "category": "System",
       "activation": "press", "scope": "always"}
    ],
    "defaults": {
      "gamepad": {"fast_forward": ["Select+RightTrigger", "Select+R3"]},
      "keyboard": {"screenshot": ["F12"]}
    }
  })"));

  const auto *action = registry.getAction("fast_forward");
  ASSERT_NE(action, nullptr);
  EXPECT_EQ(action->activation, ActivationType::Hold);
  EXPECT_EQ(action->scope, ScopeInGame);
  EXPECT_EQ(registry.getAction("screenshot")->scope, ScopeAlways);

  const auto &sources = registry.defaultsFor(DeviceType::Gamepad).at("fast_forward");
  ASSERT_EQ(sources.size(), 2u);
  EXPECT_EQ(sources[0].code, GamepadInput::RightTrigger);
  EXPECT_EQ(sources[1].code, GamepadInput::R3);

  EXPECT_FALSE(registry.defaultsFor(DeviceType::Gamepad).contains("screenshot"));
  EXPECT_TRUE(registry.defaultsFor(DeviceType::Keyboard).contains("screenshot"));
  EXPECT_TRUE(registry.validate().empty());
}

TEST_F(ShortcutRegistryTest, RefusesAFileItCannotHonor) {
  auto &registry = ShortcutRegistry::instance();
  EXPECT_FALSE(registry.loadFromString("not json"));
  EXPECT_FALSE(registry.loadFromString(R"({"actions": [{"id": "a", "activation": "wat"}]})"));
  EXPECT_FALSE(registry.loadFromString(R"({"actions": [{"id": "a", "scope": "wat"}]})"));
  EXPECT_FALSE(registry.loadFromString(R"({"actions": [{"label": "no id"}]})"));
  EXPECT_FALSE(registry.loadFromString(R"({
    "actions": [{"id": "a"}],
    "defaults": {"gamepad": {"a": ["F1"]}}
  })"));
}

TEST_F(ShortcutRegistryTest, ValidateReportsWhatWouldSilentlyNotFire) {
  auto &registry = ShortcutRegistry::instance();

  ASSERT_TRUE(registry.loadFromString(R"({
    "actions": [{"id": "real"}],
    "defaults": {"gamepad": {"typo": ["Select+R3"]}}
  })"));
  auto problems = registry.validate();
  ASSERT_EQ(problems.size(), 1u);
  EXPECT_NE(problems[0].find("typo"), std::string::npos);

  ASSERT_TRUE(registry.loadFromString(R"({
    "actions": [{"id": "real"}],
    "defaults": {"keyboard": {"real": ["Z"]}}
  })"));
  problems = registry.validate();
  ASSERT_EQ(problems.size(), 1u);
  EXPECT_NE(problems[0].find("gameplay"), std::string::npos);

  ASSERT_TRUE(registry.loadFromString(R"({"actions": [{"id": "real"}]})"));
  problems = registry.validate();
  ASSERT_EQ(problems.size(), 1u);
  EXPECT_NE(problems[0].find("no defaults"), std::string::npos);
}

TEST_F(ShortcutRegistryTest, ShippedCatalogIsGood) {
  auto &registry = ShortcutRegistry::instance();
  ASSERT_TRUE(registry.loadFromFile(FL_SHORTCUTS_FILE));

  const auto problems = registry.validate();
  for (const auto &problem : problems) {
    ADD_FAILURE() << "data/shortcuts.json: " << problem;
  }

  for (const auto device : {DeviceType::Gamepad, DeviceType::Keyboard}) {
    const auto &defaults = registry.defaultsFor(device);
    EXPECT_FALSE(defaults.empty()) << "a fresh install would have no working hotkeys";

    for (const auto &[id, sources] : defaults) {
      for (const auto &source : sources) {
        EXPECT_NE(source.code, GamepadInput::Home) << id << " binds Guide/Home, which Steam takes over";
      }
    }
  }
}

}
