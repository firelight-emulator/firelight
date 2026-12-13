#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/libretro/gambatte_input_profile.hpp>

namespace firelight::libretro {

std::optional<CoreInputProfile> inputProfileForCore(const std::string_view coreName) {
  if (coreName == "gambatte_libretro") {
    return gambatteInputProfile();
  }
  return std::nullopt;
}

} // namespace firelight::libretro
