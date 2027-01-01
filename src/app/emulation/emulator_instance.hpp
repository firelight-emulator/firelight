#pragma once
#include "emulator_command.hpp"
#include "service_accessor.hpp"

#include <atomic>
#include <chrono>
#include <audio/audio_manager.hpp>
#include <audio/qt_microphone.hpp>
#include <deque>
#include <firelight/achievements/game_session.hpp>
#include <firelight/event_dispatcher.hpp>
#include <functional>
#include <future>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/icore.hpp>
#include <manager_accessor.hpp>
#include <memory>
#include <mutex>
#include <firelight/saves/suspend_point.hpp>
#include <firelight/settings/game_settings.hpp>
#include <firelight/util/timer.hpp>
#include <string>

namespace firelight::emulation {

struct MicrophoneToggledEvent {
  bool on;
};

class EmulatorInstance : public ManagerAccessor, public ServiceAccessor {
public:
  static constexpr size_t MAX_REWIND_POINTS = 10;
  static constexpr std::chrono::milliseconds MAX_ACHIEVEMENT_WAIT = std::chrono::seconds(5);
  static constexpr std::chrono::milliseconds SAVE_INTERVAL = std::chrono::seconds(10);

  EmulatorInstance(std::unique_ptr<::libretro::ICore>, std::string contentPath,
                   std::string contentHash, int platformId, int saveSlotNumber,
                   std::vector<uint8_t> gameData,
                   std::vector<uint8_t> saveData,
                   std::unique_ptr<libretro::CoreInputAdapter> input = nullptr,
                   std::chrono::milliseconds maxAchievementWait = MAX_ACHIEVEMENT_WAIT,
                   std::chrono::milliseconds saveInterval = SAVE_INTERVAL);
  ~EmulatorInstance();

  // Must be called from the render thread (with active graphics context)
  bool initialize(libretro::IVideoDataReceiver *videoDataReceiver);
  bool isInitialized();

  std::string getContentHash() const;
  int getPlatformId() const;
  int getSaveSlotNumber() const;

  // Must be called from the render thread (with active graphics context)
  void runFrame();
  void reset();

  void setPaused(bool paused);

  void setMuted(bool muted);
  bool isMuted() const;

  void setRewindEnabled(bool enabled);
  bool isRewindEnabled() const;

  [[nodiscard]] bool hardcoreModeActive() const;
  [[nodiscard]] bool inHardcoreSession() const;
  [[nodiscard]] unsigned unconfirmedHardcoreUnlocks() const;

  void setPictureMode(const std::string &pictureMode);
  std::string getPictureMode() const;

  void setAspectRatioMode(const std::string &aspectRatioMode);
  std::string getAspectRatioMode() const;

  void setIntegerScale(int integerScale);
  int getIntegerScale() const;

  void submitCommand(const EmulatorCommand &command);

  void drainCommands();

  void setCommandSink(std::function<void(const EmulatorCommand &)> sink) {
    std::lock_guard lock(m_hooksMutex);
    m_commandSink = std::move(sink);
  }

  void setThumbnailProvider(std::function<std::shared_future<Image>()> provider) {
    std::lock_guard lock(m_hooksMutex);
    m_thumbnailProvider = std::move(provider);
  }

  void setFrameRestorer(std::function<void(const Image &)> restorer) {
    std::lock_guard lock(m_hooksMutex);
    m_frameRestorer = std::move(restorer);
  }

  void setFrameListener(std::function<void()> listener) {
    std::lock_guard lock(m_hooksMutex);
    m_frameListener = std::move(listener);
  }

  struct RewindPointPicture {
    int64_t timestamp = 0;
    Image image;
  };

  [[nodiscard]] std::vector<RewindPointPicture> getRewindPointPictures() const;

  [[nodiscard]] bool canUndoLoadSuspendPoint() const;

  std::vector<uint8_t> serializeState();
  void deserializeState(const std::vector<uint8_t> &state);

  ::libretro::ICore *getCore();

private:
  [[nodiscard]] bool isWaitingForAchievements() const;
  void handleCommand(const EmulatorCommand &command);
  void restoreFrame(const Image &image);
  [[nodiscard]] SuspendPoint capturePoint();
  [[nodiscard]] SuspendPoint capturePointWithoutImage();
  [[nodiscard]] std::shared_future<Image> captureImage() const;
  void saveIfDue();
  std::future<bool> save();
  void restoreAchievementProgress(const std::vector<uint8_t> &progress);

  std::mutex m_commandQueueMutex;
  std::deque<EmulatorCommand> m_commandQueue;
  std::function<void(const EmulatorCommand &)> m_commandSink;
  std::function<std::shared_future<Image>()> m_thumbnailProvider;
  std::function<void(const Image &)> m_frameRestorer;
  std::function<void()> m_frameListener;
  mutable std::mutex m_hooksMutex;

  struct RewindPoint {
    SuspendPoint point;
    std::shared_future<Image> image;
  };

  // Newest first
  std::deque<RewindPoint> m_rewindPoints;
  SuspendPoint m_beforeLastLoadSuspendPoint;
  mutable std::mutex m_rewindPointsMutex;

  std::atomic<bool> m_initialized = false;
  bool m_failedToStart = false;
  bool m_firstFrameRan = false;

  const std::chrono::milliseconds m_maxAchievementWait;
  util::Timer m_achievementWaitTimer;

  std::unique_ptr<libretro::CoreInputAdapter> m_input;

  mutable std::mutex m_audioMutex;
  std::shared_ptr<audio::QtMicrophone> m_microphone;
  std::atomic<bool> m_paused = false;

  std::unique_ptr<::libretro::ICore> m_core;
  std::unique_ptr<achievements::IGameSession> m_achievementSession;
  std::shared_ptr<AudioManager> m_audioManager;
  std::vector<uint8_t> m_gameData;
  std::vector<uint8_t> m_saveData;

  std::chrono::time_point<std::chrono::steady_clock> m_lastSaveTime;
  const std::chrono::milliseconds m_saveInterval;
  std::future<bool> m_periodicSave;

  std::string m_contentPath;
  std::string m_contentHash;
  int m_platformId;
  settings::GameSettings m_gameSettings;
  int m_saveSlotNumber;

  bool m_isRewindEnabled = true;
  std::string m_pictureMode = "aspect-ratio-fill";
  std::string m_aspectRatioMode = "emulator-corrected";
  int m_integerScale = 0;

  // Settings
  void refreshAllSettings();
  void refreshMicrophone();
  [[nodiscard]] std::shared_ptr<audio::QtMicrophone> getMicrophone() const;
  [[nodiscard]] std::shared_ptr<AudioManager> getAudioManager() const;

  ScopedConnection m_platformSettingChangedConnection;
  ScopedConnection m_gameSettingChangedConnection;
  ScopedConnection m_platformSettingResetConnection;
  ScopedConnection m_gameSettingResetConnection;
  ScopedConnection m_globalSettingChangedConnection;
  ScopedConnection m_globalSettingResetConnection;
  ScopedConnection m_resetRequestedConnection;
  ScopedConnection m_pausedChangedConnection;
};

} // namespace firelight::emulation