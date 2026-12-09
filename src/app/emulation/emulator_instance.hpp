#pragma once
#include "service_accessor.hpp"

#include <audio/audio_manager.hpp>
#include <firelight/event_dispatcher.hpp>
#include <future>
#include <libretro/core.hpp>
#include <manager_accessor.hpp>
#include <memory>
#include <firelight/saves/suspend_point.hpp>
#include <firelight/settings/settings_service.hpp>
#include <string>

namespace firelight::emulation {

class EmulatorInstance : public ManagerAccessor, public ServiceAccessor {
public:
  EmulatorInstance(std::unique_ptr<::libretro::Core>, std::string contentPath,
                   std::string contentHash, int platformId, int saveSlotNumber,
                   std::vector<uint8_t> gameData,
                   std::vector<uint8_t> saveData);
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
  std::future<bool> save();

  void setMuted(bool muted);
  bool isMuted() const;

  void setRewindEnabled(bool enabled);
  bool isRewindEnabled() const;

  void setPictureMode(const std::string &pictureMode);
  std::string getPictureMode() const;

  void setAspectRatioMode(const std::string &aspectRatioMode);
  std::string getAspectRatioMode() const;

  void setIntegerScale(int integerScale);
  int getIntegerScale() const;

  std::vector<uint8_t> serializeState();
  void deserializeState(const std::vector<uint8_t> &state);

  ::libretro::Core *getCore();

private:
  bool m_initialized = false;

  std::unique_ptr<::libretro::Core> m_core;
  std::shared_ptr<AudioManager> m_audioManager;
  std::vector<uint8_t> m_gameData;
  std::vector<uint8_t> m_saveData;

  std::vector<SuspendPoint> m_rewindSuspendPoints;
  std::chrono::time_point<std::chrono::steady_clock> m_lastSaveTime;
  int m_saveIntervalSeconds = 10;

  std::string m_contentPath;
  std::string m_contentHash;
  int m_platformId;
  int m_saveSlotNumber;

  bool m_isRewindEnabled = true;
  std::string m_pictureMode = "aspect-ratio-fill";
  std::string m_aspectRatioMode = "emulator-corrected";
  int m_integerScale = 0;

  // Settings resolve game -> platform -> global -> catalog default, so a change
  // or reset at any of those tiers can change what this game uses
  void refreshAllSettings();

  ScopedConnection m_platformSettingChangedConnection;
  ScopedConnection m_platformSettingResetConnection;
  ScopedConnection m_gameSettingChangedConnection;
  ScopedConnection m_gameSettingResetConnection;
  ScopedConnection m_globalSettingChangedConnection;
  ScopedConnection m_globalSettingResetConnection;
};

} // namespace firelight::emulation