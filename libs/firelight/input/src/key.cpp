#include <firelight/input/key_table.hpp>

#include <array>

namespace firelight::input {

namespace {
constexpr auto NONE = NO_NATIVE_CODE;

// clang-format off
constexpr std::array KEYS = {
    //     key                  name              label            Windows  evdev  macOS
    KeyRow{Key::A,              "A",              "A",              0x1E,    30,   0x00},
    KeyRow{Key::B,              "B",              "B",              0x30,    48,   0x0B},
    KeyRow{Key::C,              "C",              "C",              0x2E,    46,   0x08},
    KeyRow{Key::D,              "D",              "D",              0x20,    32,   0x02},
    KeyRow{Key::E,              "E",              "E",              0x12,    18,   0x0E},
    KeyRow{Key::F,              "F",              "F",              0x21,    33,   0x03},
    KeyRow{Key::G,              "G",              "G",              0x22,    34,   0x05},
    KeyRow{Key::H,              "H",              "H",              0x23,    35,   0x04},
    KeyRow{Key::I,              "I",              "I",              0x17,    23,   0x22},
    KeyRow{Key::J,              "J",              "J",              0x24,    36,   0x26},
    KeyRow{Key::K,              "K",              "K",              0x25,    37,   0x28},
    KeyRow{Key::L,              "L",              "L",              0x26,    38,   0x25},
    KeyRow{Key::M,              "M",              "M",              0x32,    50,   0x2E},
    KeyRow{Key::N,              "N",              "N",              0x31,    49,   0x2D},
    KeyRow{Key::O,              "O",              "O",              0x18,    24,   0x1F},
    KeyRow{Key::P,              "P",              "P",              0x19,    25,   0x23},
    KeyRow{Key::Q,              "Q",              "Q",              0x10,    16,   0x0C},
    KeyRow{Key::R,              "R",              "R",              0x13,    19,   0x0F},
    KeyRow{Key::S,              "S",              "S",              0x1F,    31,   0x01},
    KeyRow{Key::T,              "T",              "T",              0x14,    20,   0x11},
    KeyRow{Key::U,              "U",              "U",              0x16,    22,   0x20},
    KeyRow{Key::V,              "V",              "V",              0x2F,    47,   0x09},
    KeyRow{Key::W,              "W",              "W",              0x11,    17,   0x0D},
    KeyRow{Key::X,              "X",              "X",              0x2D,    45,   0x07},
    KeyRow{Key::Y,              "Y",              "Y",              0x15,    21,   0x10},
    KeyRow{Key::Z,              "Z",              "Z",              0x2C,    44,   0x06},
    KeyRow{Key::Digit1,         "Digit1",         "1",              0x02,     2,   0x12},
    KeyRow{Key::Digit2,         "Digit2",         "2",              0x03,     3,   0x13},
    KeyRow{Key::Digit3,         "Digit3",         "3",              0x04,     4,   0x14},
    KeyRow{Key::Digit4,         "Digit4",         "4",              0x05,     5,   0x15},
    KeyRow{Key::Digit5,         "Digit5",         "5",              0x06,     6,   0x17},
    KeyRow{Key::Digit6,         "Digit6",         "6",              0x07,     7,   0x16},
    KeyRow{Key::Digit7,         "Digit7",         "7",              0x08,     8,   0x1A},
    KeyRow{Key::Digit8,         "Digit8",         "8",              0x09,     9,   0x1C},
    KeyRow{Key::Digit9,         "Digit9",         "9",              0x0A,    10,   0x19},
    KeyRow{Key::Digit0,         "Digit0",         "0",              0x0B,    11,   0x1D},
    KeyRow{Key::Return,         "Return",         "Enter",          0x1C,    28,   0x24},
    KeyRow{Key::Escape,         "Escape",         "Esc",            0x01,     1,   0x35},
    KeyRow{Key::Backspace,      "Backspace",      "Backspace",      0x0E,    14,   0x33},
    KeyRow{Key::Tab,            "Tab",            "Tab",            0x0F,    15,   0x30},
    KeyRow{Key::Space,          "Space",          "Space",          0x39,    57,   0x31},
    KeyRow{Key::Minus,          "Minus",          "-",              0x0C,    12,   0x1B},
    KeyRow{Key::Equals,         "Equals",         "=",              0x0D,    13,   0x18},
    KeyRow{Key::LeftBracket,    "LeftBracket",    "[",              0x1A,    26,   0x21},
    KeyRow{Key::RightBracket,   "RightBracket",   "]",              0x1B,    27,   0x1E},
    KeyRow{Key::Backslash,      "Backslash",      "\\",             0x2B,    43,   0x2A},
    KeyRow{Key::Semicolon,      "Semicolon",      ";",              0x27,    39,   0x29},
    KeyRow{Key::Apostrophe,     "Apostrophe",     "'",              0x28,    40,   0x27},
    KeyRow{Key::Grave,          "Grave",          "`",              0x29,    41,   0x32},
    KeyRow{Key::Comma,          "Comma",          ",",              0x33,    51,   0x2B},
    KeyRow{Key::Period,         "Period",         ".",              0x34,    52,   0x2F},
    KeyRow{Key::Slash,          "Slash",          "/",              0x35,    53,   0x2C},
    KeyRow{Key::CapsLock,       "CapsLock",       "Caps Lock",      0x3A,    58,   0x39},
    KeyRow{Key::F1,             "F1",             "F1",             0x3B,    59,   0x7A},
    KeyRow{Key::F2,             "F2",             "F2",             0x3C,    60,   0x78},
    KeyRow{Key::F3,             "F3",             "F3",             0x3D,    61,   0x63},
    KeyRow{Key::F4,             "F4",             "F4",             0x3E,    62,   0x76},
    KeyRow{Key::F5,             "F5",             "F5",             0x3F,    63,   0x60},
    KeyRow{Key::F6,             "F6",             "F6",             0x40,    64,   0x61},
    KeyRow{Key::F7,             "F7",             "F7",             0x41,    65,   0x62},
    KeyRow{Key::F8,             "F8",             "F8",             0x42,    66,   0x64},
    KeyRow{Key::F9,             "F9",             "F9",             0x43,    67,   0x65},
    KeyRow{Key::F10,            "F10",            "F10",            0x44,    68,   0x6D},
    KeyRow{Key::F11,            "F11",            "F11",            0x57,    87,   0x67},
    KeyRow{Key::F12,            "F12",            "F12",            0x58,    88,   0x6F},
    KeyRow{Key::PrintScreen,    "PrintScreen",    "Print Screen",   0xE037,  99,   NONE},
    KeyRow{Key::ScrollLock,     "ScrollLock",     "Scroll Lock",    0x46,    70,   NONE},
    // Windows reports Pause without the extended flag and Num Lock with it
    KeyRow{Key::Pause,          "Pause",          "Pause",          0x45,   119,   NONE},
    KeyRow{Key::Insert,         "Insert",         "Insert",         0xE052, 110,   0x72},
    KeyRow{Key::Home,           "Home",           "Home",           0xE047, 102,   0x73},
    KeyRow{Key::PageUp,         "PageUp",         "Page Up",        0xE049, 104,   0x74},
    KeyRow{Key::Delete,         "Delete",         "Delete",         0xE053, 111,   0x75},
    KeyRow{Key::End,            "End",            "End",            0xE04F, 107,   0x77},
    KeyRow{Key::PageDown,       "PageDown",       "Page Down",      0xE051, 109,   0x79},
    KeyRow{Key::Right,          "Right",          "Right",          0xE04D, 106,   0x7C},
    KeyRow{Key::Left,           "Left",           "Left",           0xE04B, 105,   0x7B},
    KeyRow{Key::Down,           "Down",           "Down",           0xE050, 108,   0x7D},
    KeyRow{Key::Up,             "Up",             "Up",             0xE048, 103,   0x7E},
    KeyRow{Key::NumLock,        "NumLock",        "Num Lock",       0xE045,  69,   0x47},
    KeyRow{Key::KeypadDivide,   "KeypadDivide",   "Num /",          0xE035,  98,   0x4B},
    KeyRow{Key::KeypadMultiply, "KeypadMultiply", "Num *",          0x37,    55,   0x43},
    KeyRow{Key::KeypadMinus,    "KeypadMinus",    "Num -",          0x4A,    74,   0x4E},
    KeyRow{Key::KeypadPlus,     "KeypadPlus",     "Num +",          0x4E,    78,   0x45},
    KeyRow{Key::KeypadEnter,    "KeypadEnter",    "Num Enter",      0xE01C,  96,   0x4C},
    KeyRow{Key::Keypad1,        "Keypad1",        "Num 1",          0x4F,    79,   0x53},
    KeyRow{Key::Keypad2,        "Keypad2",        "Num 2",          0x50,    80,   0x54},
    KeyRow{Key::Keypad3,        "Keypad3",        "Num 3",          0x51,    81,   0x55},
    KeyRow{Key::Keypad4,        "Keypad4",        "Num 4",          0x4B,    75,   0x56},
    KeyRow{Key::Keypad5,        "Keypad5",        "Num 5",          0x4C,    76,   0x57},
    KeyRow{Key::Keypad6,        "Keypad6",        "Num 6",          0x4D,    77,   0x58},
    KeyRow{Key::Keypad7,        "Keypad7",        "Num 7",          0x47,    71,   0x59},
    KeyRow{Key::Keypad8,        "Keypad8",        "Num 8",          0x48,    72,   0x5B},
    KeyRow{Key::Keypad9,        "Keypad9",        "Num 9",          0x49,    73,   0x5C},
    KeyRow{Key::Keypad0,        "Keypad0",        "Num 0",          0x52,    82,   0x52},
    KeyRow{Key::KeypadPeriod,   "KeypadPeriod",   "Num .",          0x53,    83,   0x41},
    KeyRow{Key::NonUsBackslash, "NonUsBackslash", "\\ (ISO)",       0x56,    86,   0x0A},
    KeyRow{Key::Menu,           "Menu",           "Menu",           0xE05D, 127,   NONE},
    KeyRow{Key::KeypadEquals,   "KeypadEquals",   "Num =",          0x59,   117,   0x51},
    KeyRow{Key::LeftCtrl,       "LeftCtrl",       "Left Ctrl",      0x1D,    29,   0x3B},
    KeyRow{Key::LeftShift,      "LeftShift",      "Left Shift",     0x2A,    42,   0x38},
    KeyRow{Key::LeftAlt,        "LeftAlt",        "Left Alt",       0x38,    56,   0x3A},
    KeyRow{Key::LeftMeta,       "LeftMeta",       "Left Meta",      0xE05B, 125,   0x37},
    KeyRow{Key::RightCtrl,      "RightCtrl",      "Right Ctrl",     0xE01D,  97,   0x3E},
    KeyRow{Key::RightShift,     "RightShift",     "Right Shift",    0x36,    54,   0x3C},
    KeyRow{Key::RightAlt,       "RightAlt",       "Right Alt",      0xE038, 100,   0x3D},
    KeyRow{Key::RightMeta,      "RightMeta",      "Right Meta",     0xE05C, 126,   0x36},
};
// clang-format on

const KeyRow *rowFor(const Key key) {
  for (const auto &row : KEYS) {
    if (row.key == key) {
      return &row;
    }
  }
  return nullptr;
}

template <typename Column> std::optional<Key> findBy(const uint32_t code, Column column) {
  if (code == NONE) {
    return std::nullopt;
  }
  for (const auto &row : KEYS) {
    if (row.*column == code) {
      return row.key;
    }
  }
  return std::nullopt;
}
} // namespace

std::span<const KeyRow> keyTable() { return KEYS; }

std::string_view keyName(const Key key) {
  const auto row = rowFor(key);
  return row ? row->name : "";
}

std::optional<Key> keyFromName(const std::string_view name) {
  for (const auto &row : KEYS) {
    if (row.name == name) {
      return row.key;
    }
  }
  return std::nullopt;
}

std::string keyLabel(const Key key) {
  const auto row = rowFor(key);
  return row ? row->label : "";
}

std::optional<Key> keyFromWindowsScanCode(const uint32_t scanCode) {
  return findBy(scanCode, &KeyRow::windowsScanCode);
}

std::optional<Key> keyFromLinuxKeycode(const uint32_t keycode) {
  return keycode < 8 ? std::nullopt : findBy(keycode - 8, &KeyRow::linuxEvdev);
}

std::optional<Key> keyFromMacVirtualKey(const uint32_t virtualKey) { return findBy(virtualKey, &KeyRow::macVirtualKey); }

std::optional<Key> keyFromNative(const uint32_t nativeScanCode, const uint32_t nativeVirtualKey) {
#if defined(_WIN32)
  return keyFromWindowsScanCode(nativeScanCode);
#elif defined(__APPLE__)
  return keyFromMacVirtualKey(nativeVirtualKey);
#else
  return keyFromLinuxKeycode(nativeScanCode);
#endif
}

} // namespace firelight::input
