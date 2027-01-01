#include "../achievements/fake_achievement_service.hpp"
#include "fake_core.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/saves/isave_manager.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <emulation/core_memory.hpp>
#include <emulation/emulation_service.hpp>
#include <emulation/emulator_instance.hpp>
#include <firelight/achievements/events.hpp>
#include <algorithm>
#include <atomic>
#include <future>
#include <thread>
#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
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
  int failures = 0;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
      [&failures](const GameLoadFailedEvent &) { ++failures; });
  auto core = std::make_unique<FakeCore>();
  core->loads = false;
  auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.z64", "hash", 4, 1, {}, {});
  instance.initialize(nullptr);

  instance.initialize(nullptr);

  EXPECT_EQ(fake.inits, 1);
  EXPECT_EQ(failures, 1);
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
    ++saves;
    return std::async(std::launch::async, [this, allowed = saveAllowed] {
      mostSavesAtOnce = std::max(mostSavesAtOnce.load(), ++savesRunning);
      allowed.wait();
      --savesRunning;
      ++savesFinished;
      return true;
    });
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

  void holdSaves() { saveAllowed = m_release.get_future().share(); }
  void releaseSaves() { m_release.set_value(); }

  std::map<std::tuple<std::string, int, int>, SuspendPoint> points;
  std::shared_future<void> saveAllowed = std::async(std::launch::deferred, [] {}).share();
  int saves = 0;
  std::atomic<int> savesRunning = 0;
  std::atomic<int> mostSavesAtOnce = 0;
  std::atomic<int> savesFinished = 0;

private:
  std::promise<void> m_release;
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
    m_instance->setThumbnailProvider(
        [this] { return std::async(std::launch::deferred, [image = m_onScreen] { return image; }).share(); });
    m_instance->setFrameRestorer([this](const Image &image) { m_onScreen = image; });
  }

  void TearDown() override {
    m_instance.reset();
    setSaveManager(m_previousSaves);
    EmulatorInstanceCoreTest::TearDown();
  }

  void playTo(const int frame) {
    m_instance->runFrame();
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

TEST_F(EmulatorCommandTest, TheGameRunsOnWhileARewindPictureIsStillBeingMade) {
  std::promise<Image> picture;
  m_instance->setThumbnailProvider([made = picture.get_future().share()] { return made; });
  playTo(5);

  run({.type = EmulatorCommandType::WriteRewindPoint});
  playTo(9);
  picture.set_value(pictureOf(5));

  const auto points = m_instance->getRewindPointPictures();
  ASSERT_EQ(points.size(), 1U);
  EXPECT_EQ(points.front().image.pngData, pictureOf(5).pngData);
}

TEST_F(EmulatorCommandTest, LoadingARewindPointWaitsForItsPicture) {
  m_instance->setThumbnailProvider([] {
    return std::async(std::launch::async, [] {
             std::this_thread::sleep_for(std::chrono::milliseconds(50));
             return pictureOf(5);
           })
        .share();
  });
  playTo(5);
  run({.type = EmulatorCommandType::WriteRewindPoint});
  playTo(9);

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 1});

  EXPECT_EQ(m_core->frames, 5);
  EXPECT_EQ(m_onScreen.pngData, pictureOf(5).pngData);
}

TEST_F(EmulatorCommandTest, ClosingWaitsForARewindPictureStillBeingMade) {
  std::atomic<bool> made = false;
  m_instance->setThumbnailProvider([&made] {
    return std::async(std::launch::async, [&made] {
             std::this_thread::sleep_for(std::chrono::milliseconds(50));
             made = true;
             return pictureOf(5);
           })
        .share();
  });
  playTo(5);
  run({.type = EmulatorCommandType::WriteRewindPoint});

  m_instance.reset();

  EXPECT_TRUE(made);
}

TEST_F(EmulatorCommandTest, PeriodicSavesNeitherHoldUpTheGameNorOverlap) {
  m_instance = std::make_unique<EmulatorInstance>(std::make_unique<FakeCore>(), "game.gba", "hash", 3, 2,
                                                  std::vector<uint8_t>{}, std::vector<uint8_t>{}, nullptr,
                                                  EmulatorInstance::MAX_ACHIEVEMENT_WAIT, std::chrono::milliseconds(0));
  ASSERT_TRUE(m_instance->initialize(nullptr));
  m_saves.saves = 0;
  m_saves.holdSaves();

  for (int i = 0; i < 5; ++i) {
    m_instance->runFrame();
  }

  EXPECT_EQ(m_saves.saves, 1);
  EXPECT_EQ(m_saves.savesFinished, 0);

  m_saves.releaseSaves();
  m_instance.reset();

  EXPECT_EQ(m_saves.saves, 2);
  EXPECT_EQ(m_saves.savesFinished, 2);
  EXPECT_EQ(m_saves.mostSavesAtOnce, 1);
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

TEST_F(EmulatorCommandTest, NoRewindPointIsWrittenBeforeTheFirstFrame) {
  run({.type = EmulatorCommandType::WriteRewindPoint});

  EXPECT_TRUE(m_instance->getRewindPointPictures().empty());
}

TEST_F(EmulatorCommandTest, WritingASuspendPointWaitsForTheFirstFrame) {
  run({.type = EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = 4});
  EXPECT_FALSE(m_saves.readSuspendPoint("hash", 2, 4).has_value());

  m_instance->runFrame();
  m_instance->drainCommands();

  EXPECT_TRUE(m_saves.readSuspendPoint("hash", 2, 4).has_value());
}

TEST_F(EmulatorCommandTest, LoadingASuspendPointWaitsForTheFirstFrame) {
  m_core->frames = 7;
  m_saves.writeSuspendPoint("hash", 2, 4, {.state = m_core->serializeState()});
  m_core->frames = 0;

  run({.type = EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = 4});
  EXPECT_EQ(m_core->frames, 0);

  m_instance->runFrame();
  m_instance->drainCommands();

  EXPECT_EQ(m_core->frames, 7);
}

TEST(CoreMemoryTest, ReadsTheCoresOwnMemory) {
  FakeCore core;
  const CoreMemory memory(core);

  EXPECT_EQ(memory.memoryData(RETRO_MEMORY_SYSTEM_RAM), core.systemRam.data());
  EXPECT_EQ(memory.memorySize(RETRO_MEMORY_SYSTEM_RAM), core.systemRam.size());
  EXPECT_EQ(memory.memoryData(RETRO_MEMORY_VIDEO_RAM), nullptr);
  EXPECT_EQ(memory.memorySize(RETRO_MEMORY_VIDEO_RAM), 0);
  EXPECT_EQ(memory.memoryMap(), &core.memoryMap);
}

class AchievementSessionTest : public EmulatorCommandTest {
protected:
  using LoadResult = achievements::LoadResult;
  using HardcoreState = achievements::HardcoreState;

  void SetUp() override {
    QCoreApplication::setOrganizationName("firelight-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    firelight::ServiceAccessor::setAchievementService(&m_achievements);
    EmulatorCommandTest::SetUp();
  }

  void TearDown() override {
    EmulatorCommandTest::TearDown();
    firelight::ServiceAccessor::setAchievementService(nullptr);
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QCoreApplication::setOrganizationName({});
  }

  void start() { ASSERT_TRUE(m_instance->initialize(nullptr)); }

  QTemporaryDir m_settingsDir;
  achievements::FakeAchievementService m_achievements;
  achievements::FakeSessionState &m_session = m_achievements.session;
};

TEST_F(AchievementSessionTest, StartingTheGameStartsItsSession) {
  EXPECT_FALSE(m_session.running);

  start();

  EXPECT_TRUE(m_session.running);
  EXPECT_EQ(m_session.contentHash, "hash");
  EXPECT_TRUE(m_session.startedInHardcore);
}

TEST_F(AchievementSessionTest, TheSessionStartsInTheDefaultMode) {
  QSettings().setValue("RetroAchievements/DefaultToHardcore", false);

  start();

  EXPECT_FALSE(m_session.startedInHardcore);
}

TEST_F(AchievementSessionTest, AGameTheCoreWontLoadHasNoSession) {
  m_core->loads = false;

  EXPECT_FALSE(m_instance->initialize(nullptr));

  EXPECT_FALSE(m_session.running);
}

TEST_F(AchievementSessionTest, ClosingTheGameEndsItsSession) {
  start();

  m_instance.reset();

  EXPECT_FALSE(m_session.running);
}

TEST_F(AchievementSessionTest, EachFrameIsCheckedAfterTheCoreRunsIt) {
  start();

  m_instance->runFrame();
  m_instance->runFrame();

  EXPECT_EQ(m_session.ramSeenByFrames, (std::vector<uint8_t>{1, 2}));
}

TEST_F(AchievementSessionTest, TheFirstFrameWaitsForTheServer) {
  m_session.waitingForServer = true;
  start();

  m_instance->runFrame();
  EXPECT_EQ(m_core->frames, 0);

  m_session.waitingForServer = false;
  m_instance->runFrame();
  EXPECT_EQ(m_core->frames, 1);
}

TEST_F(AchievementSessionTest, LaterFramesDoNotWaitForTheServer) {
  start();
  m_instance->runFrame();

  m_session.waitingForServer = true;
  m_instance->runFrame();

  EXPECT_EQ(m_core->frames, 2);
}

TEST_F(AchievementSessionTest, TheFirstFrameStopsWaitingAtTheLimit) {
  m_session.waitingForServer = true;
  auto core = std::make_unique<FakeCore>();
  const auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.gba", "hash", 3, 2, {}, {}, nullptr, std::chrono::milliseconds(0));
  ASSERT_TRUE(instance.initialize(nullptr));

  instance.runFrame();

  EXPECT_EQ(fake.frames, 1);
}

TEST_F(AchievementSessionTest, ResettingTheGameResetsTheSession) {
  start();

  run({.type = EmulatorCommandType::ResetGame});

  EXPECT_EQ(m_session.resets, 1);
}

TEST_F(AchievementSessionTest, AResetTheSessionAsksForWaitsForTheFrameThread) {
  start();
  playTo(5);

  EventDispatcher::instance().publish(achievements::ResetRequestedEvent{});
  EXPECT_EQ(m_core->frames, 5);

  m_instance->drainCommands();
  EXPECT_EQ(m_core->frames, 0);
  EXPECT_EQ(m_session.resets, 1);
}

TEST_F(AchievementSessionTest, ProgressGoesBackWithTheGame) {
  start();
  m_instance->runFrame();
  m_session.progress = {1, 2, 3};
  run({.type = EmulatorCommandType::WriteSuspendPoint, .suspendPointIndex = 4});
  run({.type = EmulatorCommandType::WriteRewindPoint});

  m_session.progress = {9};
  run({.type = EmulatorCommandType::LoadSuspendPoint, .suspendPointIndex = 4});
  EXPECT_EQ(m_session.progress, (std::vector<uint8_t>{1, 2, 3}));

  run({.type = EmulatorCommandType::UndoLoadSuspendPoint});
  EXPECT_EQ(m_session.progress, (std::vector<uint8_t>{9}));

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 1});
  EXPECT_EQ(m_session.progress, (std::vector<uint8_t>{1, 2, 3}));
}

TEST_F(AchievementSessionTest, APointWithoutProgressClearsWhatCameAfterIt) {
  start();
  m_instance->runFrame();
  m_session.loadResult = std::nullopt;
  run({.type = EmulatorCommandType::WriteRewindPoint});
  m_session.loadResult = LoadResult::Loaded;
  m_session.progress = {9};

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 1});

  EXPECT_TRUE(m_session.progress.empty());
}

TEST_F(AchievementSessionTest, ProgressTheSessionRefusesIsCleared) {
  start();
  m_instance->runFrame();
  m_session.progress = {1};
  run({.type = EmulatorCommandType::WriteRewindPoint});
  m_session.progress = {9};
  m_session.acceptsProgress = false;

  run({.type = EmulatorCommandType::LoadRewindPoint, .rewindPointIndex = 1});

  EXPECT_TRUE(m_session.progress.empty());
}

TEST_F(AchievementSessionTest, HardcoreLimitsFollowTheSession) {
  start();

  const std::vector<std::tuple<std::optional<LoadResult>, HardcoreState, bool>> cases = {
      {std::nullopt, HardcoreState::ON, true},
      {LoadResult::Loaded, HardcoreState::ON, true},
      {LoadResult::Loaded, HardcoreState::OFF, false},
      {LoadResult::Loaded, HardcoreState::OFF_WHILE_OFFLINE, false},
      {std::nullopt, HardcoreState::OFF, false},
      {LoadResult::NoAchievements, HardcoreState::ON, false},
      {LoadResult::UnknownGame, HardcoreState::ON, false},
      {LoadResult::NotSignedIn, HardcoreState::ON, false},
      {LoadResult::NotAvailableOffline, HardcoreState::ON, false},
      {LoadResult::Failed, HardcoreState::ON, false}};

  for (const auto &[loadResult, hardcore, limited] : cases) {
    m_session.loadResult = loadResult;
    m_session.hardcore = hardcore;

    const auto result = loadResult ? std::to_string(static_cast<int>(*loadResult)) : "loading";
    EXPECT_EQ(m_instance->hardcoreModeActive(), limited) << result << ", " << static_cast<int>(hardcore);
    EXPECT_EQ(m_instance->isRewindEnabled(), !limited) << result << ", " << static_cast<int>(hardcore);
  }
}

TEST_F(AchievementSessionTest, HardcoreLimitsApplyUntilTheGameHasStarted) {
  EXPECT_TRUE(m_instance->hardcoreModeActive());
  EXPECT_FALSE(m_instance->isRewindEnabled());

  start();

  EXPECT_FALSE(m_instance->hardcoreModeActive());
  EXPECT_TRUE(m_instance->isRewindEnabled());
}

TEST_F(AchievementSessionTest, HardcoreSessionNeedsALoadedGameInHardcore) {
  m_session.hardcore = HardcoreState::ON;
  EXPECT_FALSE(m_instance->inHardcoreSession());

  start();
  EXPECT_TRUE(m_instance->inHardcoreSession());

  m_session.hardcore = HardcoreState::OFF_WHILE_OFFLINE;
  EXPECT_FALSE(m_instance->inHardcoreSession());

  m_session.hardcore = HardcoreState::ON;
  m_session.loadResult = std::nullopt;
  EXPECT_FALSE(m_instance->inHardcoreSession());

  m_session.loadResult = LoadResult::NoAchievements;
  EXPECT_FALSE(m_instance->inHardcoreSession());
}

TEST_F(AchievementSessionTest, UnconfirmedHardcoreUnlocksComeFromTheSession) {
  m_session.unconfirmedHardcoreUnlocks = 2;
  EXPECT_EQ(m_instance->unconfirmedHardcoreUnlocks(), 0u);

  start();

  EXPECT_EQ(m_instance->unconfirmedHardcoreUnlocks(), 2u);
}

TEST_F(EmulatorCommandTest, WithoutAchievementsNothingIsLimited) {
  ASSERT_TRUE(m_instance->initialize(nullptr));

  m_instance->runFrame();

  EXPECT_FALSE(m_instance->hardcoreModeActive());
  EXPECT_FALSE(m_instance->inHardcoreSession());
  EXPECT_EQ(m_instance->unconfirmedHardcoreUnlocks(), 0u);
}

class HeldButtonInput final : public controls::IControllerInput {
public:
  HeldButtonInput(const controls::LayoutRegistry &layouts, const std::string &type, const std::string &control)
      : m_layout(layouts.find({type})), m_values(m_layout->size()), m_slot(m_layout->indexOf({control}).value()) {}

  void poll() override { m_values[m_slot] = held ? 1 : 0; }
  [[nodiscard]] controls::ControllerFrame getFrame(int) const override { return {m_layout, m_values}; }

  bool held = false;

private:
  const controls::ControllerLayout *m_layout;
  std::vector<int16_t> m_values;
  std::size_t m_slot;
};

class EmulatorMicrophoneTest : public EmulatorInstanceCoreTest {
protected:
  void SetUp() override {
    EmulatorInstanceCoreTest::SetUp();

    auto core = std::make_unique<FakeCore>();
    m_core = core.get();
    m_instance = std::make_unique<EmulatorInstance>(
        std::move(core), "game.nds", "hash", 10, 1, std::vector<uint8_t>{}, std::vector<uint8_t>{},
        std::make_unique<libretro::CoreInputAdapter>(*libretro::inputProfileForCore("melondsds_libretro"), m_layouts,
                                                     m_input, m_ports));
    ASSERT_TRUE(m_instance->initialize(nullptr));
  }

  void TearDown() override {
    m_instance.reset();
    EmulatorInstanceCoreTest::TearDown();
  }

  bool gameHearsSomething() {
    m_instance->drainCommands();
    m_instance->runFrame();
    return std::ranges::any_of(m_core->heard, [](const int16_t sample) { return sample != 0; });
  }

  void hold(const audio::MicrophoneSound sound, const bool held) {
    m_instance->submitCommand(
        {.type = EmulatorCommandType::SetMicrophoneSoundHeld, .microphoneSound = sound, .microphoneSoundHeld = held});
  }

  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  HeldButtonInput m_input{m_layouts, "nds.pad", "mic"};
  controls::FixedPortSetupSource m_ports{controls::PortSetup{.ports = {{platforms::ControllerTypeId{"nds.pad"}}}}};
  FakeCore *m_core = nullptr;
  std::unique_ptr<EmulatorInstance> m_instance;
};

TEST_F(EmulatorMicrophoneTest, BlowingWorksWithTheMicrophoneTurnedOff) {
  m_settings.setGlobalValue("microphone-enabled", "false");
  EXPECT_FALSE(gameHearsSomething());

  hold(audio::MicrophoneSound::Blow, true);
  EXPECT_TRUE(gameHearsSomething());

  hold(audio::MicrophoneSound::Blow, false);
  EXPECT_FALSE(gameHearsSomething());
}

TEST_F(EmulatorMicrophoneTest, PausingTheGameEndsAHeldSound) {
  hold(audio::MicrophoneSound::Noise, true);
  ASSERT_TRUE(gameHearsSomething());

  EventDispatcher::instance().publish(GamePausedChangedEvent{.paused = true});
  EventDispatcher::instance().publish(GamePausedChangedEvent{.paused = false});

  EXPECT_FALSE(gameHearsSomething());
}

TEST_F(EmulatorInstanceCoreTest, AGamePausedBeforeItStartsKeepsTheMicrophonePausedUntilItResumes) {
  auto core = std::make_unique<FakeCore>();
  auto &fake = *core;
  EmulatorInstance instance(std::move(core), "game.nds", "hash", 10, 1, {}, {});
  const auto hearsNoise = [&] {
    instance.submitCommand({.type = EmulatorCommandType::SetMicrophoneSoundHeld,
                            .microphoneSound = audio::MicrophoneSound::Noise,
                            .microphoneSoundHeld = true});
    instance.drainCommands();
    instance.runFrame();
    return std::ranges::any_of(fake.heard, [](const int16_t sample) { return sample != 0; });
  };

  instance.setPaused(true);
  ASSERT_TRUE(instance.initialize(nullptr));
  EXPECT_FALSE(hearsNoise());

  instance.setPaused(false);
  EXPECT_TRUE(hearsNoise());
}

TEST_F(EmulatorMicrophoneTest, TheButtonModeFollowsTheMostSpecificSettingMidGame) {
  std::vector<bool> toggles;
  const auto connection = EventDispatcher::instance().subscribe<MicrophoneToggledEvent>(
      [&toggles](const MicrophoneToggledEvent &event) { toggles.push_back(event.on); });
  const auto press = [this] {
    for (const bool held : {true, false}) {
      m_input.held = held;
      m_instance->runFrame();
    }
  };

  m_settings.setGlobalValue("microphone-button-mode", "toggle");
  m_settings.setPlatformValue(10, "microphone-button-mode", "hold");
  press();
  EXPECT_TRUE(toggles.empty());

  m_settings.setGameValue("hash", "microphone-button-mode", "toggle");
  press();
  EXPECT_EQ(toggles, (std::vector{true}));

  m_settings.resetGameValue("hash", "microphone-button-mode");
  press();
  EXPECT_EQ(toggles, (std::vector{true}));
}

} // namespace firelight::emulation
