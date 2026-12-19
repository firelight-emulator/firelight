#pragma once

#include <firelight/achievements/core_memory.hpp>

#include <array>
#include <cstdint>
#include <libretro.h>

namespace firelight::achievements {

class FakeCoreMemory final : public ICoreMemory {
public:
  void set(const unsigned address, const uint8_t value) { m_ram.at(address) = value; }

  [[nodiscard]] uint8_t get(const unsigned address) const { return m_ram.at(address); }

  [[nodiscard]] void *memoryData(const unsigned id) const override {
    return id == RETRO_MEMORY_SYSTEM_RAM ? m_ram.data() : nullptr;
  }

  [[nodiscard]] std::size_t memorySize(const unsigned id) const override {
    return id == RETRO_MEMORY_SYSTEM_RAM ? m_ram.size() : 0;
  }

  [[nodiscard]] const retro_memory_map *memoryMap() const override { return nullptr; }

private:
  mutable std::array<uint8_t, 2048> m_ram{};
};

} // namespace firelight::achievements
