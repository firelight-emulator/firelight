#include "test_core_report.h"

#include <firelight/libretro/core.hpp>

#include <QLibrary>
#include <filesystem>
#include <gtest/gtest.h>
#include <set>

namespace {

using firelight::controls::Motor;

class FakeConfiguration final : public firelight::libretro::IConfigurationProvider {
public:
  void registerOption(Option) override {}
  [[nodiscard]] std::vector<Option> getOptions() const override { return {}; }
  bool anyOptionValueHasChanged() override { return false; }
  void setDefaultValue(const std::string &, const std::string &) override {}
  std::optional<std::string> getOptionValue(const std::string &key) override {
    return key == "test_option" ? std::optional<std::string>("on") : std::nullopt;
  }
  void setOptionVisibility(const std::string &, bool) override {}
};

class FakeAudio final : public IAudioDataReceiver {
public:
  size_t receive(const int16_t *, const size_t numFrames) override { return numFrames; }
  void initialize(double) override {}
};

class FakePad final : public firelight::libretro::IRetroPad {
public:
  bool isButtonPressed(int, int, const Input button) override { return held.contains(button); }
  int16_t getLeftStickXPosition(int, int) override { return 0; }
  int16_t getLeftStickYPosition(int, int) override { return 0; }
  int16_t getRightStickXPosition(int, int) override { return 0; }
  int16_t getRightStickYPosition(int, int) override { return 0; }
  void setStrongRumble(int, uint16_t) override {}
  void setWeakRumble(int, uint16_t) override {}

  std::set<Input> held;
};

class FakePads final : public firelight::libretro::IRetropadProvider {
public:
  std::shared_ptr<firelight::libretro::IRetroPad> getRetropadForPlayerIndex(const int player) override {
    return player == 0 ? pad : nullptr;
  }

  std::shared_ptr<FakePad> pad = std::make_shared<FakePad>();
};

struct Rumble {
  int port;
  Motor motor;
  uint16_t strength;
  bool operator==(const Rumble &) const = default;
};

class FakeFeedback final : public firelight::controls::IControllerFeedback {
public:
  void setRumble(const int port, const Motor motor, const uint16_t strength) override {
    sent.push_back({port, motor, strength});
  }
  void stopAllFeedback() override {}

  std::vector<Rumble> sent;
};

class CoreTest : public testing::Test {
protected:
  void SetUp() override {
    ASSERT_TRUE(m_testCore.load()) << m_testCore.errorString().toStdString();
    m_report = reinterpret_cast<const test_core_report *(*)()>(m_testCore.resolve("test_core_report"))();
    reinterpret_cast<void (*)()>(m_testCore.resolve("test_core_reset"))();
  }

  std::unique_ptr<libretro::Core> makeCore() {
    auto core = std::make_unique<libretro::Core>(firelight::libretro::CoreRunConfig{
        .platformId = 1,
        .corePath = TEST_CORE_PATH,
        .configProvider = std::make_shared<FakeConfiguration>(),
        .systemDirectory = "C:/firelight/system",
        .saveDirectory = "C:/firelight/saves/game",
    });
    core->setAudioReceiver(m_audio);
    core->setRetropadProvider(&m_pads);
    core->setControllerFeedback(&m_feedback);
    return core;
  }

  std::unique_ptr<libretro::Core> startedCore() {
    auto core = makeCore();
    core->init();
    core->loadGame(&m_game);
    return core;
  }

  QLibrary m_testCore{TEST_CORE_PATH};
  const test_core_report *m_report = nullptr;
  std::shared_ptr<FakeAudio> m_audio = std::make_shared<FakeAudio>();
  FakePads m_pads;
  FakeFeedback m_feedback;
  libretro::Game m_game{"C:/firelight/roms/Some Game.test", std::vector<unsigned char>(8, 0)};
};

} // namespace

TEST_F(CoreTest, InitStartsTheCore) {
  const auto core = makeCore();
  core->init();

  EXPECT_EQ(m_report->init_calls, 1);
}

TEST_F(CoreTest, ACoreThatWontLoadThrows) {
  EXPECT_ANY_THROW(libretro::Core(firelight::libretro::CoreRunConfig{.corePath = "C:/does/not/exist.dll"}));
}

TEST_F(CoreTest, TheCoreGetsTheSystemAndSaveDirectories) {
  const auto core = makeCore();
  core->init();

  EXPECT_STREQ(m_report->system_directory, "C:/firelight/system");
  EXPECT_STREQ(m_report->save_directory, "C:/firelight/saves/game");
}

TEST_F(CoreTest, CoreOptionsComeFromTheConfiguration) {
  const auto core = startedCore();
  core->run(0);

  EXPECT_STREQ(m_report->option_value, "on");
}

TEST_F(CoreTest, TheGameIsLoadedWithItsFullPath) {
  const auto core = startedCore();

  EXPECT_EQ(m_report->load_calls, 1);
  EXPECT_STREQ(m_report->game_path, "C:/firelight/roms/Some Game.test");
}

TEST_F(CoreTest, AGameWithNoDataIsLoadedByPathAlone) {
  const auto core = makeCore();
  core->init();
  libretro::Game game{"C:/firelight/roms/Big Game.test", {}};

  core->loadGame(&game);

  EXPECT_STREQ(m_report->game_path, "C:/firelight/roms/Big Game.test");
  EXPECT_EQ(m_report->game_had_data, 0);
}

TEST_F(CoreTest, TheCoresControllerChoicesAreKept) {
  const auto core = makeCore();
  core->init();

  const auto devices = core->getControllerDevices();

  ASSERT_EQ(devices.size(), 2u);
  ASSERT_EQ(devices[0].size(), 2u);
  EXPECT_EQ(devices[0][1].id, static_cast<unsigned>(RETRO_DEVICE_MOUSE));
  EXPECT_EQ(devices[0][1].description, "Mouse");
  EXPECT_EQ(devices[1][1].id, static_cast<unsigned>(RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0)));
}

TEST_F(CoreTest, PluggingADeviceIntoAPortTellsTheCore) {
  const auto core = startedCore();

  core->setControllerPortDevice(1, RETRO_DEVICE_MOUSE);

  EXPECT_EQ(m_report->port_device_calls, 1);
  EXPECT_EQ(m_report->last_port, 1u);
  EXPECT_EQ(m_report->last_device, static_cast<unsigned>(RETRO_DEVICE_MOUSE));
}

TEST_F(CoreTest, TheCoreReadsAHeldButton) {
  const auto core = startedCore();
  m_pads.pad->held.insert(firelight::libretro::IRetroPad::EastFace);

  core->run(0);

  EXPECT_EQ(m_report->polls, 1);
  EXPECT_EQ(m_report->joypad_a, 1);
}

TEST_F(CoreTest, TheCoresRumbleReachesTheFeedback) {
  const auto core = startedCore();

  core->run(0);

  EXPECT_EQ(m_feedback.sent, (std::vector<Rumble>{{0, Motor::Strong, 40000}}));
  EXPECT_EQ(m_report->rumble_answered, 1);
}

TEST_F(CoreTest, ASaveStateRoundTrips) {
  const auto core = startedCore();

  const auto state = core->serializeState();

  ASSERT_EQ(state.size(), static_cast<size_t>(TEST_CORE_STATE_SIZE));
  EXPECT_EQ(state[0], 1);
  EXPECT_EQ(state[15], 16);
  EXPECT_TRUE(core->deserializeState(state));
  EXPECT_EQ(m_report->unserialize_calls, 1);
}

TEST_F(CoreTest, AStateOfTheWrongSizeIsRefused) {
  const auto core = startedCore();

  EXPECT_FALSE(core->deserializeState(std::vector<uint8_t>(3, 0)));
  EXPECT_EQ(m_report->unserialize_calls, 0);
}

TEST_F(CoreTest, SaveRamCanBeWrittenAndRead) {
  const auto core = startedCore();

  core->writeMemoryData(libretro::SAVE_RAM, {1, 2, 3});
  const auto ram = core->getMemoryData(libretro::SAVE_RAM);

  ASSERT_EQ(ram.size(), static_cast<size_t>(TEST_CORE_SAVE_RAM_SIZE));
  EXPECT_EQ(ram[0], 1);
  EXPECT_EQ(ram[2], 3);
  EXPECT_EQ(ram[3], 0);
}

TEST_F(CoreTest, CheatsReachTheCore) {
  const auto core = startedCore();

  core->setCheat(2, true, "ABCD-1234");
  core->clearCheats();

  EXPECT_EQ(m_report->cheat_set_calls, 1);
  EXPECT_EQ(m_report->cheat_index, 2u);
  EXPECT_EQ(m_report->cheat_enabled, 1);
  EXPECT_STREQ(m_report->cheat_code, "ABCD-1234");
  EXPECT_EQ(m_report->cheat_reset_calls, 1);
}

TEST_F(CoreTest, DiscsCanBeSwapped) {
  const auto core = startedCore();
  EXPECT_EQ(core->getDiskCount(), static_cast<unsigned>(TEST_CORE_DISKS));
  EXPECT_EQ(core->getCurrentDiskIndex(), 0u);

  EXPECT_TRUE(core->setDiskIndex(2));

  EXPECT_EQ(core->getCurrentDiskIndex(), 2u);
  EXPECT_EQ(m_report->eject_calls, 2);
  EXPECT_EQ(m_report->disk_ejected, 0);
}

TEST_F(CoreTest, ADiscThatDoesntExistIsRefused) {
  const auto core = startedCore();

  EXPECT_FALSE(core->setDiskIndex(TEST_CORE_DISKS));
  EXPECT_EQ(core->getCurrentDiskIndex(), 0u);
}

TEST_F(CoreTest, KeysReachACoreThatAskedForThem) {
  const auto core = startedCore();
  ASSERT_TRUE(core->wantsKeyboard());

  core->sendKeyboardEvent(true, RETROK_a, 'a', 0);

  EXPECT_EQ(m_report->key_events, 1);
  EXPECT_EQ(m_report->last_key, static_cast<unsigned>(RETROK_a));
  EXPECT_EQ(m_report->last_key_down, 1);
}

TEST_F(CoreTest, DestroyingTheCoreUnloadsTheGameThenDeinitsOnce) {
  startedCore().reset();

  EXPECT_EQ(m_report->unload_calls, 1);
  EXPECT_EQ(m_report->deinit_calls, 1);
}
