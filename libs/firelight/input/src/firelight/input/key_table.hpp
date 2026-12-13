#pragma once

#include <firelight/input/key.hpp>

#include <span>

namespace firelight::input {

inline constexpr uint16_t NO_NATIVE_CODE = 0xFFFF;

struct KeyRow {
  Key key;
  const char *name;
  const char *label;
  uint16_t windowsScanCode; // extended keys have 0xE0 in the high byte, as Qt reports them
  uint16_t linuxEvdev;
  uint16_t macVirtualKey;
};

[[nodiscard]] std::span<const KeyRow> keyTable();

} // namespace firelight::input
