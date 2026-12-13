#pragma once

#include "analog_settings.hpp"
#include "evaluate.hpp"

namespace firelight::input {

/// Applies the profile's deadzones and curves to a device's sticks and triggers, in place
void shapeSticks(DeviceState &state, const AnalogSettings &settings);

} // namespace firelight::input
