#pragma once
#include "emulator_instance.hpp"
#include <firelight/platforms/platform.hpp>

#include <library/entry.hpp>
#include <manager_accessor.hpp>
#include <mutex>
#include <string>

namespace firelight::emulation {

struct GameLoadStarted {};
struct GameLoadedEvent {};

struct GameLoadFailedEvent {
  std::string reason;
};

struct GameSuspendedChangedEvent {
  bool suspended;
};

struct UndoLoadSuspendPointChangedEvent {
  bool available;
};

struct GamePausedChangedEvent {
  bool paused;
};

struct EmulationStartedEvent {
  std::string contentHash;
  int saveSlotNumber;
  int platformId = -1;
};

struct EmulationStoppedEvent {};

class EmulationService : public ManagerAccessor, public ServiceAccessor {
public:
  static EmulationService *getInstance() { return s_emuServiceInstance; }
  static void setInstance(EmulationService *service) {
    s_emuServiceInstance = service;
  }

  EmulationService(library::IUserLibrary &library,
                   settings::SettingsService &settingsService);
  ~EmulationService();

  std::future<EmulatorInstance *> loadEntry(int entryId);
  void stopEmulation();
  EmulatorInstance *getCurrentEmulatorInstance();

  void resetGame();

  void suspend();
  void resume();
  [[nodiscard]] bool isSuspended() const;

  bool submitToCurrentEmulator(const EmulatorCommand &command);

  [[nodiscard]] bool isGameRunning() const;

  // Information about the currently running game, if any
  [[nodiscard]] std::optional<std::string> getCurrentGameName() const;
  [[nodiscard]] std::optional<library::Entry> getCurrentEntry();
  [[nodiscard]] std::optional<platforms::Platform> getCurrentPlatform() const;

private:
  static EmulationService *s_emuServiceInstance;

  settings::SettingsService &m_settingsService;
  library::IUserLibrary &m_library;

  std::unique_ptr<EmulatorInstance> m_emulatorInstance;
  std::mutex m_instanceMutex;

  library::Entry m_currentEntry;
  std::string m_currentContentHash;
  platforms::Platform m_currentPlatform;
  bool m_gameRunning = false;
  bool m_suspended = false;

  void setSuspended(bool suspended);
};

} // namespace firelight::emulation