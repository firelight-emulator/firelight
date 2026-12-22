#include "fake_core.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/saves/isave_manager.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <emulation/emulator_instance.hpp>
#include <gtest/gtest.h>
#include <map>
#include <tuple>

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

class FakeSaveManager final : public saves::ISaveManager {
public:
  [[nodiscard]] std::vector<saves::SavefileInfo> getSaveFileInfoList(const std::string &) const override { return {}; }

  std::future<bool> writeSaveData(const std::string &, int, const saves::Savefile &) override {
    return std::async(std::launch::deferred, [] { return true; });
  }

  [[nodiscard]] std::optional<saves::Savefile> readSaveData(const std::string &, int) const override { return {}; }

  void writeSuspendPoint(const std::string &contentHash, const int saveSlot, const int suspendPointSlot,
                         const SuspendPoint &suspendPoint) override {
    points[{contentHash, saveSlot, suspendPointSlot}] = suspendPoint;
  }

  std::optional<SuspendPoint> readSuspendPoint(const std::string &contentHash, const int saveSlot,
                                               const int suspendPointSlot) override {
    const auto point = points.find({contentHash, saveSlot, suspendPointSlot});
    return point == points.end() ? std::nullopt : std::optional(point->second);
  }

  void deleteSuspendPoint(const std::string &, int, int) override {}

  bool transferSaves(const std::string &, const std::string &) override { return false; }

  [[nodiscard]] std::string getSaveDirectory() const override { return {}; }

  [[nodiscard]] std::string getSharedCoreSaveDirectory() const override { return {}; }

  void setSaveDirectory(const std::string &) override {}

  std::map<std::tuple<std::string, int, int>, SuspendPoint> points;
};

class EmulatorCommandTest : public EmulatorInstanceCoreTest, ServiceAccessor {
protected:
  void SetUp() override {
    EmulatorInstanceCoreTest::SetUp();
    m_previousSaves = getSaveManager();
    setSaveManager(&m_saves);

    auto core = std::make_unique<FakeCore>();
    m_core = core.get();
    m_instance = std::make_unique<EmulatorInstance>(std::move(core), "game.gba", "hash", 3, 2, std::vector<uint8_t>{},
                                                    std::vector<uint8_t>{});
    m_instance->setThumbnailProvider([this] { return m_onScreen; });
    m_instance->setFrameRestorer([this](const Image &image) { m_onScreen = image; });
  }

  void TearDown() override {
    m_instance.reset();
    setSaveManager(m_previousSaves);
    EmulatorInstanceCoreTest::TearDown();
  }

  void playTo(const int frame) {
    m_core->frames = frame;
    m_onScreen = pictureOf(frame);
  }

  static Image pictureOf(const int frame) { return {.pngData = {static_cast<uint8_t>(frame)}}; }

  void run(const EmulatorCommand &command) {
    m_instance->submitCommand(command);
    m_instance->drainCommands();
  }

  FakeSaveManager m_saves;
  saves::ISaveManager *m_previousSaves = nullptr;
  Image m_onScreen;
  FakeCore *m_core = nullptr;
  std::unique_ptr<EmulatorInstance> m_instance;
};

TEST_F(EmulatorCommandTest, AResetWaitsUntilTheCommandsAreDrained) {
  playTo(5);

  m_instance->submitCommand({.type = EmulatorCommandType::ResetGame});
  EXPECT_EQ(m_core->frames, 5);

  m_instance->drainCommands();
  EXPECT_EQ(m_core->frames, 0);
}

TEST_F(EmulatorCommandTest, ACommandRunsOnlyOnce) {
  run({.type = EmulatorCommandType::ResetGame});
  playTo(5);

  m_instance->drainCommands();

  EXPECT_EQ(m_core->frames, 5);
}

TEST_F(EmulatorCommandTest, CommandsThatNeedTheScreenGoToTheSink) {
  std::vector<EmulatorCommandType> handedOn;
  m_instance->setCommandSink([&handedOn](const EmulatorCommand &command) { handedOn.push_back(command.type); });

  run({.type = EmulatorCommandType::WriteRewindPoint});
  run({.type = EmulatorCommandType::EmitRewindPoints});
  run({.type = EmulatorCommandType::SetPlaybackMultiplier, .playbackMultiplier = 2.0F});

  EXPECT_EQ(handedOn, (std::vector{EmulatorCommandType::EmitRewindPoints, EmulatorCommandType::SetPlaybackMultiplier}));
}

TEST_F(EmulatorCommandTest, ASuspendPointIsSavedUnderTheGameAndItsSaveSlot) {
  playTo(5);

  run({.type = EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = 4});

  const auto point = m_saves.readSuspendPoint("hash", 2, 4);
  ASSERT_TRUE(point.has_value());
  EXPECT_EQ(point->state, m_core->serializeState());
  EXPECT_EQ(point->image.pngData, pictureOf(5).pngData);
  EXPECT_EQ(point->saveSlot, 2);
  EXPECT_GT(point->timestamp, 0);
}

TEST_F(EmulatorCommandTest, LoadingASuspendPointBringsBackItsStateAndPicture) {
  playTo(5);
  run({.type = EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = 4});
  playTo(9);

  run({.type = EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = 4});

  EXPECT_EQ(m_core->frames, 5);
  EXPECT_EQ(m_onScreen.pngData, pictureOf(5).pngData);
}

TEST_F(EmulatorCommandTest, LoadingAnEmptySuspendPointChangesNothing) {
  playTo(9);

  run({.type = EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = 4});

  EXPECT_EQ(m_core->frames, 9);
  EXPECT_FALSE(m_instance->canUndoLoadSuspendPoint());
}

TEST_F(EmulatorCommandTest, UndoGoesBackToBeforeTheLoadOnce) {
  playTo(5);
  run({.type = EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = 4});
  playTo(9);
  run({.type = EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = 4});
  EXPECT_TRUE(m_instance->canUndoLoadSuspendPoint());

  run({.type = EmulatorCommandType::UndoLoadSuspendPoint});
  EXPECT_EQ(m_core->frames, 9);
  EXPECT_EQ(m_onScreen.pngData, pictureOf(9).pngData);
  EXPECT_FALSE(m_instance->canUndoLoadSuspendPoint());

  playTo(12);
  run({.type = EmulatorCommandType::UndoLoadSuspendPoint});
  EXPECT_EQ(m_core->frames, 12);
}

TEST_F(EmulatorCommandTest, RewindKeepsTheNewestTenPoints) {
  for (auto frame = 1; frame <= 12; ++frame) {
    playTo(frame);
    run({.type = EmulatorCommandType::WriteRewindPoint});
  }

  const auto points = m_instance->getRewindPointPictures();
  ASSERT_EQ(points.size(), EmulatorInstance::MAX_REWIND_POINTS);
  EXPECT_EQ(points.front().image.pngData, pictureOf(12).pngData);
  EXPECT_EQ(points.back().image.pngData, pictureOf(3).pngData);
}

TEST_F(EmulatorCommandTest, RewindPointsCountBackFromTheNewest) {
  for (const auto frame : {1, 2, 3}) {
    playTo(frame);
    run({.type = EmulatorCommandType::WriteRewindPoint});
  }
  playTo(20);

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 2});

  EXPECT_EQ(m_core->frames, 2);
  EXPECT_EQ(m_onScreen.pngData, pictureOf(2).pngData);
}

TEST_F(EmulatorCommandTest, ARewindPointThatIsNotThereChangesNothing) {
  playTo(5);
  run({.type = EmulatorCommandType::WriteRewindPoint});
  playTo(9);

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 0});
  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 2});

  EXPECT_EQ(m_core->frames, 9);
}

} // namespace firelight::emulation
