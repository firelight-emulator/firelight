#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>

#include <algorithm>
#include <gtest/gtest.h>
#include <regex>
#include <set>
#include <string>
#include <vector>

using namespace firelight::platforms;

namespace {

const ControllerType *typeOn(const int platformId, const std::string &typeId) {
  const auto *platform = getPlatform(platformId);
  if (platform == nullptr) {
    return nullptr;
  }
  const auto it = std::ranges::find(platform->controllerTypes, ControllerTypeId{typeId}, &ControllerType::typeId);
  return it == platform->controllerTypes.end() ? nullptr : &*it;
}

std::vector<std::string> controlIds(const std::string &typeId) {
  std::vector<std::string> ids;
  if (const auto *type = findControllerType(ControllerTypeId{typeId})) {
    for (const auto &control : type->controls) {
      ids.push_back(control.id.value);
    }
  }
  return ids;
}

std::vector<std::pair<std::string, ControlKind>> controlsOf(const ControllerType &type) {
  std::vector<std::pair<std::string, ControlKind>> controls;
  for (const auto &control : type.controls) {
    controls.emplace_back(control.id.value, control.kind);
  }
  return controls;
}

} // namespace

TEST(ControllerTypeCatalogTest, EveryTypeAPlatformListsHasAnIdAndControls) {
  for (const auto &platform : listPlatforms()) {
    for (const auto &type : platform.controllerTypes) {
      EXPECT_FALSE(type.typeId.value.empty()) << platform.name << ": " << type.name;
      EXPECT_FALSE(type.controls.empty()) << platform.name << ": " << type.name;
      EXPECT_NE(findControllerType(type.typeId), nullptr) << platform.name << ": " << type.name;
    }
  }
}

TEST(ControllerTypeCatalogTest, IdsAreWellFormed) {
  const std::regex typeFormat("^[a-z0-9]+(\\.[a-z0-9_]+)*$");
  const std::regex controlFormat("^[a-z0-9_]+$");

  ASSERT_FALSE(controllerTypes().empty());
  for (const auto &type : controllerTypes()) {
    EXPECT_TRUE(std::regex_match(type.typeId.value, typeFormat)) << type.typeId.value;
    for (const auto &control : type.controls) {
      EXPECT_TRUE(std::regex_match(control.id.value, controlFormat)) << type.typeId.value << " " << control.id.value;
    }
  }
}

TEST(ControllerTypeCatalogTest, ControlIdsAndLabelsAreUniqueWithinAType) {
  for (const auto &type : controllerTypes()) {
    std::set<std::string> ids;
    std::set<std::string> labels;
    for (const auto &control : type.controls) {
      EXPECT_TRUE(ids.insert(control.id.value).second) << type.typeId.value << " " << control.id.value;
      EXPECT_TRUE(labels.insert(control.label).second) << type.typeId.value << " " << control.label;
    }
  }
}

TEST(ControllerTypeCatalogTest, ATypeIdMeansTheSameControlsOnEveryPlatform) {
  for (const auto &platform : listPlatforms()) {
    for (const auto &type : platform.controllerTypes) {
      const auto *shared = findControllerType(type.typeId);
      ASSERT_NE(shared, nullptr) << platform.name << ": " << type.name;
      EXPECT_EQ(controlsOf(type), controlsOf(*shared)) << platform.name << ": " << type.typeId.value;
    }
  }
}

TEST(ControllerTypeCatalogTest, EachTypeIsListedOnce) {
  std::set<std::string> seen;
  for (const auto &type : controllerTypes()) {
    EXPECT_TRUE(seen.insert(type.typeId.value).second) << type.typeId.value;
  }
}

TEST(ControllerTypeCatalogTest, AnUnknownTypeIdFindsNothing) {
  EXPECT_EQ(findControllerType(ControllerTypeId{"nes.nothing"}), nullptr);
  EXPECT_EQ(findControllerType(ControllerTypeId{}), nullptr);
}

TEST(ControllerTypeCatalogTest, RelatedPlatformsShareAPad) {
  for (const int id : {
           PLATFORM_ID_SEGA_GENESIS,
           // PLATFORM_ID_SEGA_32X, PLATFORM_ID_SEGA_CD
       }) {
    EXPECT_NE(typeOn(id, "md.pad6"), nullptr) << "platform " << id;
  }
  EXPECT_NE(typeOn(PLATFORM_ID_SUPERGRAFX, "pce.pad6"), nullptr);
  // EXPECT_NE(typeOn(PLATFORM_ID_PC_ENGINE_CD, "pce.pad6"), nullptr);
  // EXPECT_NE(typeOn(PLATFORM_ID_FAMICOM_DISK_SYSTEM, "nes.pad"), nullptr);
}

TEST(ControllerTypeCatalogTest, N64PadHasTheConsolesButtonsAndOneStick) {
  EXPECT_EQ(controlIds("n64.pad"),
            (std::vector<std::string>{"a", "b", "z", "l", "r", "start", "c_up", "c_down", "c_left", "c_right",
                                      "dpad_up", "dpad_down", "dpad_left", "dpad_right", "stick"}));

  const auto *pad = findControllerType(ControllerTypeId{"n64.pad"});
  ASSERT_NE(pad, nullptr);
  EXPECT_EQ(pad->controls.back().kind, ControlKind::Stick);
}

TEST(ControllerTypeCatalogTest, CoreExtrasAreNotControls) {
  EXPECT_EQ(controlIds("gba.pad"), (std::vector<std::string>{"a", "b", "l", "r", "start", "select", "dpad_up",
                                                             "dpad_down", "dpad_left", "dpad_right"}));
}

// TEST(ControllerTypeCatalogTest, PlayStationPadHasPlayStationButtons) {
//   EXPECT_EQ(controlIds("ps1.dualshock"),
//             (std::vector<std::string>{"cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3",
//                                       "start", "select", "dpad_up", "dpad_down", "dpad_left", "dpad_right",
//                                       "left_stick", "right_stick"}));
// }

TEST(ControllerTypeCatalogTest, LightGunsAimWithAPointer) {
  for (const auto *typeId : {"nes.zapper", "snes.super_scope", "sms.light_phaser", "md.menacer"}) {
    const auto *gun = findControllerType(ControllerTypeId{typeId});
    ASSERT_NE(gun, nullptr) << typeId;
    EXPECT_EQ(gun->controls.front().kind, ControlKind::Pointer) << typeId;
  }
}

TEST(ControllerTypeCatalogTest, MiceReportRelativeMotion) {
  for (const auto *typeId : {"snes.mouse", "md.mouse"}) {
    const auto *mouse = findControllerType(ControllerTypeId{typeId});
    ASSERT_NE(mouse, nullptr) << typeId;
    EXPECT_EQ(mouse->controls.front().kind, ControlKind::Relative) << typeId;
  }
}
