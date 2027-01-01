#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>

namespace firelight::settings {

SettingsService *SettingsService::s_instance = nullptr;

SettingsService::SettingsService(ISettingsRepository &settingsRepo) : m_settingsRepo(settingsRepo) {}

std::optional<std::string> SettingsService::getGlobalValue(const std::string &key) const {
  return m_settingsRepo.getGlobalValue(key);
}

bool SettingsService::setGlobalValue(const std::string &key, const std::string &value) {
  const auto result = m_settingsRepo.setGlobalValue(key, value);
  if (result) {
    EventDispatcher::instance().publish(GlobalSettingChangedEvent{.key = key, .value = value});
  }
  return result;
}

bool SettingsService::resetGlobalValue(const std::string &key) {
  const auto result = m_settingsRepo.resetGlobalValue(key);
  if (result) {
    EventDispatcher::instance().publish(GlobalSettingResetEvent{.key = key});
  }
  return result;
}

std::optional<std::string> SettingsService::getPlatformValue(const int platformId, const std::string &key) const {
  return m_settingsRepo.getPlatformValue(platformId, key);
}

bool SettingsService::setPlatformValue(const int platformId, const std::string &key, const std::string &value) {
  const auto result = m_settingsRepo.setPlatformValue(platformId, key, value);
  if (result) {
    EventDispatcher::instance().publish(
        PlatformSettingChangedEvent{.platformId = platformId, .key = key, .value = value});
  }
  return result;
}

bool SettingsService::resetPlatformValue(const int platformId, const std::string &key) {
  const auto result = m_settingsRepo.resetPlatformValue(platformId, key);
  if (result) {
    EventDispatcher::instance().publish(PlatformSettingResetEvent{.platformId = platformId, .key = key});
  }
  return result;
}

std::optional<std::string> SettingsService::getGameValue(const std::string &contentHash, const std::string &key) const {
  return m_settingsRepo.getGameValue(contentHash, key);
}

bool SettingsService::setGameValue(const std::string &contentHash, const std::string &key, const std::string &value) {
  const auto result = m_settingsRepo.setGameValue(contentHash, key, value);
  if (result) {
    EventDispatcher::instance().publish(
        GameSettingChangedEvent{.contentHash = contentHash, .key = key, .value = value});
  }
  return result;
}

bool SettingsService::resetGameValue(const std::string &contentHash, const std::string &key) {
  const auto result = m_settingsRepo.resetGameValue(contentHash, key);
  if (result) {
    EventDispatcher::instance().publish(GameSettingResetEvent{.contentHash = contentHash, .key = key});
  }
  return result;
}

std::optional<std::string> SettingsService::getControllerValue(const std::string &contentHash, const int profileId,
                                                               const std::string &key) const {
  return m_settingsRepo.getControllerValue(contentHash, profileId, key);
}

bool SettingsService::setControllerValue(const std::string &contentHash, const int profileId, const std::string &key,
                                         const std::string &value) {
  const auto result = m_settingsRepo.setControllerValue(contentHash, profileId, key, value);
  if (result) {
    EventDispatcher::instance().publish(
        ControllerSettingChangedEvent{.profileId = profileId, .contentHash = contentHash, .key = key, .value = value});
  }

  return result;
}

bool SettingsService::resetControllerValue(const std::string &contentHash, const int profileId,
                                           const std::string &key) {
  const auto result = m_settingsRepo.resetControllerValue(contentHash, profileId, key);
  if (result) {
    EventDispatcher::instance().publish(
        ControllerSettingResetEvent{.profileId = profileId, .contentHash = contentHash, .key = key});
  }

  return result;
}

bool SettingsService::setValueAtLevel(const SettingsLevel level, const std::string &contentHash, const int platformId,
                                      const std::string &key, const std::string &value) {
  switch (level) {
  case Game:
    return setGameValue(contentHash, key, value);
  case Global:
    return setGlobalValue(key, value);
  default:
    return setPlatformValue(platformId, key, value);
  }
}

std::optional<std::string> SettingsService::getValueAtLevel(const SettingsLevel level, const std::string &contentHash,
                                                            const int platformId, const std::string &key) const {
  switch (level) {
  case Game:
    return getGameValue(contentHash, key);
  case Global:
    return getGlobalValue(key);
  default:
    return getPlatformValue(platformId, key);
  }
}

bool SettingsService::resetValueAtLevel(const SettingsLevel level, const std::string &contentHash, int platformId,
                                        const std::string &key) {
  switch (level) {
  case Game:
    return resetGameValue(contentHash, key);
  case Global:
    return resetGlobalValue(key);
  default:
    return resetPlatformValue(platformId, key);
  }
}

std::optional<std::string> SettingsService::getEffectiveValue(const std::string &contentHash, const int platformId,
                                                              const std::string &key) const {
  if (const auto it = m_sessionOverrides.find(key); it != m_sessionOverrides.end()) {
    return it->second;
  }
  if (auto v = getGameValue(contentHash, key)) {
    return v;
  }
  if (auto v = getPlatformValue(platformId, key)) {
    return v;
  }
  return getGlobalValue(key);
}

GameSettings SettingsService::forGame(const std::string &contentHash, const int platformId) const {
  return {*this, contentHash, platformId};
}

std::optional<std::string> SettingsService::getGlobalEffectiveValue(const std::string &key) const {
  if (const auto it = m_sessionOverrides.find(key); it != m_sessionOverrides.end()) {
    return it->second;
  }

  return getGlobalValue(key);
}

std::optional<std::string> SettingsService::getControllerEffectiveValue(const std::string &contentHash,
                                                                        const int profileId, const std::string &key) const {
  if (const auto it = m_sessionOverrides.find(key); it != m_sessionOverrides.end()) {
    return it->second;
  }

  if (!contentHash.empty()) {
    if (auto v = getControllerValue(contentHash, profileId, key)) {
      return v;
    }
  }

  return getControllerValue({}, profileId, key);
}

void SettingsService::setSessionOverride(const std::string &key, const std::string &value) {
  m_sessionOverrides[key] = value;
}

void SettingsService::clearSessionOverrides() { m_sessionOverrides.clear(); }

} // namespace firelight::settings
