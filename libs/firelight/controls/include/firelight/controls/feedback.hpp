#pragma once
#include <cstdint>

namespace firelight::controls {

enum class Motor : uint8_t { Strong, Weak };

class IControllerFeedback {
public:
  virtual ~IControllerFeedback() = default;

  /// TODO: idk if this should stay on until the next call. might add a duration parameter later
  /// Set the rumble for motor on a controller
  virtual void setRumble(int port, Motor motor, uint16_t strength) = 0;

  virtual void stopAllFeedback() = 0;
};

} // namespace firelight::controls
