#pragma once
#include <firelight/input/gamepad_type.hpp>

#include <string>

namespace firelight::input {

struct DeviceIdentifier {
  std::string deviceName;
  DeviceType type = DeviceType::Gamepad;
  int vendorId = 0;
  int productId = 0;
  int productVersion = 0;

  bool operator==(const DeviceIdentifier &) const = default;
};
} // namespace firelight::input
