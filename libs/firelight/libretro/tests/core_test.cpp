#include "fake_controller_input.hpp"
#include "test_core_report.h"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/libretro/core.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <QLibrary>
#include <algorithm>
#include <array>
#include <filesystem>
#include <gtest/gtest.h>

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

class FakeMicrophone final : public firelight::libretro::IAudioInputProvider {
public:
  retro_microphone_t *openMicrophone(const retro_microphone_params_t *params) override {
    rate = params->rate;
    return handle();
  }

  void closeMicrophone(retro_microphone_t *microphone) override { closed = microphone == handle(); }

  bool getMicrophoneParameters(const retro_microphone_t *, retro_microphone_params_t *params) override {
    params->rate = rate;
    return true;
  }

  bool setMicrophoneState(retro_microphone_t *, const bool state) override {
    active = state;
    return true;
  }

  bool getMicrophoneState(const retro_microphone_t *) override { return active; }

  int readMicrophone(retro_microphone_t *, int16_t *samples, const size_t num_samples) override {
    std::fill_n(samples, num_samples, int16_t{7});
    return static_cast<int>(num_samples);
  }

  unsigned rate = 0;
  bool active = false;
  bool closed = false;

private:
  retro_microphone_t *handle() { return reinterpret_cast<retro_microphone_t *>(this); }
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
        .corePath = TEST_CORE_PATH,
        .configProvider = std::make_shared<FakeConfiguration>(),
        .systemDirectory = "C:/firelight/system",
        .saveDirectory = "C:/firelight/saves/game",
    });
    core->setAudioReceiver(m_audio);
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

TEST_F(CoreTest, TheMicrophoneOpensAtTheRateTheCoreAsksFor) {
  FakeMicrophone microphone;
  const auto core = makeCore();
  core->setAudioInputProvider(&microphone);
  core->init();
  core->loadGame(&m_game);
  core->run(0);

  EXPECT_EQ(m_report->microphone_opened, 1);
  EXPECT_EQ(microphone.rate, TEST_CORE_MICROPHONE_RATE);
  EXPECT_EQ(m_report->microphone_rate, TEST_CORE_MICROPHONE_RATE);
  EXPECT_TRUE(microphone.active);
  EXPECT_EQ(m_report->microphone_samples_read, 64);
  EXPECT_EQ(m_report->microphone_first_sample, 7);
}

TEST_F(CoreTest, TheMicrophoneIsClosedWithTheCore) {
  FakeMicrophone microphone;
  auto core = makeCore();
  core->setAudioInputProvider(&microphone);
  core->init();
  core->loadGame(&m_game);

  core.reset();

  EXPECT_TRUE(microphone.closed);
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

TEST_F(CoreTest, WithoutAnAdapterTheCoreReadsNothing) {
  const auto core = startedCore();

  core->run(0);

  EXPECT_EQ(m_report->joypad_a, 0);
  EXPECT_EQ(m_report->joypad_mask, 0);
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

TEST_F(CoreTest, AMemoryRegionWithNoAddressIsKept) {
  const auto core = makeCore();
  std::array<uint8_t, 4> ram{};
  std::array<uint8_t, 8> rom{};
  const std::array regions = {retro_memory_descriptor{.ptr = ram.data(), .start = 0x1000, .len = ram.size()},
                              retro_memory_descriptor{.ptr = nullptr, .start = 0x2000, .len = 16},
                              retro_memory_descriptor{.ptr = rom.data(), .start = 0x3000, .len = rom.size()}};
  retro_memory_map map{.descriptors = regions.data(), .num_descriptors = regions.size()};

  EXPECT_TRUE(core->handleEnvironmentCall(RETRO_ENVIRONMENT_SET_MEMORY_MAPS, &map));

  const auto *kept = core->getMemoryMap();
  ASSERT_EQ(kept->num_descriptors, regions.size());
  for (size_t i = 0; i < regions.size(); ++i) {
    EXPECT_EQ(kept->descriptors[i].ptr, regions[i].ptr) << i;
    EXPECT_EQ(kept->descriptors[i].start, regions[i].start) << i;
    EXPECT_EQ(kept->descriptors[i].len, regions[i].len) << i;
  }
}

TEST_F(CoreTest, ANewMemoryMapReplacesTheOldOne) {
  const auto core = makeCore();
  std::array<uint8_t, 4> oldRam{};
  std::array<uint8_t, 8> newRam{};
  const retro_memory_descriptor oldRegion{.ptr = oldRam.data(), .len = oldRam.size()};
  const retro_memory_descriptor newRegion{.ptr = newRam.data(), .len = newRam.size()};
  retro_memory_map oldMap{.descriptors = &oldRegion, .num_descriptors = 1};
  retro_memory_map newMap{.descriptors = &newRegion, .num_descriptors = 1};

  core->handleEnvironmentCall(RETRO_ENVIRONMENT_SET_MEMORY_MAPS, &oldMap);
  core->handleEnvironmentCall(RETRO_ENVIRONMENT_SET_MEMORY_MAPS, &newMap);

  ASSERT_EQ(core->getMemoryMap()->num_descriptors, 1);
  EXPECT_EQ(core->getMemoryMap()->descriptors[0].ptr, newRam.data());
  EXPECT_EQ(core->getMemoryMap()->descriptors[0].len, newRam.size());
}

TEST_F(CoreTest, DestroyingTheCoreUnloadsTheGameThenDeinitsOnce) {
  startedCore().reset();

  EXPECT_EQ(m_report->unload_calls, 1);
  EXPECT_EQ(m_report->deinit_calls, 1);
}

class CoreWithAdapterTest : public CoreTest {
protected:
  void SetUp() override {
    CoreTest::SetUp();
    m_input.plugIn(0, "gb.builtin");
  }

  std::unique_ptr<libretro::Core> startedCoreWithAdapter() {
    auto core = makeCore();
    core->setInputAdapter(&m_adapter);
    core->init();
    core->loadGame(&m_game);
    return core;
  }

  firelight::controls::LayoutRegistry m_layouts{firelight::platforms::controllerTypes()};
  firelight::libretro::FakeControllerInput m_input{m_layouts};
  firelight::controls::FixedPortSetupSource m_ports{{.ports = {{firelight::platforms::ControllerTypeId{"gb.builtin"}}}}};
  firelight::libretro::CoreInputAdapter m_adapter{firelight::libretro::gambatteInputProfile(), m_layouts, m_input,
                                                  m_ports};
};

TEST_F(CoreTest, WithoutAnAdapterTheCoreIsToldButtonMasksArentSupported) {
  const auto core = makeCore();
  core->init();

  EXPECT_EQ(m_report->bitmasks_supported, 0);
}

TEST_F(CoreWithAdapterTest, TheCoreIsToldButtonMasksAreSupported) {
  const auto core = startedCoreWithAdapter();

  EXPECT_EQ(m_report->bitmasks_supported, 1);
}

TEST_F(CoreWithAdapterTest, AHeldButtonInTheFrameReachesTheCore) {
  const auto core = startedCoreWithAdapter();
  m_input.hold(0, "a");

  core->run(0);

  EXPECT_EQ(m_report->joypad_a, 1);
  EXPECT_EQ(static_cast<uint16_t>(m_report->joypad_mask), 1u << RETRO_DEVICE_ID_JOYPAD_A);
}

TEST_F(CoreWithAdapterTest, ThePortSetupIsPluggedInOnTheFirstFrame) {
  const auto core = startedCoreWithAdapter();

  core->run(0);

  EXPECT_EQ(m_report->last_port, 0u);
  EXPECT_EQ(m_report->last_device, static_cast<unsigned>(RETRO_DEVICE_JOYPAD));
}

TEST_F(CoreWithAdapterTest, TwoPollsInOneFramePollTheInputOnce) {
  const auto core = startedCoreWithAdapter();

  core->run(0);

  EXPECT_EQ(m_report->polls, 2);
  EXPECT_EQ(m_input.polls, 1);
}

TEST_F(CoreWithAdapterTest, AnOptionTheInputProfilePinsWinsOverTheConfiguration) {
  auto profile = firelight::libretro::gambatteInputProfile();
  profile.pinnedOptions = {{"test_option", "pinned"}};
  firelight::libretro::CoreInputAdapter adapter{profile, m_layouts, m_input, m_ports};
  const auto core = makeCore();
  core->setInputAdapter(&adapter);
  core->init();
  core->loadGame(&m_game);

  core->run(0);

  EXPECT_STREQ(m_report->option_value, "pinned");
}
