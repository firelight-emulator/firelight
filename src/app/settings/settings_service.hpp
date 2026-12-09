#pragma once
#include "settings_repository.hpp"

#include <optional>
#include <string>

namespace firelight::settings {

struct SettingsLevelChangedEvent {
  std::string contentHash;
  SettingsLevel level;
};

struct GameSettingChangedEvent {
  std::string contentHash;
  std::string key;
  std::string value;
};

struct GameSettingResetEvent {
  std::string contentHash;
  std::string key;
};

struct PlatformSettingChangedEvent {
  int platformId;
  std::string key;
  std::string value;
};

struct PlatformSettingResetEvent {
  int platformId;
  std::string key;
};

/**
 * @struct EmulationSettingChangedEvent
 * @brief Event data for emulation setting changes. Occurs when a setting
 * affecting a running emulation instance is changed.
 */
struct EmulationSettingChangedEvent {
  std::string contentHash;
  std::string key;
};

/**
 * @class SettingsService
 * @brief High-level service for managing application settings
 *
 * Provides a service layer over the settings repository, handling both
 * platform-specific and game-specific configuration management with
 * hierarchical setting resolution.
 */
class SettingsService {
public:
  explicit SettingsService(ISettingsRepository &settingsRepo);

  ~SettingsService() = default;

  static void setInstance(SettingsService *instance) { s_instance = instance; }
  static SettingsService *instance() { return s_instance; }

  SettingsLevel getSettingsLevel(const std::string &contentHash) const;

  bool setSettingsLevel(const std::string &contentHash, SettingsLevel level);

  std::optional<std::string> getPlatformValue(int platformId,
                                              const std::string &key);

  bool setPlatformValue(int platformId, const std::string &key,
                        const std::string &value);

  bool resetPlatformValue(int platformId, const std::string &key);

  std::optional<std::string> getGameValue(const std::string &contentHash,
                                          const std::string &key);

  bool setGameValue(const std::string &contentHash, const std::string &key,
                    const std::string &value);

  bool resetGameValue(const std::string &contentHash, const std::string &key);

  bool setValue(SettingsLevel level, const std::string &contentHash,
                int platformId, const std::string &key,
                const std::string &value);

  std::optional<std::string> getValue(SettingsLevel level,
                                      const std::string &contentHash,
                                      int platformId, const std::string &key);

private:
  static SettingsService *s_instance;
  ISettingsRepository &m_settingsRepo;
};

} // namespace firelight::settings