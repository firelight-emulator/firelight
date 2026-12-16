#pragma once
#include <cstddef>

struct retro_memory_map;

namespace firelight::achievements {
class ICoreMemory {
public:
  virtual ~ICoreMemory() = default;

  /// id is a RETRO_MEMORY_*, sent by the rc_libretro stuff
  [[nodiscard]] virtual void *memoryData(unsigned id) const = 0;
  [[nodiscard]] virtual std::size_t memorySize(unsigned id) const = 0;
  [[nodiscard]] virtual const retro_memory_map *memoryMap() const = 0;
};
} // namespace firelight::achievements
