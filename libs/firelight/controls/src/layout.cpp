#include <firelight/controls/layout.hpp>

namespace firelight::controls {
namespace {

std::vector<Part> partsOf(const platforms::ControlKind kind) {
  switch (kind) {
  case platforms::ControlKind::Button:
  case platforms::ControlKind::Axis:
    return {Part::Value};
  case platforms::ControlKind::Stick:
  case platforms::ControlKind::Relative:
    return {Part::X, Part::Y};
  case platforms::ControlKind::Pointer:
    return {Part::X, Part::Y, Part::OnScreen};
  }

  return {};
}

} // namespace

ControllerLayout::ControllerLayout(const platforms::ControllerType &type) : m_type(type.typeId) {
  for (const auto &control : type.controls) {
    for (const auto part : partsOf(control.kind)) {
      m_values.push_back({control.id, part, control.kind});
    }
  }
}

std::optional<uint16_t> ControllerLayout::indexOf(const platforms::ControlId &control, const Part part) const {
  for (std::size_t i = 0; i < m_values.size(); ++i) {
    if (m_values[i].control == control && m_values[i].part == part) {
      return static_cast<uint16_t>(i);
    }
  }

  return std::nullopt;
}

LayoutRegistry::LayoutRegistry(const std::span<const platforms::ControllerType> types) {
  for (const auto &type : types) {
    m_layouts.try_emplace(type.typeId, type);
  }
}

const ControllerLayout *LayoutRegistry::find(const platforms::ControllerTypeId &type) const {
  const auto it = m_layouts.find(type);
  return it == m_layouts.end() ? nullptr : &it->second;
}

} // namespace firelight::controls
