#pragma once
#include <firelight/platforms/platform.hpp>

#include <span>
#include <string>

namespace firelight::platforms {

[[nodiscard]] const Platform *getPlatform(unsigned id);

[[nodiscard]] std::span<const Platform> listPlatforms();

[[nodiscard]] const ControllerType *findControllerType(const ControllerTypeId &id);

/// Only returns unique controller types so ignores ones that are used on multiple platforms
[[nodiscard]] std::span<const ControllerType> controllerTypes();

/// @param extension The file extension (without the dot) to look up the platform for
/// @return The platform ID corresponding to the given file extension, or PLATFORM_ID_UNKNOWN if no platform is found
[[nodiscard]] int platformIdForExtension(const std::string &extension);

[[nodiscard]] int platformIdForRcConsole(int rcConsoleId);

[[nodiscard]] int rcConsoleIdForPlatform(int platformId);

}