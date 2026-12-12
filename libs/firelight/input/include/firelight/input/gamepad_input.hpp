#pragma once

#include <array>
#include <optional>
#include <string_view>

namespace firelight::input {
enum GamepadInput {
  SouthFace = 0,         // RETRO_DEVICE_ID_JOYPAD_B
  WestFace = 1,          // RETRO_DEVICE_ID_JOYPAD_Y
  Select = 2,            // RETRO_DEVICE_ID_JOYPAD_SELECT
  Start = 3,             // RETRO_DEVICE_ID_JOYPAD_START
  DpadUp = 4,            // RETRO_DEVICE_ID_JOYPAD_UP
  DpadDown = 5,          // RETRO_DEVICE_ID_JOYPAD_DOWN
  DpadLeft = 6,          // RETRO_DEVICE_ID_JOYPAD_LEFT
  DpadRight = 7,         // RETRO_DEVICE_ID_JOYPAD_RIGHT
  EastFace = 8,          // RETRO_DEVICE_ID_JOYPAD_A
  NorthFace = 9,         // RETRO_DEVICE_ID_JOYPAD_X
  LeftBumper = 10,       // RETRO_DEVICE_ID_JOYPAD_L
  RightBumper = 11,      // RETRO_DEVICE_ID_JOYPAD_R
  LeftTrigger = 12,      // RETRO_DEVICE_ID_JOYPAD_L2
  RightTrigger = 13,     // RETRO_DEVICE_ID_JOYPAD_R2
  L3 = 14,               // RETRO_DEVICE_ID_JOYPAD_L3
  R3 = 15,               // RETRO_DEVICE_ID_JOYPAD_R3
  LeftStickUp = 256,     // RETRO_DEVICE_ID_JOYPAD_MASK | 0
  LeftStickDown = 257,   // RETRO_DEVICE_ID_JOYPAD_MASK | 1
  LeftStickLeft = 258,   // RETRO_DEVICE_ID_JOYPAD_MASK | 2
  LeftStickRight = 259,  // RETRO_DEVICE_ID_JOYPAD_MASK | 3
  RightStickUp = 260,    // RETRO_DEVICE_ID_JOYPAD_MASK | 4
  RightStickDown = 261,  // RETRO_DEVICE_ID_JOYPAD_MASK | 5
  RightStickLeft = 262,  // RETRO_DEVICE_ID_JOYPAD_MASK | 6
  RightStickRight = 263, // RETRO_DEVICE_ID_JOYPAD_MASK | 7
  None = 264,            // RETRO_DEVICE_ID_JOYPAD_MASK | 8
  Home = 265,
};

inline const std::array<GamepadInput, 16> &modifierCandidates() {
  static constexpr std::array CANDIDATES = {
      SouthFace, EastFace, WestFace, NorthFace, LeftBumper, RightBumper, LeftTrigger, RightTrigger,
      L3,        R3,       Select,   Start,     DpadUp,     DpadDown,    DpadLeft,    DpadRight};
  return CANDIDATES;
}

// Resolves the name a shipped data file uses for an input (data/shortcuts.json writes "R3", not 15)
std::optional<GamepadInput> gamepadInputFromName(std::string_view name);

// Device-neutral display name for an input (e.g. "South Face", "D-Pad Up")
// Platforms provide their own per-button labels ("A", "B", …) in their
// controller definitions; this is the generic fallback used by input UIs
inline const char *displayName(const GamepadInput input) {
  switch (input) {
  case SouthFace:
    return "South Face";
  case EastFace:
    return "East Face";
  case WestFace:
    return "West Face";
  case NorthFace:
    return "North Face";
  case LeftBumper:
    return "Left Bumper";
  case RightBumper:
    return "Right Bumper";
  case LeftTrigger:
    return "Left Trigger";
  case RightTrigger:
    return "Right Trigger";
  case L3:
    return "L3";
  case R3:
    return "R3";
  case Start:
    return "Start";
  case Select:
    return "Select";
  case DpadUp:
    return "D-Pad Up";
  case DpadDown:
    return "D-Pad Down";
  case DpadLeft:
    return "D-Pad Left";
  case DpadRight:
    return "D-Pad Right";
  case LeftStickUp:
    return "Left Stick Up";
  case LeftStickDown:
    return "Left Stick Down";
  case LeftStickLeft:
    return "Left Stick Left";
  case LeftStickRight:
    return "Left Stick Right";
  case RightStickUp:
    return "Right Stick Up";
  case RightStickDown:
    return "Right Stick Down";
  case RightStickLeft:
    return "Right Stick Left";
  case RightStickRight:
    return "Right Stick Right";
  default:
    return "Unknown";
  }
}
} // namespace firelight::input
