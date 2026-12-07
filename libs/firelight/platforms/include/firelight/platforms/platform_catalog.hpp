#pragma once
#include <firelight/platforms/platform.hpp>

#include <span>
#include <string>

namespace firelight::platforms {

/// @param id The platform ID to look up
/// @return The platform corresponding to the given ID, or std::nullopt if no platform is found
[[nodiscard]] const Platform *getPlatform(unsigned id);

/// @return A list of all the platforms known to the service, in no particular order
[[nodiscard]] std::span<const Platform> listPlatforms();

/// @param extension The file extension (without the dot) to look up the platform for
/// @return The platform ID corresponding to the given file extension, or PLATFORM_ID_UNKNOWN if no platform is found
[[nodiscard]] int platformIdForExtension(const std::string &extension);

/// @param rcConsoleId The RetroAchievements console ID to look up the platform for
/// @return The platform ID corresponding to the given RetroAchievements console ID, or PLATFORM_ID_UNKNOWN if no
/// platform is found
[[nodiscard]] int platformIdForRcConsole(int rcConsoleId);

[[nodiscard]] int rcConsoleIdForPlatform(int platformId);

}