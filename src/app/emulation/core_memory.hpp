#pragma once

#include <firelight/achievements/core_memory.hpp>
#include <firelight/libretro/icore.hpp>

namespace firelight::emulation {

class CoreMemory final : public achievements::ICoreMemory {
public:
  explicit CoreMemory(::libretro::ICore &core) : m_core(core) {}

  [[nodiscard]] void *memoryData(const unsigned id) const override { return m_core.getMemoryData(id); }

  [[nodiscard]] std::size_t memorySize(const unsigned id) const override { return m_core.getMemorySize(id); }

  [[nodiscard]] const retro_memory_map *memoryMap() const override { return m_core.getMemoryMap(); }

private:
  ::libretro::ICore &m_core;
};

} // namespace firelight::emulation
