#include "../../../src/gui/models/emulation_settings_model.hpp"
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::settings {

class EmulationSettingsModelTest : public testing::Test {
protected:
  static constexpr auto CONTENT_HASH = "abc123";
  static constexpr int PLATFORM_ID = 3;

  SqliteSettingsRepository m_repository{":memory:"};
  SettingsService m_settings{m_repository};
  SettingsService *m_previousInstance = nullptr;

  void SetUp() override {
    m_previousInstance = SettingsService::instance();
    SettingsService::setInstance(&m_settings);
  }

  void TearDown() override {
    SettingsService::setInstance(m_previousInstance);
  }

  // In the order QML binds them
  static void open(EmulationSettingsModel &model, const SettingsLevel level) {
    model.setContentHash(CONTENT_HASH);
    model.setPlatformId(PLATFORM_ID);
    model.setLevel(level);
  }

  static QVariant valueOf(const EmulationSettingsModel &model,
                          const QString &key) {
    const auto roles = model.roleNames();
    for (int i = 0; i < model.rowCount({}); ++i) {
      const auto index = model.index(i);
      if (model.data(index, roles.key("key")).toString() == key) {
        return model.data(index, roles.key("value"));
      }
    }
    return {};
  }
};

TEST_F(EmulationSettingsModelTest, GameTabShowsTheInheritedPlatformValue) {
  m_settings.setPlatformValue(PLATFORM_ID, "picture-mode", "stretch");

  EmulationSettingsModel model;
  open(model, Game);

  EXPECT_EQ("stretch", valueOf(model, "picture-mode").toString());
}

TEST_F(EmulationSettingsModelTest, ShowsTheIntegerScaleTheGameWillUseWhenNothingIsStored) {
  EmulationSettingsModel model;
  open(model, Game);

  EXPECT_EQ("1", valueOf(model, "integer-scale").toString());
}

TEST_F(EmulationSettingsModelTest, GameTabFollowsAPlatformChange) {
  EmulationSettingsModel model;
  open(model, Game);

  m_settings.setPlatformValue(PLATFORM_ID, "picture-mode", "stretch");

  EXPECT_EQ("stretch", valueOf(model, "picture-mode").toString());
}

TEST_F(EmulationSettingsModelTest, PlatformTabShowsThePlatformValue) {
  m_settings.setPlatformValue(PLATFORM_ID, "picture-mode", "stretch");
  m_settings.setGameValue(CONTENT_HASH, "picture-mode", "integer-scale");

  EmulationSettingsModel model;
  open(model, Platform);

  EXPECT_EQ("stretch", valueOf(model, "picture-mode").toString());
}

} // namespace firelight::settings
