#include <firelight/controls/layout.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>

using namespace firelight::controls;
using firelight::platforms::ControlId;
using firelight::platforms::ControlKind;
using firelight::platforms::ControllerType;
using firelight::platforms::ControllerTypeId;

namespace {

ControllerType testType() {
  ControllerType type;
  type.typeId = {"test.pad"};
  type.controls = {{{"a"}, "A", ControlKind::Button},
                   {{"stick"}, "Stick", ControlKind::Stick},
                   {{"aim"}, "Aim", ControlKind::Pointer},
                   {{"motion"}, "Motion", ControlKind::Relative},
                   {{"knob"}, "Knob", ControlKind::Axis}};
  return type;
}

} // namespace

TEST(ControllerLayoutTest, EachKindTakesASlotPerPartInDeclarationOrder) {
  const ControllerLayout layout(testType());

  const std::vector<std::pair<std::string, Part>> expected = {
      {"a", Part::Value},      {"stick", Part::X},  {"stick", Part::Y},  {"aim", Part::X},     {"aim", Part::Y},
      {"aim", Part::OnScreen}, {"motion", Part::X}, {"motion", Part::Y}, {"knob", Part::Value}};

  std::vector<std::pair<std::string, Part>> actual;
  for (std::size_t i = 0; i < layout.size(); ++i) {
    actual.emplace_back(layout.valueAt(i).control.value, layout.valueAt(i).part);
  }
  EXPECT_EQ(actual, expected);
  EXPECT_EQ(layout.type(), ControllerTypeId{"test.pad"});
}

TEST(ControllerLayoutTest, EachValueCarriesItsControlsKind) {
  const ControllerLayout layout(testType());

  EXPECT_EQ(layout.valueAt(0).kind, ControlKind::Button);
  EXPECT_EQ(layout.valueAt(*layout.indexOf(ControlId{"stick"}, Part::Y)).kind, ControlKind::Stick);
  EXPECT_EQ(layout.valueAt(*layout.indexOf(ControlId{"aim"}, Part::OnScreen)).kind, ControlKind::Pointer);
  EXPECT_EQ(layout.valueAt(*layout.indexOf(ControlId{"motion"}, Part::X)).kind, ControlKind::Relative);
  EXPECT_EQ(layout.valueAt(*layout.indexOf(ControlId{"knob"})).kind, ControlKind::Axis);
}

TEST(ControllerLayoutTest, IndexOfFindsAControlsPart) {
  const ControllerLayout layout(testType());

  EXPECT_EQ(layout.indexOf(ControlId{"a"}), 0);
  EXPECT_EQ(layout.indexOf(ControlId{"stick"}, Part::Y), 2);
  EXPECT_EQ(layout.indexOf(ControlId{"aim"}, Part::OnScreen), 5);
}

TEST(ControllerLayoutTest, IndexOfAnUnknownControlOrPartIsEmpty) {
  const ControllerLayout layout(testType());

  EXPECT_FALSE(layout.indexOf(ControlId{"nothing"}).has_value());
  EXPECT_FALSE(layout.indexOf(ControlId{"stick"}).has_value()) << "a stick has no single value";
}

TEST(LayoutRegistryTest, HasALayoutForEveryControllerTypeInTheCatalog) {
  const auto types = firelight::platforms::controllerTypes();
  const LayoutRegistry layouts(types);

  ASSERT_FALSE(types.empty());
  for (const auto &type : types) {
    const auto *layout = layouts.find(type.typeId);
    ASSERT_NE(layout, nullptr) << type.typeId.value;
    EXPECT_EQ(layout->type(), type.typeId);
    EXPECT_GT(layout->size(), 0u) << type.typeId.value;
  }
}

TEST(LayoutRegistryTest, AnUnknownTypeHasNoLayout) {
  const LayoutRegistry layouts(firelight::platforms::controllerTypes());

  EXPECT_EQ(layouts.find(ControllerTypeId{"n64.nothing"}), nullptr);
}
