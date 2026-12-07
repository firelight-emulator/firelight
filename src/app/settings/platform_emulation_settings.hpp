#pragma once
#include "emulation_setting.hpp"

#include <vector>

namespace firelight::settings {

/// @param platformId The platform to look up
/// @return The emulation settings Firelight shows for this platform, with their defaults. Empty if it has none
[[nodiscard]] const std::vector<EmulationSetting> &emulationSettingsForPlatform(unsigned platformId);

} // namespace firelight::settings
