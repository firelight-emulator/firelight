#include "core_configuration.hpp"

#include "platform_core_defaults.hpp"

#include <algorithm>
#include <spdlog/spdlog.h>
#include <utility>

CoreConfiguration::CoreConfiguration(std::string contentHash, const int platformId,
                                     std::vector<firelight::settings::SettingDefinition> friendlySettings,
                                     std::map<std::string, std::string> coreDefaults,
                                     firelight::settings::SettingsService &settingsService)
    : m_contentHash(std::move(contentHash)), m_platformId(platformId), m_friendlySettings(std::move(friendlySettings)),
      m_coreDefaults(std::move(coreDefaults)), m_settingsService(settingsService) {}

void CoreConfiguration::registerOption(Option option) {
  m_options.emplace(option.key, option);

  if (!m_defaultValues.contains(option.key)) {
    setDefaultValue(option.key, option.defaultValueKey);
  }
}

std::vector<CoreConfiguration::Option> CoreConfiguration::getOptions() const {
  std::vector<Option> options;
  options.reserve(m_options.size());
  for (const auto &[key, option] : m_options) {
    options.push_back(option);
  }
  return options;
}

bool CoreConfiguration::anyOptionValueHasChanged() {
  const auto val = m_changedSinceLastChecked;
  m_changedSinceLastChecked = false;

  return val;
}

void CoreConfiguration::setDefaultValue(const std::string &key, const std::string &value) {
  const auto opt = m_options.find(key);
  if (opt == m_options.end()) {
    return;
  }

  for (auto &possibleValue : opt->second.possibleValues) {
    if (possibleValue.key == value || possibleValue.label == value) {
      m_defaultValues[key] = value;
      m_changedSinceLastChecked = true;
      break;
    }
  }
}

std::optional<std::string> CoreConfiguration::getOptionValue(const std::string &key) {
  if (m_cache.contains(key)) {
    return {m_cache[key]};
  }

  if (auto raw = m_settingsService.getEffectiveValue(m_contentHash, m_platformId, key)) {
    return raw;
  }

  for (const auto &setting : m_friendlySettings) {
    for (const auto &mapping : setting.mapping) {
      if (mapping.coreKey != key) {
        continue;
      }
      const auto friendlyValue =
          m_settingsService.getEffectiveValue(m_contentHash, m_platformId, setting.key).value_or(setting.defaultValue);
      const auto it = mapping.valueMap.find(friendlyValue);
      return it != mapping.valueMap.end() ? it->second : friendlyValue;
    }
  }

  for (const auto &setting : m_friendlySettings) {
    if (setting.key == key) {
      return setting.defaultValue;
    }
  }

  if (const auto it = m_coreDefaults.find(key); it != m_coreDefaults.end()) {
    return it->second;
  }

  if (auto def = firelight::defaultCoreOptionForPlatform(m_platformId, key)) {
    return def;
  }

  if (const auto opt = m_options.find(key); opt != m_options.end()) {
    return opt->second.defaultValueKey;
  }

  return std::nullopt;
}

void CoreConfiguration::setOptionVisibility(const std::string &key, bool visible) {}

void CoreConfiguration::setPlatformValue(const std::string &key, const std::string &value) {
  m_platformValues[key] = value;
  m_changedSinceLastChecked = true;
}

void CoreConfiguration::setGameValue(const std::string &key, const std::string &value) {
  m_gameValues[key] = value;
  m_changedSinceLastChecked = true;
}
