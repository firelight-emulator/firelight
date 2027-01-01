#pragma once

#include <string>

namespace firelight::settings {

class SettingsService;

class GameSettings {
public:
  GameSettings(const SettingsService &settings, std::string contentHash, int platformId);

  [[nodiscard]] std::string getValue(const std::string &key) const;

private:
  const SettingsService *m_settings;
  std::string m_contentHash;
  int m_platformId;
};

} // namespace firelight::settings
