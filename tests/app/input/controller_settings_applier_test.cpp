#include "../../../libs/firelight/input/tests/test_gamepad.hpp"

#include <firelight/controls/layout.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <emulation/emulation_service.hpp>
#include <gtest/gtest.h>
#include <input/controller_settings_applier.hpp>
#include <stdexcept>
#include <vector>

namespace firelight::input {
namespace {

using emulation::EmulationStartedEvent;
using emulation::EmulationStoppedEvent;
using Scales = std::vector<int>;

constexpr auto KEY = "rumble-strength";
constexpr auto GAME = "game-hash";
constexpr auto OTHER_GAME = "other-game-hash";

class ControllerSettingsApplierTest : public testing::Test {
protected:
  void TearDown() override {
    ASSERT_TRUE(settings::SettingsCatalog::instance().loadFromDirectory(FL_SETTINGS_CATALOG_DIR));
  }

  /// Pads with the same vendor share a profile
  std::shared_ptr<TestGamepad> addPad(const int instanceId, const int vendorId) {
    auto pad = std::make_shared<TestGamepad>(instanceId, vendorId);
    m_input.addGamepad(pad);
    return pad;
  }

  static int profileOf(const std::shared_ptr<TestGamepad> &pad) { return pad->getProfile()->getId(); }

  void startGame(const std::string &hash) {
    EventDispatcher::instance().publish(EmulationStartedEvent{.contentHash = hash, .saveSlotNumber = 0});
  }

  void stopGame() { EventDispatcher::instance().publish(EmulationStoppedEvent{}); }

  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::SessionPortSetupSource m_ports;
  InputServiceImpl m_input{m_layouts, m_ports, m_repo};

  settings::SqliteSettingsRepository m_settingsRepo{":memory:"};
  settings::SettingsService m_settings{m_settingsRepo};
};

TEST_F(ControllerSettingsApplierTest, EachConnectedPadGetsItsProfilesStrengthOnce) {
  const auto pad = addPad(1, 10);
  const auto sibling = addPad(2, 10);
  const auto other = addPad(3, 20);
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "40"));

  const ControllerSettingsApplier applier(m_input, m_settings);

  EXPECT_EQ(pad->rumbleScalesSent(), Scales{40});
  EXPECT_EQ(sibling->rumbleScalesSent(), Scales{40});
  EXPECT_EQ(other->rumbleScalesSent(), Scales{100});
}

TEST_F(ControllerSettingsApplierTest, TheStrengthIsKeptBetweenZeroAndAHundredAndAnythingElseIsFull) {
  const auto tooHigh = addPad(1, 1);
  const auto tooLow = addPad(2, 2);
  const auto word = addPad(3, 3);
  const auto empty = addPad(4, 4);
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(tooHigh), KEY, "150"));
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(tooLow), KEY, "-20"));
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(word), KEY, "loud"));
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(empty), KEY, ""));

  const ControllerSettingsApplier applier(m_input, m_settings);

  EXPECT_EQ(tooHigh->rumbleScalesSent(), Scales{100});
  EXPECT_EQ(tooLow->rumbleScalesSent(), Scales{0});
  EXPECT_EQ(word->rumbleScalesSent(), Scales{100});
  EXPECT_EQ(empty->rumbleScalesSent(), Scales{100});
}

TEST_F(ControllerSettingsApplierTest, AChangeOrResetIsAppliedAndAnUnchangedValueIsNotSentAgain) {
  const auto pad = addPad(1, 10);
  const auto other = addPad(2, 20);
  const ControllerSettingsApplier applier(m_input, m_settings);

  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "60"));
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "60"));
  ASSERT_TRUE(m_settings.setControllerValue(GAME, profileOf(pad), KEY, "10"));
  ASSERT_TRUE(m_settings.resetControllerValue({}, profileOf(pad), KEY));

  EXPECT_EQ(pad->rumbleScalesSent(), (Scales{100, 60, 100}));
  EXPECT_EQ(other->rumbleScalesSent(), Scales{100});
}

TEST_F(ControllerSettingsApplierTest, APlayingGamesOwnStrengthIsUsedUntilItStops) {
  const auto pad = addPad(1, 10);
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "40"));
  ASSERT_TRUE(m_settings.setControllerValue(GAME, profileOf(pad), KEY, "70"));
  const ControllerSettingsApplier applier(m_input, m_settings);

  startGame(GAME);
  ASSERT_TRUE(m_settings.setControllerValue(OTHER_GAME, profileOf(pad), KEY, "10"));
  ASSERT_TRUE(m_settings.setControllerValue(GAME, profileOf(pad), KEY, "85"));
  stopGame();

  EXPECT_EQ(pad->rumbleScalesSent(), (Scales{40, 70, 85, 40}));
}

TEST_F(ControllerSettingsApplierTest, ANewlyConnectedPadGetsItsStrength) {
  const auto pad = addPad(1, 10);
  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "40"));
  const ControllerSettingsApplier applier(m_input, m_settings);

  const auto sibling = addPad(2, 10);
  const auto other = addPad(3, 20);

  EXPECT_EQ(sibling->getLastRumbleScale(), 40);
  EXPECT_EQ(other->getLastRumbleScale(), 100);
}

TEST_F(ControllerSettingsApplierTest, APadWithoutAProfileIsSkipped) {
  const auto pad = addPad(1, 10);
  pad->setProfile(nullptr);

  const ControllerSettingsApplier applier(m_input, m_settings);

  EXPECT_TRUE(pad->rumbleScalesSent().empty());
}

TEST_F(ControllerSettingsApplierTest, ItWontStartWithoutTheSettingInTheCatalog) {
  ASSERT_TRUE(settings::SettingsCatalog::instance().loadFromJson(
      R"({"app": [{"key": "rumble-strength", "label": "Rumble", "type": "slider", "default": "100"}]})"));

  EXPECT_THROW({ const ControllerSettingsApplier applier(m_input, m_settings); }, std::runtime_error);
}

TEST_F(ControllerSettingsApplierTest, NothingIsAppliedOnceItsGone) {
  const auto pad = addPad(1, 10);
  {
    const ControllerSettingsApplier applier(m_input, m_settings);
  }

  ASSERT_TRUE(m_settings.setControllerValue({}, profileOf(pad), KEY, "40"));
  startGame(GAME);
  stopGame();

  EXPECT_EQ(pad->rumbleScalesSent(), Scales{100});
}

} // namespace
} // namespace firelight::input
