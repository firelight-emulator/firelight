#pragma once

#include <optional>
#include <string>

namespace firelight::libretro {

/// Firelight's per-platform core option defaults, for cores whose defaults aren't in the settings catalog yet
/// (data/settings/cores). CoreConfiguration consults the catalog first and falls back to this
///
/// @param platformId The platform to look up
/// @param key The core option name
/// @return Firelight's default for this core option, or std::nullopt if Firelight doesn't set one
[[nodiscard]] std::optional<std::string> coreOptionDefault(int platformId, const std::string &key);

} // namespace firelight::libretro
