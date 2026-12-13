#include "fake_core.hpp"

#include <emulation/emulator_instance.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::emulation {

class EmulatorInstanceCoreTest : public testing::Test {
protected:
  void SetUp() override { settings::SettingsService::setInstance(&m_settings); }
  void TearDown() override { settings::SettingsService::setInstance(nullptr); }

  settings::SqliteSettingsRepository m_repository{":memory:"};
  settings::SettingsService m_settings{m_repository};
};

TEST_F(EmulatorInstanceCoreTest, ASaveStateComesFromTheCoreAndGoesBackToIt) {
  auto core = std::make_unique<FakeCore>();
  auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.gba", "hash", 3, 1, {}, {});
  fake.frames = 5;

  const auto state = instance.serializeState();
  fake.frames = 9;
  instance.deserializeState(state);

  EXPECT_EQ(fake.frames, 5);
}

} // namespace firelight::emulation
