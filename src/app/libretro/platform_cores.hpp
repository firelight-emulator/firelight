#pragma once

#include <string>

namespace firelight::libretro {

/// @param platformId The platform to look up
/// @return The libretro core Firelight runs for this platform, or "" if it has none. This is the core library's base
///   name (e.g. "gambatte_libretro"), which is also the key the settings catalog files a core's settings under
[[nodiscard]] std::string coreNameForPlatform(int platformId);

} // namespace firelight::libretro
