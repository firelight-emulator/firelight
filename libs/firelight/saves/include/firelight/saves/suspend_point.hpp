#pragma once

#include "firelight/image.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace firelight::saves {
inline constexpr int MAX_NUM_SUSPEND_POINTS = 16;
}

struct SuspendPoint {
  std::string contentHash;
  std::vector<uint8_t> state;
  std::vector<uint8_t> retroachievementsState;
  long long timestamp = 0;
  firelight::Image image;
  bool locked = false;
  int saveSlot = 0;
};
