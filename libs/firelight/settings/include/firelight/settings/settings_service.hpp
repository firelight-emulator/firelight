#pragma once

#include <firelight/settings/game_settings.hpp>
#include <firelight/settings/settings_repository.hpp>

#include <map>
#include <optional>
#include <string>

namespace firelight::settings {

// Don't change these!!!
enum SettingsLevel { Game, Platform, Global, Unknown };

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

struct GlobalSettingChangedEvent {
  std::string key;
  std::string value;
};

struct GlobalSettingResetEvent {
  std::string key;
};

struct ControllerSettingChangedEvent {
  int profileId;
  std::string contentHash;
  std::string key;
  std::string value;
};

struct ControllerSettingResetEvent {
  int profileId;
  std::string contentHash;
  std::string key;
};

struct EmulationSettingChangedEvent {
  std::string contentHash;
  std::string key;
};

/// Handles getting and setting... settings at various levels
/// You can have settings at these levels:
/// - Global: applies to all games and platforms, also used for app settings
/// - Platform: applies to all games on a specific platform
/// - Game: applies to a specific game (content hash)
/// - Controller profile: applies to a specific controller profile
/// - Controller profile + game: applies to a specific controller profile for a specific game
///   (So you could have a setting that only applies to Super Mario 64 when using an Xbox controller for example)
///
/// The controller ones are kinda separate from the others since they're mostly just relevant to the controllers
/// Use getEffectiveValue() to get the right value to actually use
class SettingsService {
public:
  explicit SettingsService(ISettingsRepository &settingsRepo);
  ~SettingsService() = default;

  static void setInstance(SettingsService *instance) { s_instance = instance; }

  static SettingsService *instance() { return s_instance; }

  std::optional<std::string> getGlobalValue(const std::string &key) const;
  bool setGlobalValue(const std::string &key, const std::string &value);
  bool resetGlobalValue(const std::string &key);

  std::optional<std::string> getPlatformValue(int platformId, const std::string &key) const;
  bool setPlatformValue(int platformId, const std::string &key, const std::string &value);
  bool resetPlatformValue(int platformId, const std::string &key);

  std::optional<std::string> getGameValue(const std::string &contentHash, const std::string &key) const;
  bool setGameValue(const std::string &contentHash, const std::string &key, const std::string &value);
  bool resetGameValue(const std::string &contentHash, const std::string &key);

  /// If contentHash is empty, it's for the profile in general, otherwise it's for the specific game + profile
  std::optional<std::string> getControllerValue(const std::string &contentHash, int profileId, const std::string &key) const;

  /// If contentHash is empty, sets the value for the profile in general, otherwise it's for the specific
  /// game + profile
  bool setControllerValue(const std::string &contentHash, int profileId, const std::string &key,
                          const std::string &value);

  /// If contentHash is empty, resets the value for the profile in general, otherwise it's for the specific
  /// game + profile
  bool resetControllerValue(const std::string &contentHash, int profileId, const std::string &key);

  bool setValueAtLevel(SettingsLevel level, const std::string &contentHash, int platformId, const std::string &key,
                       const std::string &value);

  std::optional<std::string> getValueAtLevel(SettingsLevel level, const std::string &contentHash, int platformId,
                                             const std::string &key) const;
  bool resetValueAtLevel(SettingsLevel level, const std::string &contentHash, int platformId, const std::string &key);

  /// Checks session override, then game, then platform, then global
  std::optional<std::string> getEffectiveValue(const std::string &contentHash, int platformId, const std::string &key) const;

  [[nodiscard]] GameSettings forGame(const std::string &contentHash, int platformId) const;

  /// Mostly for app settings and stuff. Uses session override, then global
  std::optional<std::string> getGlobalEffectiveValue(const std::string &key) const;

  /// If contentHash is empty, gets the value for the profile in general, otherwise it's for the specific
  /// game + profile
  std::optional<std::string> getControllerEffectiveValue(const std::string &contentHash, int profileId,
                                                         const std::string &key) const;

  /// Sets an in-memory override until clearSessionOverrides() is called
  void setSessionOverride(const std::string &key, const std::string &value);
  void clearSessionOverrides();

private:
  static SettingsService *s_instance;
  ISettingsRepository &m_settingsRepo;
  std::map<std::string, std::string> m_sessionOverrides;
};

} // namespace firelight::settings
