#include "fake_core.hpp"

#include <emulation/emulator_instance.hpp>
#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/gambatte_input_profile.hpp>
#include <firelight/platforms/platform_catalog.hpp>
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

TEST_F(EmulatorInstanceCoreTest, AGameTheCoreWontLoadLeavesTheInstanceStopped) {
  auto core = std::make_unique<FakeCore>();
  core->loads = false;
  EmulatorInstance instance(std::move(core), "game.z64", "hash", 4, 1, {}, {});

  EXPECT_FALSE(instance.initialize(nullptr));
  EXPECT_FALSE(instance.isInitialized());
}

TEST_F(EmulatorInstanceCoreTest, AFailedStartIsNotRetried) {
  auto core = std::make_unique<FakeCore>();
  core->loads = false;
  auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.z64", "hash", 4, 1, {}, {});
  instance.initialize(nullptr);

  instance.initialize(nullptr);

  EXPECT_EQ(fake.inits, 1);
}

class NoInput final : public controls::IControllerInput {
public:
  void poll() override {}
  [[nodiscard]] controls::ControllerFrame getFrame(int) const override { return {}; }
};

TEST_F(EmulatorInstanceCoreTest, TheCoreGetsTheInputAdapterBeforeItStarts) {
  controls::LayoutRegistry layouts{platforms::controllerTypes()};
  NoInput input;
  controls::FixedPortSetupSource ports{{}};
  auto adapter = std::make_unique<libretro::CoreInputAdapter>(libretro::gambatteInputProfile(), layouts, input, ports);
  const auto *expected = adapter.get();
  auto core = std::make_unique<FakeCore>();
  core->loads = false;
  auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.gb", "hash", 1, 1, {}, {}, std::move(adapter));

  instance.initialize(nullptr);

  EXPECT_EQ(fake.inputAdapter, expected);
  EXPECT_TRUE(fake.adapterBeforeInit);
}

} // namespace firelight::emulation
