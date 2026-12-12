#include <firelight/controls/layout.hpp>
#include <firelight/input/default_bindings.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <QtCore/qnamespace.h>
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

TEST(DefaultBindingsTest, EveryButtonAndStickHasADefault) {
  for (const auto &type : platforms::controllerTypes()) {
    for (const auto &control : type.controls) {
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

TEST(DefaultBindingsTest, KeyboardDefaultsGoThroughTheDefaultKeys) {
  const auto set = defaultBindings(platforms::ControllerTypeId{"n64.pad"}, DeviceType::Keyboard);

  const auto &a = set.at(BindTarget{platforms::ControlId{"a"}});
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a.front().source.type, SourceType::Key);
  EXPECT_EQ(a.front().source.code, Qt::Key_Z);

  const auto &left = set.at(BindTarget{platforms::ControlId{"stick"}, controls::Part::X, Sign::Negative});
  EXPECT_EQ(left.front().source.code, Qt::Key_J);
}

} // namespace firelight::input
