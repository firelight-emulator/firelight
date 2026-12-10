#pragma once

#include <firelight/controls/layout.hpp>

#include <cstdint>
#include <span>

namespace firelight::controls {

/// The current state of the controls for one port. The layout tells you how to interpret the values list
///
/// Values depend on the control type
/// - Buttons: 0 or 1
/// - Sticks, Axes, Pointers: -32767 to 32767 (+Y down, +X right)
/// - Relative: movement since the last poll
struct ControllerFrame {
  const ControllerLayout *layout = nullptr; /// Nothing plugged in if nullptr
  std::span<const int16_t> values;
};

/// Provides the current state of controller inputs to the emulator
class IControllerInput {
public:
  virtual ~IControllerInput() = default;

  /// Polls the current state of all ports and stores it
  virtual void poll() = 0;

  /// Gets the most recently polled state of a port's input
  [[nodiscard]] virtual ControllerFrame getFrame(int port) const = 0;
};

} // namespace firelight::controls
