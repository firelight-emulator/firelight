#include "../../../src/gui/models/emulation_settings_model.hpp"

#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::settings {
namespace {

constexpr int kGba = 3;
constexpr int kGameBoy = 1;
constexpr int kNes = 5;
constexpr int kDs = 10;
const QString kHash = "abc123";

class EmulationSettingsModelTest : public testing::Test {
protected:
  SqliteSettingsRepository repo{":memory:"};
  SettingsService service{repo};
  SettingsService *previousService = nullptr;

  // The model takes the service instance when it's constructed
  void SetUp() override {
    previousService = SettingsService::instance();
    SettingsService::setInstance(&service);
  }

  void TearDown() override { SettingsService::setInstance(previousService); }

  static int role(const EmulationSettingsModel &m, const char *name) {
    const auto roles = m.roleNames();
    for (auto it = roles.begin(); it != roles.end(); ++it) {
      if (it.value() == name) {
        return it.key();
      }
    }
    ADD_FAILURE() << "no role " << name;
    return -1;
  }

  static QStringList keys(const EmulationSettingsModel &m) {
    QStringList out;
    for (int i = 0; i < m.rowCount({}); ++i) {
      out << m.data(m.index(i), role(m, "key")).toString();
    }
    return out;
  }

  static int row(const EmulationSettingsModel &m, const QString &key) { return keys(m).indexOf(key); }

  static QVariant get(const EmulationSettingsModel &m, const QString &key, const char *roleName) {
    return m.data(m.index(row(m, key)), role(m, roleName));
  }
};

TEST_F(EmulationSettingsModelTest, GbaRowsAreTheAppliedCommonKeysPlusWiredCoreSettings) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGba);

  const auto k = keys(m);
  EXPECT_EQ(k, (QStringList{"picture-mode", "integer-scale", "aspect-ratio", "gba-color-correction", "rewind-enabled"}))
      << k.join(", ").toStdString();

  EXPECT_EQ(get(m, "picture-mode", "section").toString(), "Video");
  EXPECT_EQ(get(m, "rewind-enabled", "section").toString(), "Emulation");
  EXPECT_EQ(get(m, "rewind-enabled", "type").toString(), "toggle");
  EXPECT_EQ(get(m, "integer-scale", "type").toString(), "combobox");
  EXPECT_FALSE(get(m, "picture-mode", "description").toString().isEmpty());
}

TEST_F(EmulationSettingsModelTest, SectionsAreContiguous) {
  for (const int platform : {kGameBoy, kGba, 2, 10, 7, kNes}) {
    EmulationSettingsModel m;
    m.setPlatformId(platform);
    QStringList seen;
    QString last;
    for (int i = 0; i < m.rowCount({}); ++i) {
      const auto section = m.data(m.index(i), role(m, "section")).toString();
      if (section != last) {
        EXPECT_FALSE(seen.contains(section)) << "platform " << platform << " splits " << section.toStdString();
        seen << section;
        last = section;
      }
    }
  }
}

TEST_F(EmulationSettingsModelTest, IntegerScaleOffersAutoAndDefaultsToIt) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGba);

  const auto options = get(m, "integer-scale", "options").value<QVector<QVariantHash>>();
  ASSERT_FALSE(options.isEmpty());
  EXPECT_EQ(options.front().value("label").toString(), "Auto");
  EXPECT_EQ(options.front().value("value").toString(), "0");
  EXPECT_EQ(get(m, "integer-scale", "value").toString(), "0");
}

TEST_F(EmulationSettingsModelTest, GameBoyShowsGambatteSettingsButNotThePaletteWidget) {
  EmulationSettingsModel m;
  m.setPlatformId(kGameBoy);
  const auto k = keys(m);
  EXPECT_TRUE(k.contains("gambatte_mix_frames"));
  EXPECT_TRUE(k.contains("gambatte_up_down_allowed"));
  EXPECT_FALSE(k.contains("gambatte_gb_internal_palette")) << "custom widget, no in-game delegate";
  EXPECT_FALSE(k.contains("gba-color-correction"));
}

TEST_F(EmulationSettingsModelTest, PlatformWithNoCatalogCoreSettingsGetsTheCommonRows) {
  EmulationSettingsModel m;
  m.setPlatformId(kNes);
  EXPECT_EQ(keys(m), (QStringList{"picture-mode", "integer-scale", "aspect-ratio", "rewind-enabled"}));
}

TEST_F(EmulationSettingsModelTest, MicrophoneRowsAreOnlyForCoresWithAMicrophone) {
  EmulationSettingsModel m;
  const QStringList microphoneKeys{"microphone-enabled", "microphone-gain", "microphone-button-mode"};

  m.setPlatformId(kDs);
  for (const auto &key : microphoneKeys) {
    EXPECT_TRUE(keys(m).contains(key)) << key.toStdString();
    EXPECT_EQ(get(m, key, "section").toString(), "Microphone");
  }

  m.setPlatformId(kGba);
  for (const auto &key : microphoneKeys) {
    EXPECT_FALSE(keys(m).contains(key)) << key.toStdString();
  }
}

TEST_F(EmulationSettingsModelTest, SlidersCarryTheirRangeAndStayInIt) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kDs);

  EXPECT_EQ(get(m, "microphone-gain", "type").toString(), "slider");
  EXPECT_EQ(get(m, "microphone-gain", "value").toDouble(), 100.0);
  EXPECT_EQ(get(m, "microphone-gain", "minValue").toDouble(), 0.0);
  EXPECT_EQ(get(m, "microphone-gain", "maxValue").toDouble(), 400.0);

  const auto gain = m.index(row(m, "microphone-gain"));
  ASSERT_TRUE(m.setData(gain, 250.0, role(m, "value")));
  EXPECT_EQ(service.getGameValue(kHash.toStdString(), "microphone-gain"), "250");

  ASSERT_TRUE(m.setData(gain, 900.0, role(m, "value")));
  EXPECT_EQ(service.getGameValue(kHash.toStdString(), "microphone-gain"), "400");
}

TEST_F(EmulationSettingsModelTest, GameLevelShowsInheritedValuesAndWritesTheGameTier) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGba);
  ASSERT_EQ(m.getLevel(), Game);

  EXPECT_EQ(get(m, "picture-mode", "value").toString(), "aspect-ratio-fill");
  EXPECT_FALSE(get(m, "picture-mode", "overridden").toBool());

  service.setPlatformValue(kGba, "picture-mode", "stretch");
  EXPECT_EQ(get(m, "picture-mode", "value").toString(), "stretch") << "platform change refreshes";
  EXPECT_FALSE(get(m, "picture-mode", "overridden").toBool());

  ASSERT_TRUE(m.setData(m.index(row(m, "picture-mode")), "integer-scale", role(m, "value")));
  EXPECT_EQ(service.getGameValue(kHash.toStdString(), "picture-mode"), "integer-scale");
  EXPECT_EQ(service.getPlatformValue(kGba, "picture-mode"), "stretch") << "platform tier untouched";
  EXPECT_EQ(get(m, "picture-mode", "value").toString(), "integer-scale");
  EXPECT_TRUE(get(m, "picture-mode", "overridden").toBool());

  ASSERT_TRUE(m.resetValue(row(m, "picture-mode")));
  EXPECT_FALSE(service.getGameValue(kHash.toStdString(), "picture-mode").has_value());
  EXPECT_EQ(get(m, "picture-mode", "value").toString(), "stretch") << "back to inheriting the platform";
  EXPECT_FALSE(get(m, "picture-mode", "overridden").toBool());
}

TEST_F(EmulationSettingsModelTest, PlatformLevelIgnoresTheGameTierAndWritesThePlatformTier) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGba);
  service.setGameValue(kHash.toStdString(), "aspect-ratio", "pixel-perfect");

  m.setLevel(Platform);
  EXPECT_EQ(get(m, "aspect-ratio", "value").toString(), "emulator-corrected");

  ASSERT_TRUE(m.setData(m.index(row(m, "rewind-enabled")), false, role(m, "value")));
  EXPECT_EQ(service.getPlatformValue(kGba, "rewind-enabled"), "false");
  EXPECT_FALSE(service.getGameValue(kHash.toStdString(), "rewind-enabled").has_value());
  EXPECT_FALSE(get(m, "rewind-enabled", "value").toBool());
}

TEST_F(EmulationSettingsModelTest, TogglesWriteTheCatalogsTrueAndFalseStrings) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGameBoy);

  EXPECT_FALSE(get(m, "gambatte_up_down_allowed", "value").toBool());
  ASSERT_TRUE(m.setData(m.index(row(m, "gambatte_up_down_allowed")), true, role(m, "value")));
  EXPECT_EQ(service.getGameValue(kHash.toStdString(), "gambatte_up_down_allowed"), "enabled");
  EXPECT_TRUE(get(m, "gambatte_up_down_allowed", "value").toBool());
}

TEST_F(EmulationSettingsModelTest, GlobalChangesAndResetsRefreshRows) {
  EmulationSettingsModel m;
  m.setContentHash(kHash);
  m.setPlatformId(kGba);

  service.setGlobalValue("integer-scale", "3");
  EXPECT_EQ(get(m, "integer-scale", "value").toString(), "3");
  service.resetGlobalValue("integer-scale");
  EXPECT_EQ(get(m, "integer-scale", "value").toString(), "0");
}

TEST_F(EmulationSettingsModelTest, GameLevelWithoutAContentHashRefusesWrites) {
  EmulationSettingsModel m;
  m.setPlatformId(kGba);
  EXPECT_FALSE(m.setData(m.index(row(m, "picture-mode")), "stretch", role(m, "value")));
  EXPECT_FALSE(m.resetValue(row(m, "picture-mode")));
}

TEST_F(EmulationSettingsModelTest, OnlyGameAndPlatformLevelsAreAccepted) {
  EmulationSettingsModel m;
  m.setLevel(Global);
  EXPECT_EQ(m.getLevel(), Game);
  m.setLevel(Platform);
  EXPECT_EQ(m.getLevel(), Platform);
}

} // namespace

} // namespace firelight::settings
