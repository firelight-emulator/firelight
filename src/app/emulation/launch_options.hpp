#pragma once

#include <optional>

namespace firelight::emulation {

struct LaunchOptions {
  /// Unset uses the entry's active save slot
  std::optional<int> saveSlot;
};

} // namespace firelight::emulation
