#pragma once

#include <compare>
#include <cstdint>
#include <string>

namespace firelight::platforms {

enum class ControlKind : uint8_t {
  Button,
  Axis,
  Stick,
  Pointer,  // absolute position such as a touch screen or light gun aim
  Relative, // movement such as a mouse
};

/// Unique only within its controller type. This gets stored as part of mappings
struct ControlId {
  std::string value;
  auto operator<=>(const ControlId &) const = default;
};

struct Control {
  ControlId id;
  std::string label;
  ControlKind kind = ControlKind::Button;
};

} // namespace firelight::platforms
