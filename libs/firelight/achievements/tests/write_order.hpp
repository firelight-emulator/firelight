#pragma once

#include <atomic>
#include <cstdint>

namespace firelight::achievements {

inline int64_t nextWriteOrder() {
  static std::atomic<int64_t> order{0};
  return ++order;
}

} // namespace firelight::achievements
