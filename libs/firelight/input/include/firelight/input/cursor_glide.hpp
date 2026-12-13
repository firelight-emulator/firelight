#pragma once

#include <cstdint>

namespace firelight::input {

// Per-frame cursor delta (+/-32767) for an analog-stick
[[nodiscard]] constexpr int cursorGlideDelta(const int16_t stickAxis, const double stepPerFrame) {
  return static_cast<int>(stickAxis * stepPerFrame);
}

} // namespace firelight::input
