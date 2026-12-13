#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace firelight::input {

/// A physical key, named for what it prints on a US keyboard. Values are USB HID usage ids, the same numbers SDL
/// uses for scancodes, so they stay stable in saved data
enum class Key : uint16_t {
  A = 4,
  B,
  C,
  D,
  E,
  F,
  G,
  H,
  I,
  J,
  K,
  L,
  M,
  N,
  O,
  P,
  Q,
  R,
  S,
  T,
  U,
  V,
  W,
  X,
  Y,
  Z,
  Digit1 = 30,
  Digit2,
  Digit3,
  Digit4,
  Digit5,
  Digit6,
  Digit7,
  Digit8,
  Digit9,
  Digit0,
  Return = 40,
  Escape,
  Backspace,
  Tab,
  Space,
  Minus,
  Equals,
  LeftBracket,
  RightBracket,
  Backslash,
  Semicolon = 51,
  Apostrophe,
  Grave,
  Comma,
  Period,
  Slash,
  CapsLock,
  F1 = 58,
  F2,
  F3,
  F4,
  F5,
  F6,
  F7,
  F8,
  F9,
  F10,
  F11,
  F12,
  PrintScreen = 70,
  ScrollLock,
  Pause,
  Insert,
  Home,
  PageUp,
  Delete,
  End,
  PageDown,
  Right,
  Left,
  Down,
  Up,
  NumLock = 83,
  KeypadDivide,
  KeypadMultiply,
  KeypadMinus,
  KeypadPlus,
  KeypadEnter,
  Keypad1,
  Keypad2,
  Keypad3,
  Keypad4,
  Keypad5,
  Keypad6,
  Keypad7,
  Keypad8,
  Keypad9,
  Keypad0,
  KeypadPeriod,
  NonUsBackslash = 100,
  Menu,
  KeypadEquals = 103,
  LeftCtrl = 224,
  LeftShift,
  LeftAlt,
  LeftMeta,
  RightCtrl,
  RightShift,
  RightAlt,
  RightMeta,
};

[[nodiscard]] std::string_view keyName(Key key);
[[nodiscard]] std::optional<Key> keyFromName(std::string_view name);

[[nodiscard]] std::string keyLabel(Key key);

[[nodiscard]] std::optional<Key> keyFromNative(uint32_t nativeScanCode, uint32_t nativeVirtualKey);

[[nodiscard]] std::optional<Key> keyFromWindowsScanCode(uint32_t scanCode);
[[nodiscard]] std::optional<Key> keyFromLinuxKeycode(uint32_t keycode);
[[nodiscard]] std::optional<Key> keyFromMacVirtualKey(uint32_t virtualKey);

} // namespace firelight::input
