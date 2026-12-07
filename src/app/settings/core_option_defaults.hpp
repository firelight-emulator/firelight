#pragma once

#include <map>
#include <optional>
#include <string>

namespace firelight::settings {

/// @param platformId The platform to look up
/// @return Firelight's own defaults for core options on this platform, keyed by option name. These win over the core's
/// defaults. Empty if the platform has none
[[nodiscard]] const std::map<std::string, std::string> &coreOptionDefaults(int platformId);

/// @param platformId The platform to look up
/// @param key The core option name
/// @return Firelight's default for this core option, or std::nullopt if Firelight doesn't set one
[[nodiscard]] std::optional<std::string> coreOptionDefault(int platformId, const std::string &key);

} // namespace firelight::settings
