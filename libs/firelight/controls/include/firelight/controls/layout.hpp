#pragma once

#include <firelight/platforms/controller_type.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace firelight::controls {

/// One part of a control's value. A button for example only has one (Value) but something like a stick
/// has multiple (X, Y)
enum class Part : uint8_t { Value, X, Y, OnScreen };

struct ControlValue {
  platforms::ControlId control;
  Part part;
  platforms::ControlKind kind;
};

/// Defines the layout for one controller type. The layout determines the order of the values in an input frame
class ControllerLayout {
public:
  explicit ControllerLayout(const platforms::ControllerType &type);

  [[nodiscard]] const platforms::ControllerTypeId &type() const { return m_type; }

  [[nodiscard]] std::size_t size() const { return m_values.size(); }

  [[nodiscard]] std::optional<uint16_t> indexOf(const platforms::ControlId &control, Part part = Part::Value) const;

  [[nodiscard]] const ControlValue &valueAt(const std::size_t index) const { return m_values.at(index); }

private:
  platforms::ControllerTypeId m_type;
  std::vector<ControlValue> m_values;
};

/// Stores the layout for each controller type
class LayoutRegistry {
public:
  explicit LayoutRegistry(std::span<const platforms::ControllerType> types);

  [[nodiscard]] const ControllerLayout *find(const platforms::ControllerTypeId &type) const;

private:
  std::map<platforms::ControllerTypeId, ControllerLayout> m_layouts;
};

} // namespace firelight::controls
