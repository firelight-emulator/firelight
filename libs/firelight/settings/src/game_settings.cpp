#include <firelight/settings/game_settings.hpp>

#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>

#include <utility>

namespace firelight::settings {

GameSettings::GameSettings(const SettingsService &settings, std::string contentHash, const int platformId)
    : m_settings(&settings), m_contentHash(std::move(contentHash)), m_platformId(platformId) {}

std::string GameSettings::getValue(const std::string &key) const {
  return m_settings->getEffectiveValue(m_contentHash, m_platformId, key)
      .value_or(SettingsCatalog::instance().defaultForCommonKey(key));
}

} // namespace firelight::settings
