#include "emulator_instance.hpp"

#include "core_memory.hpp"
#include "emulation_service.hpp"
#include <firelight/achievements/achievement_service.hpp>
#include <firelight/achievements/events.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/libretro/game.hpp>

#include <firelight/event_dispatcher.hpp>
#include <firelight/saves/isave_manager.hpp>
#include <firelight/saves/savefile.hpp>

#include <QSettings>
#include <audio/audio_manager.hpp>
#include <chrono>
#include <firelight/settings/settings_service.hpp>
#include <spdlog/spdlog.h>
#include <utility>

namespace firelight::emulation {
EmulatorInstance::EmulatorInstance(
    std::unique_ptr<::libretro::ICore> core, std::string contentPath,
    std::string contentHash, const int platformId, const int saveSlotNumber,
    std::vector<uint8_t> gameData, std::vector<uint8_t> saveData,
    std::unique_ptr<libretro::CoreInputAdapter> input, const std::chrono::milliseconds maxAchievementWait,
    const std::chrono::milliseconds saveInterval)
    : m_maxAchievementWait(maxAchievementWait), m_input(std::move(input)), m_core(std::move(core)), m_gameData(std::move(gameData)),
      m_saveData(std::move(saveData)), m_saveInterval(saveInterval), m_contentPath(std::move(contentPath)),
      m_contentHash(std::move(contentHash)), m_platformId(platformId),
      m_gameSettings(settings::SettingsService::instance()->forGame(m_contentHash, platformId)),
      m_saveSlotNumber(saveSlotNumber) {
  m_lastSaveTime = std::chrono::steady_clock::now();

  m_platformSettingChangedConnection =
      EventDispatcher::instance()
          .subscribe<settings::PlatformSettingChangedEvent>(
              [this](const settings::PlatformSettingChangedEvent &e) {
                if (e.platformId == m_platformId) {
                  refreshAllSettings();
                }
              });

  m_platformSettingResetConnection =
      EventDispatcher::instance()
          .subscribe<settings::PlatformSettingResetEvent>(
              [this](const settings::PlatformSettingResetEvent &e) {
                if (e.platformId == m_platformId) {
                  refreshAllSettings();
                }
              });

  m_gameSettingChangedConnection =
      EventDispatcher::instance().subscribe<settings::GameSettingChangedEvent>(
          [this](const settings::GameSettingChangedEvent &e) {
            if (e.contentHash == m_contentHash) {
              refreshAllSettings();
            }
          });

  m_gameSettingResetConnection =
      EventDispatcher::instance().subscribe<settings::GameSettingResetEvent>(
          [this](const settings::GameSettingResetEvent &e) {
            if (e.contentHash == m_contentHash) {
              refreshAllSettings();
            }
          });

  m_globalSettingChangedConnection = EventDispatcher::instance().subscribe<settings::GlobalSettingChangedEvent>(
      [this](const settings::GlobalSettingChangedEvent &) { refreshAllSettings(); });

  m_globalSettingResetConnection = EventDispatcher::instance().subscribe<settings::GlobalSettingResetEvent>(
      [this](const settings::GlobalSettingResetEvent &) { refreshAllSettings(); });

  m_resetRequestedConnection = EventDispatcher::instance().subscribe<achievements::ResetRequestedEvent>(
      [this](const achievements::ResetRequestedEvent &) { submitCommand({.type = EmulatorCommandType::ResetGame}); });

  m_pausedChangedConnection = EventDispatcher::instance().subscribe<GamePausedChangedEvent>(
      [this](const GamePausedChangedEvent &e) { setPaused(e.paused); });

  refreshAllSettings();
}

EmulatorInstance::~EmulatorInstance() {
  spdlog::info("[EmulatorInstance] Shutting down");

  m_achievementSession.reset();

  if (m_periodicSave.valid()) {
    m_periodicSave.wait();
  }

  save().wait();
}

bool EmulatorInstance::initialize(
    libretro::IVideoDataReceiver *videoDataReceiver) {
  if (m_failedToStart) {
    return false;
  }

  {
    std::lock_guard lock(m_audioMutex);
    m_audioManager =
        std::make_shared<AudioManager>(*settings::SettingsService::instance(), m_gameSettings);
    m_microphone = std::make_shared<audio::QtMicrophone>();
  }

  m_audioManager->setPaused(m_paused);
  refreshMicrophone();

  m_core->setVideoReceiver(videoDataReceiver);
  m_core->setAudioReceiver(m_audioManager);
  m_core->setAudioInputProvider(m_microphone.get());
  m_core->setControllerFeedback(getControllerFeedback());
  m_core->setInputAdapter(m_input.get());
  m_core->setSystemDirectory(getCoreSystemDirectory());
  m_core->init();

  ::libretro::Game game(m_contentPath, m_gameData);
  if (!m_core->loadGame(&game)) {
    spdlog::error("[EmulatorInstance] The core refused to load {}", m_contentPath);
    m_failedToStart = true;
    EventDispatcher::instance().publish(
        GameLoadFailedEvent{.reason = "The emulator core for this system could not open this game."});
    return false;
  }

  if (m_saveData.size() > 0) {
    m_core->writeMemoryData(
        ::libretro::SAVE_RAM,
        std::vector<char>(m_saveData.begin(), m_saveData.end()));
  }

  if (const auto achievements = getAchievementService()) {
    const auto hardcore = QSettings().value("RetroAchievements/DefaultToHardcore", true).toBool();
    m_achievementSession = achievements->startSession(m_contentHash, hardcore);
    m_achievementWaitTimer.start();
  }

  m_initialized = true;

  EventDispatcher::instance().publish(EmulationStartedEvent{
      .contentHash = m_contentHash, .saveSlotNumber = m_saveSlotNumber, .platformId = m_platformId});
  return true;
}
bool EmulatorInstance::isInitialized() { return m_initialized; }
std::string EmulatorInstance::getContentHash() const { return m_contentHash; }
int EmulatorInstance::getPlatformId() const { return m_platformId; }
int EmulatorInstance::getSaveSlotNumber() const { return m_saveSlotNumber; }
bool EmulatorInstance::isWaitingForAchievements() const {
  return !m_firstFrameRan && m_achievementSession && m_achievementSession->isWaitingForServer() &&
         m_achievementWaitTimer.elapsed() < m_maxAchievementWait;
}

void EmulatorInstance::runFrame() {
  if (isWaitingForAchievements()) {
    return;
  }

  m_firstFrameRan = true;

  saveIfDue();

  m_core->run(0);

  if (m_input && m_microphone) {
    if (const auto toggled = m_microphone->setButtonHeld(m_input->isMicrophoneButtonHeld())) {
      EventDispatcher::instance().publish(MicrophoneToggledEvent{.on = *toggled});
    }
  }

  if (m_achievementSession) {
    CoreMemory memory(*m_core);
    m_achievementSession->doFrame(memory);
  }

  const auto frameListener = [this] {
    std::lock_guard lock(m_hooksMutex);
    return m_frameListener;
  }();

  if (frameListener) {
    frameListener();
  }
}

void EmulatorInstance::submitCommand(const EmulatorCommand &command) {
  std::lock_guard lock(m_commandQueueMutex);
  m_commandQueue.push_back(command);
}

void EmulatorInstance::drainCommands() {
  std::deque<EmulatorCommand> pending;

  {
    std::lock_guard lock(m_commandQueueMutex);
    pending.swap(m_commandQueue);
  }

  while (!pending.empty()) {
    const auto command = pending.front();
    pending.pop_front();
    handleCommand(command);
  }
}

SuspendPoint EmulatorInstance::capturePoint() {
  auto point = capturePointWithoutImage();
  point.image = captureImage().get();
  return point;
}

std::shared_future<Image> EmulatorInstance::captureImage() const {
  const auto thumbnailProvider = [this] {
    std::lock_guard lock(m_hooksMutex);
    return m_thumbnailProvider;
  }();

  if (thumbnailProvider) {
    return thumbnailProvider();
  }

  return std::async(std::launch::deferred, [] { return Image{}; }).share();
}

SuspendPoint EmulatorInstance::capturePointWithoutImage() {
  SuspendPoint point;
  point.state = serializeState();
  point.timestamp =
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
          .count();
  point.saveSlot = m_saveSlotNumber;

  if (m_achievementSession && m_achievementSession->getLoadResult() == achievements::LoadResult::Loaded) {
    point.retroachievementsState = m_achievementSession->saveState();
  }

  return point;
}

void EmulatorInstance::restoreAchievementProgress(const std::vector<uint8_t> &progress) {
  if (!m_achievementSession) {
    return;
  }

  if (progress.empty() || !m_achievementSession->restoreState(progress)) {
    m_achievementSession->reset();
  }
}

void EmulatorInstance::restoreFrame(const Image &image) {
  const auto frameRestorer = [this] {
    std::lock_guard lock(m_hooksMutex);
    return m_frameRestorer;
  }();

  if (frameRestorer && !image.isNull()) {
    frameRestorer(image);
  }
}

std::vector<EmulatorInstance::RewindPointPicture> EmulatorInstance::getRewindPointPictures() const {
  const auto rewindPoints = [this] {
    std::lock_guard lock(m_rewindPointsMutex);
    std::vector<std::pair<int64_t, std::shared_future<Image>>> points;
    points.reserve(m_rewindPoints.size());

    for (const auto &rewindPoint : m_rewindPoints) {
      points.emplace_back(rewindPoint.point.timestamp, rewindPoint.image);
    }

    return points;
  }();

  std::vector<RewindPointPicture> pictures;
  pictures.reserve(rewindPoints.size());

  for (const auto &[timestamp, image] : rewindPoints) {
    pictures.push_back({.timestamp = timestamp, .image = image.get()});
  }

  return pictures;
}

bool EmulatorInstance::canUndoLoadSuspendPoint() const {
  std::lock_guard lock(m_rewindPointsMutex);
  return !m_beforeLastLoadSuspendPoint.state.empty();
}

void EmulatorInstance::handleCommand(const EmulatorCommand &command) {
  const auto sink = [this] {
    std::lock_guard lock(m_hooksMutex);
    return m_commandSink;
  }();

  switch (command.type) {
  case EmulatorCommandType::WriteRewindPoint: {
    if (!m_firstFrameRan) {
      break;
    }

    RewindPoint rewindPoint{.point = capturePointWithoutImage(), .image = captureImage()};
    std::lock_guard lock(m_rewindPointsMutex);
    m_rewindPoints.push_front(std::move(rewindPoint));

    if (m_rewindPoints.size() > MAX_REWIND_POINTS) {
      m_rewindPoints.pop_back();
    }
  } break;

  case EmulatorCommandType::LoadRewindPoint: {
    const auto index = static_cast<size_t>(command.rewindPointIndex - 1);
    RewindPoint rewindPoint;

    {
      std::lock_guard lock(m_rewindPointsMutex);

      if (index >= m_rewindPoints.size()) {
        break;
      }

      rewindPoint = m_rewindPoints.at(index);
    }

    deserializeState(rewindPoint.point.state);

    restoreAchievementProgress(rewindPoint.point.retroachievementsState);

    restoreFrame(rewindPoint.image.get());
  } break;

  case EmulatorCommandType::WriteSuspendPoint: {
    if (!m_firstFrameRan) {
      submitCommand(command);
      break;
    }

    if (!getSaveManager()) {
      break;
    }

    getSaveManager()->writeSuspendPoint(m_contentHash, m_saveSlotNumber, command.suspendPointIndex, capturePoint());
  } break;

  case EmulatorCommandType::LoadSuspendPoint: {
    if (!m_firstFrameRan) {
      submitCommand(command);
      break;
    }

    if (!getSaveManager()) {
      break;
    }

    const auto point = getSaveManager()->readSuspendPoint(m_contentHash, m_saveSlotNumber, command.suspendPointIndex);
    if (!point.has_value()) {
      break;
    }

    {
      auto before = capturePoint();
      std::lock_guard lock(m_rewindPointsMutex);
      m_beforeLastLoadSuspendPoint = std::move(before);
    }

    deserializeState(point->state);

    restoreAchievementProgress(point->retroachievementsState);

    restoreFrame(point->image);
  } break;

  case EmulatorCommandType::UndoLoadSuspendPoint: {
    SuspendPoint before;

    {
      std::lock_guard lock(m_rewindPointsMutex);
      before = std::move(m_beforeLastLoadSuspendPoint);
      m_beforeLastLoadSuspendPoint = {};
    }

    if (before.state.empty()) {
      break;
    }

    deserializeState(before.state);

    restoreAchievementProgress(before.retroachievementsState);

    restoreFrame(before.image);
  } break;

  // The renderer still runs the frames
  case EmulatorCommandType::RunFrame:
  case EmulatorCommandType::SetPlaybackMultiplier:
  case EmulatorCommandType::EmitRewindPoints:
    if (sink) {
      sink(command);
    }
    break;

  case EmulatorCommandType::ResetGame:
    reset();
    break;

  case EmulatorCommandType::SetMicrophoneSoundHeld:
    if (m_microphone) {
      m_microphone->setSoundHeld(command.microphoneSound, command.microphoneSoundHeld);
    }
    break;
  }
}

void EmulatorInstance::reset() {
  m_core->reset();
  if (m_achievementSession) {
    m_achievementSession->reset();
  }
}

void EmulatorInstance::saveIfDue() {
  const auto now = std::chrono::steady_clock::now();
  if (now - m_lastSaveTime <= m_saveInterval) {
    return;
  }

  if (m_periodicSave.valid() && m_periodicSave.wait_for(std::chrono::seconds(0)) == std::future_status::timeout) {
    return;
  }

  m_lastSaveTime = now;
  m_periodicSave = save();
}

std::future<bool> EmulatorInstance::save() {
  if (!m_initialized) {
    return std::async(std::launch::deferred, [] { return false; });
  }
  saves::Savefile saveData(m_core->getMemoryData(::libretro::SAVE_RAM));
  // if (!m_currentImage.isNull() && m_currentImage.width() > 0 &&
  //     m_currentImage.height() > 0) {
  //   saveData.setImage(m_currentImage.copy());
  // }
  return getSaveManager()->writeSaveData(m_contentHash.data(), m_saveSlotNumber,
                                         saveData);
}

void EmulatorInstance::setPaused(const bool paused) {
  m_paused = paused;

  if (const auto audioManager = getAudioManager()) {
    audioManager->setPaused(paused);
  }

  refreshMicrophone();
}

void EmulatorInstance::setMuted(const bool muted) {
  if (const auto audioManager = getAudioManager()) {
    audioManager->setMuted(muted);
  }
}

bool EmulatorInstance::isMuted() const {
  const auto audioManager = getAudioManager();
  return audioManager && audioManager->isMuted();
}
void EmulatorInstance::setRewindEnabled(const bool enabled) {
  m_isRewindEnabled = enabled;
}

bool EmulatorInstance::isRewindEnabled() const {
  if (!m_isRewindEnabled) {
    return false;
  }

  return !hardcoreModeActive();
}

bool EmulatorInstance::hardcoreModeActive() const {
  if (!m_initialized) {
    return true;
  }

  if (!m_achievementSession) {
    return false;
  }

  const auto loadResult = m_achievementSession->getLoadResult();
  if (loadResult && *loadResult != achievements::LoadResult::Loaded) {
    return false;
  }

  return m_achievementSession->getHardcoreState() == achievements::HardcoreState::ON;
}

bool EmulatorInstance::inHardcoreSession() const {
  return m_initialized && m_achievementSession &&
         m_achievementSession->getLoadResult() == achievements::LoadResult::Loaded &&
         m_achievementSession->getHardcoreState() == achievements::HardcoreState::ON;
}

unsigned EmulatorInstance::unconfirmedHardcoreUnlocks() const {
  return m_initialized && m_achievementSession ? m_achievementSession->unconfirmedHardcoreUnlocks() : 0;
}

void EmulatorInstance::setPictureMode(const std::string &pictureMode) {
  m_pictureMode = pictureMode;
}
std::string EmulatorInstance::getPictureMode() const { return m_pictureMode; }
void EmulatorInstance::setAspectRatioMode(const std::string &aspectRatioMode) {
  m_aspectRatioMode = aspectRatioMode;
}
std::string EmulatorInstance::getAspectRatioMode() const {
  return m_aspectRatioMode;
}
void EmulatorInstance::setIntegerScale(const int integerScale) {
  m_integerScale = integerScale;
}
int EmulatorInstance::getIntegerScale() const { return m_integerScale; }

std::vector<uint8_t> EmulatorInstance::serializeState() {
  return m_core->serializeState();
}
void EmulatorInstance::deserializeState(const std::vector<uint8_t> &state) {
  m_core->deserializeState(state);
}
::libretro::ICore *EmulatorInstance::getCore() { return m_core.get(); }

void EmulatorInstance::refreshAllSettings() {
  const auto publishChange = [this](const std::string &key) {
    EventDispatcher::instance().publish(
        settings::EmulationSettingChangedEvent{.contentHash = m_contentHash, .key = key});
  };

  setRewindEnabled(m_gameSettings.getValue("rewind-enabled") == "true");
  publishChange("rewind-enabled");

  setPictureMode(m_gameSettings.getValue("picture-mode"));
  publishChange("picture-mode");

  setAspectRatioMode(m_gameSettings.getValue("aspect-ratio"));
  publishChange("aspect-ratio");

  setIntegerScale(std::stoi(m_gameSettings.getValue("integer-scale")));
  publishChange("integer-scale");

  refreshMicrophone();
}

std::shared_ptr<audio::QtMicrophone> EmulatorInstance::getMicrophone() const {
  std::lock_guard lock(m_audioMutex);
  return m_microphone;
}

std::shared_ptr<AudioManager> EmulatorInstance::getAudioManager() const {
  std::lock_guard lock(m_audioMutex);
  return m_audioManager;
}

void EmulatorInstance::refreshMicrophone() {
  const auto microphone = getMicrophone();
  if (!microphone) {
    return;
  }

  microphone->setPaused(m_paused);
  microphone->applySettings({
      .enabled = m_gameSettings.getValue("microphone-enabled") == "true",
      .gainPercent = std::stoi(m_gameSettings.getValue("microphone-gain")),
      .buttonMode = audio::microphoneButtonModeFrom(m_gameSettings.getValue("microphone-button-mode")),
  });
}
} // namespace firelight::emulation