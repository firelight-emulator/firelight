#include <firelight/controls/layout.hpp>
#include <firelight/input/default_bindings.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <algorithm>
#include <gtest/gtest.h>

namespace firelight::input {

namespace {
const platforms::Control *findControl(const platforms::ControllerType &type, const platforms::ControlId &id) {
  const auto it = std::ranges::find(type.controls, id, &platforms::Control::id);
  return it == type.controls.end() ? nullptr : &*it;
}

bool hasDefault(const platforms::ControllerType &type, const BindTarget &target) {
  return std::ranges::any_of(defaultPadBindings(type.typeId),
                             [&](const DefaultBinding &binding) { return binding.target == target; });
}
} // namespace

TEST(DefaultBindingsTest, EveryDefaultTargetsARealPartOfItsType) {
  for (const auto &type : platforms::controllerTypes()) {
    const controls::ControllerLayout layout(type);
    for (const auto &[target, input] : defaultPadBindings(type.typeId)) {
      const auto control = findControl(type, target.control);
      ASSERT_NE(control, nullptr) << type.typeId.value << " has no control " << target.control.value;
      EXPECT_TRUE(layout.indexOf(target.control, target.part).has_value())
          << type.typeId.value << "." << target.control.value << " has no such part";
      if (control->kind == platforms::ControlKind::Button) {
        EXPECT_EQ(target.sign, Sign::Positive) << type.typeId.value << "." << target.control.value;
      }
    }
  }
}

TEST(DefaultBindingsTest, TheDsScreenLayoutButtonStartsUnmapped) {
  const auto *ds = platforms::findControllerType({"nds.pad"});
  ASSERT_NE(ds, nullptr);
  ASSERT_NE(findControl(*ds, {"next_screen_layout"}), nullptr);

  for (const auto device : {DeviceType::Gamepad, DeviceType::Keyboard}) {
    EXPECT_FALSE(defaultBindings(ds->typeId, device).contains(BindTarget{{"next_screen_layout"}}));
  }
}

TEST(DefaultBindingsTest, EveryOtherButtonAndStickHasADefault) {
  for (const auto &type : platforms::controllerTypes()) {
    for (const auto &control : type.controls) {
      if (type.typeId.value == "nds.pad" && control.id.value == "next_screen_layout") {
        continue;
      }

      if (control.kind == platforms::ControlKind::Button) {
        EXPECT_TRUE(hasDefault(type, {control.id})) << type.typeId.value << "." << control.id.value;
      }

      if (control.kind == platforms::ControlKind::Stick) {
        for (const auto part : {controls::Part::X, controls::Part::Y}) {
          for (const auto sign : {Sign::Negative, Sign::Positive}) {
            EXPECT_TRUE(hasDefault(type, {control.id, part, sign})) << type.typeId.value << "." << control.id.value;
          }
        }
      }
    }
  }
}

TEST(DefaultBindingsTest, NoTargetIsListedTwice) {
  for (const auto &type : platforms::controllerTypes()) {
    std::vector<BindTarget> seen;
    for (const auto &[target, input] : defaultPadBindings(type.typeId)) {
      EXPECT_EQ(std::ranges::count(seen, target), 0) << type.typeId.value << "." << target.control.value;
      seen.push_back(target);
    }
  }
}

TEST(DefaultBindingsTest, AnUnknownTypeHasNoDefaults) {
  EXPECT_TRUE(defaultPadBindings(platforms::ControllerTypeId{"made.up"}).empty());
  EXPECT_TRUE(defaultBindings(platforms::ControllerTypeId{"made.up"}, DeviceType::Gamepad).empty());
}

TEST(DefaultBindingsTest, PadDefaultsAreThePadButtons) {
  const auto set = defaultBindings(platforms::ControllerTypeId{"n64.pad"}, DeviceType::Gamepad);

  const auto &a = set.at(BindTarget{platforms::ControlId{"a"}});
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a.front().source.type, SourceType::Button);
  EXPECT_EQ(a.front().source.code, SouthFace);

  const auto &up = set.at(BindTarget{platforms::ControlId{"stick"}, controls::Part::Y, Sign::Negative});
  EXPECT_EQ(up.front().source.code, LeftStickUp);
}

TEST(DefaultBindingsTest, TheWonderSwanPadIsTheRetroPadTheCoreExpects) {
  const auto set = defaultBindings(platforms::ControllerTypeId{"ws.pad"}, DeviceType::Gamepad);

  EXPECT_EQ(set.at(BindTarget{platforms::ControlId{"y4"}}).front().source.code, LeftBumper);
  EXPECT_EQ(set.at(BindTarget{platforms::ControlId{"y2"}}).front().source.code, RightBumper);
  EXPECT_EQ(set.at(BindTarget{platforms::ControlId{"vertical_x1"}}).front().source.code, WestFace);
  EXPECT_EQ(set.at(BindTarget{platforms::ControlId{"rotate"}}).front().source.code, Select);
}

TEST(DefaultBindingsTest, KeyboardDefaultsGoThroughTheDefaultKeys) {
  const auto set = defaultBindings(platforms::ControllerTypeId{"n64.pad"}, DeviceType::Keyboard);

  const auto &a = set.at(BindTarget{platforms::ControlId{"a"}});
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a.front().source.type, SourceType::Key);
  EXPECT_EQ(a.front().source.code, static_cast<int>(Key::Z));

  const auto &left = set.at(BindTarget{platforms::ControlId{"stick"}, controls::Part::X, Sign::Negative});
  EXPECT_EQ(left.front().source.code, static_cast<int>(Key::J));
}

namespace {
bool hasSource(const BindingSet &set, const BindTarget &target, const InputSource &source) {
  const auto it = set.find(target);
  return it != set.end() &&
         std::ranges::any_of(it->second, [&](const Binding &binding) { return binding.source == source; });
}

const InputSource LEFT_CLICK{.type = SourceType::MouseButton, .code = 0};
} // namespace

TEST(DefaultBindingsTest, EveryPointerAndMouseMotionFollowsTheMouse) {
  for (const auto device : {DeviceType::Gamepad, DeviceType::Keyboard}) {
    for (const auto &type : platforms::controllerTypes()) {
      const auto set = defaultBindings(type.typeId, device);
      for (const auto &control : type.controls) {
        if (control.kind == platforms::ControlKind::Pointer) {
          EXPECT_TRUE(hasSource(set, {control.id}, {.type = SourceType::Pointer}))
              << type.typeId.value << "." << control.id.value;
        }
        if (control.kind == platforms::ControlKind::Relative) {
          EXPECT_TRUE(hasSource(set, {control.id}, {.type = SourceType::MouseMotion}))
              << type.typeId.value << "." << control.id.value;
        }
      }
    }
  }
}

TEST(DefaultBindingsTest, LeftClickFiresGunsAndTouchesTheScreen) {
  const std::vector<std::pair<std::string, std::string>> shots = {{"nes.zapper", "trigger"},
                                                                  {"snes.super_scope", "fire"},
                                                                  {"sms.light_phaser", "trigger"},
                                                                  {"md.menacer", "trigger"},
                                                                  {"nds.pad", "touch"}};
  for (const auto &[type, control] : shots) {
    const auto set = defaultBindings(platforms::ControllerTypeId{type}, DeviceType::Gamepad);
    EXPECT_TRUE(hasSource(set, {platforms::ControlId{control}}, LEFT_CLICK)) << type << "." << control;
  }
}

TEST(DefaultBindingsTest, MiceUseTheMatchingMouseButtons) {
  for (const auto type : {"snes.mouse", "md.mouse"}) {
    const auto set = defaultBindings(platforms::ControllerTypeId{type}, DeviceType::Keyboard);
    EXPECT_TRUE(hasSource(set, {platforms::ControlId{"left"}}, LEFT_CLICK)) << type;
    EXPECT_TRUE(hasSource(set, {platforms::ControlId{"right"}}, {.type = SourceType::MouseButton, .code = 1}))
        << type;
  }
  const auto megaDrive = defaultBindings(platforms::ControllerTypeId{"md.mouse"}, DeviceType::Gamepad);
  EXPECT_TRUE(hasSource(megaDrive, {platforms::ControlId{"middle"}}, {.type = SourceType::MouseButton, .code = 2}));
}

TEST(DefaultBindingsTest, PadsStillFireWithTheirButtons) {
  const auto set = defaultBindings(platforms::ControllerTypeId{"nes.zapper"}, DeviceType::Gamepad);

  EXPECT_TRUE(hasSource(set, {platforms::ControlId{"trigger"}}, {.type = SourceType::Button, .code = SouthFace}));
}

} // namespace firelight::input

