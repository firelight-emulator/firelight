#include <firelight/settings/setting_watcher.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace firelight::settings {

namespace {

// Two catalog keys, so a change on one can be shown not to reach a watcher on the other
auto CATALOG = R"JSON(
{
  "common": [
    {"key": "watched", "label": "Watched", "type": "boolean", "default": "false"},
    {"key": "other", "label": "Other", "type": "boolean", "default": "false"}
  ]
}
)JSON";
} // namespace

class SettingWatcherTest : public testing::Test {
protected:
  std::unique_ptr<SqliteSettingsRepository> m_repository;
  std::unique_ptr<SettingsService> m_service;
  std::vector<std::string> m_applied;

  void SetUp() override {
    ASSERT_TRUE(SettingsCatalog::instance().loadFromJson(CATALOG));
    m_repository = std::make_unique<SqliteSettingsRepository>(":memory:");
    m_service = std::make_unique<SettingsService>(*m_repository);
  }

  void TearDown() override {
    m_service.reset();
    m_repository.reset();
    SettingsCatalog::instance().loadFromJson("{}");
  }

  std::unique_ptr<SettingWatcher> watch(const std::string &key) {
    return std::make_unique<SettingWatcher>(*m_service, key,
                                            [this](const std::string &value) { m_applied.push_back(value); });
  }
};

//****************
// Construction
//****************

TEST_F(SettingWatcherTest, AppliesTheCatalogDefaultWhenNothingIsStored) {
  const auto watcher = watch("watched");

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false"}));
}

TEST_F(SettingWatcherTest, AppliesTheStoredValueWhenThereIsOne) {
  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));

  const auto watcher = watch("watched");

  EXPECT_EQ(m_applied, (std::vector<std::string>{"true"}));
}

TEST_F(SettingWatcherTest, AppliesASessionOverrideOverTheStoredValue) {
  ASSERT_TRUE(m_service->setGlobalValue("watched", "false"));
  m_service->setSessionOverride("watched", "true");

  const auto watcher = watch("watched");

  EXPECT_EQ(m_applied, (std::vector<std::string>{"true"}));
}

TEST_F(SettingWatcherTest, ThrowsForAKeyThatIsNotInTheCatalog) {
  EXPECT_THROW(watch("not-a-setting"), std::runtime_error);
  EXPECT_TRUE(m_applied.empty());
}

//****************
// Changes
//****************

TEST_F(SettingWatcherTest, AppliesAChangedValueOnce) {
  const auto watcher = watch("watched");

  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));
  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false", "true"}));

  ASSERT_TRUE(m_service->setGlobalValue("watched", "false"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false", "true", "false"}));
}

TEST_F(SettingWatcherTest, AChangeToAnotherKeyIsNotApplied) {
  const auto watcher = watch("watched");

  ASSERT_TRUE(m_service->setGlobalValue("other", "true"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false"}));
}

TEST_F(SettingWatcherTest, AChangeUnderASessionOverrideIsNotApplied) {
  m_service->setSessionOverride("watched", "true");
  const auto watcher = watch("watched");

  ASSERT_TRUE(m_service->setGlobalValue("watched", "false"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"true"}));
}

TEST_F(SettingWatcherTest, ACallbackThatWritesItsOwnKeyDoesNotLoop) {
  std::vector<std::string> seen;
  const SettingWatcher watcher(*m_service, "watched", [this, &seen](const std::string &value) {
    seen.push_back(value);
    m_service->setGlobalValue("watched", value);
  });

  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));

  EXPECT_EQ(seen, (std::vector<std::string>{"false", "true"}));
}

//****************
// Resets
//****************

TEST_F(SettingWatcherTest, AResetAppliesTheCatalogDefault) {
  const auto watcher = watch("watched");
  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));

  ASSERT_TRUE(m_service->resetGlobalValue("watched"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false", "true", "false"}));
}

TEST_F(SettingWatcherTest, AResetUnderASessionOverrideAppliesTheOverride) {
  ASSERT_TRUE(m_service->setGlobalValue("watched", "false"));
  m_service->setSessionOverride("watched", "true");
  const auto watcher = watch("watched");

  ASSERT_TRUE(m_service->resetGlobalValue("watched"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"true"}));
}

//****************
// StopsApplyingAfterDestroyed
//****************

TEST_F(SettingWatcherTest, StopsApplyingAfterDestroyed) {
  {
    const auto watcher = watch("watched");
  }

  ASSERT_TRUE(m_service->setGlobalValue("watched", "true"));

  EXPECT_EQ(m_applied, (std::vector<std::string>{"false"}));
}

} // namespace firelight::settings
