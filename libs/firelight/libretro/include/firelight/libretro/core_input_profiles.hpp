#pragma once

#include "core_input_profile.hpp"

#include <optional>
#include <string_view>

namespace firelight::libretro {

[[nodiscard]] CoreInputProfile gambatteInputProfile();

[[nodiscard]] std::optional<CoreInputProfile> inputProfileForCore(std::string_view coreName);

} // namespace firelight::libretro
