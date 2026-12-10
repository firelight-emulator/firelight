#pragma once

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace firelight::settings {

enum class SettingType { BOOLEAN, OPTIONS, INTEGER, STRING, CUSTOM };

struct SettingOption {
  std::string label;
  std::string value;
};

struct SettingCondition {
  std::string key;
  std::vector<std::string> values;
};

// Resolves the current value of another setting by key
using SettingValueResolver = std::function<std::string(const std::string &key)>;

inline bool conditionsHold(const std::vector<SettingCondition> &conditions, const SettingValueResolver &resolve) {
  for (const auto &c : conditions) {
    const auto current = resolve(c.key);
    if (std::find(c.values.begin(), c.values.end(), current) == c.values.end()) {
      return false;
    }
  }

  return true;
}

/// Maps a friendly emulation setting to libretro core options
/// Used for when we want to expose a setting in a more user-friendly way than the core or when we want to set
/// multiple core options from one setting
///
/// If the value map is empty then the value of the "friendly" setting is passed through to the core option unchanged
///
/// The below example is simple but basically, when "gba-color-correction" is set to "Off", then the value of the
/// core option "mgba_color_correction" will be set to "OFF". When "gba-color-correction" is set to "GBA", then the
/// value of the core option "mgba_color_correction" will be set to "GBA"
///
/// {
///   "key": "gba-color-correction",
///   "label": "Color correction",
///   ...
///   "mapping": [
///     {
///       "coreKey": "mgba_color_correction",
///       "values": {
///         "Off": "OFF",
///         "GBA": "GBA"
///       }
///     }
///   ]
/// }
struct CoreOptionMapping {
  std::string coreKey; // The core option key that gets set
  std::map<std::string, std::string> valueMap; // When the "friendly" setting == key, set option coreKey to value
};

struct SettingDefinition {
  std::string label;
  std::string key;
  std::string description;
  std::string longDescription;
  std::string defaultValue;
  SettingType type = SettingType::OPTIONS;
  std::vector<std::string> keywords;
  bool requiresRestart = false;
  std::string trueStringValue = "true";
  std::string falseStringValue = "false";

  bool advanced = false;

  std::vector<SettingOption> options;

  // Numerical settings only
  double minValue = 0.0;
  double maxValue = 0.0;
  double stepValue = 1.0;

  // TODO: Document supported widgets
  // Specific widget name to use in the GUI. If it's empty then it's based on the type
  std::string widget;

  // See CoreOptionMapping
  std::vector<CoreOptionMapping> mapping;

  // If true, uses the library's entries as options instead of hardcoded values
  bool libraryGameSource = false;

  // Platform IDs to filter on when libraryGameSource is true
  std::vector<int> gamePickerPlatformIds;

  // If true, audio devices are used as options instead of using hardcoded values
  bool audioDeviceSource = false;

  // Applies when it's a text setting
  std::string placeholder;

  // Accepted file extensions for file-picker widget. No dots
  std::vector<std::string> fileExtensions;

  // Set to true to make it a directory picker instead of a file picker
  bool directoryMode = false;

  std::vector<SettingCondition> visibleWhen; // Hides setting completely when conditions aren't met
  std::vector<SettingCondition> enabledWhen; // Greys out setting when conditions aren't met

  // Force the option to be a sub-item of another setting, pretty much just indented in the GUI
  std::optional<bool> subItem;

  // For settings that routes to another page on selection
  std::string route;
};

/// A settings page (page has multiple groups)
struct SettingsPage {
  std::string id;
  std::string label;
  std::string icon;
  std::string route;
  std::vector<std::string> keywords; // keywords for page itself
  std::vector<std::string> groupIds; // ordered
};

/// A titled group of rows within a page
struct SettingsGroup {
  std::string id;
  std::string label;
  std::vector<std::string> settingKeys;
};

inline bool settingIsVisible(const SettingDefinition &setting, const SettingValueResolver &resolve) {
  return conditionsHold(setting.visibleWhen, resolve);
}

inline bool settingIsEnabled(const SettingDefinition &setting, const SettingValueResolver &resolve) {
  return conditionsHold(setting.enabledWhen, resolve);
}

/// Actually resolves the mapping from CoreOptionMapping to a list of (core option key, core option value) pairs
inline std::vector<std::pair<std::string, std::string>> resolveCoreOptionValues(const SettingDefinition &setting,
                                                                                const std::string &friendlyValue) {
  std::vector<std::pair<std::string, std::string>> result;
  result.reserve(setting.mapping.size());

  for (const auto &m : setting.mapping) {
    const auto it = m.valueMap.find(friendlyValue);
    result.emplace_back(m.coreKey, it != m.valueMap.end() ? it->second : friendlyValue);
  }
  return result;
}

} // namespace firelight::settings
