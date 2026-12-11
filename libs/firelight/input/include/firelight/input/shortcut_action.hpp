#pragma once
#include <firelight/input/input_source.hpp>

#include <string>
#include <vector>

namespace firelight::input {

/// Stable id
using ShortcutId = std::string;

inline constexpr auto TOGGLE_HOTKEYS_ID = "toggle_hotkeys";

enum class ActivationType {
  Press, // fires once on the rising edge
  Hold,  // active while held (Started on press, Ended on release)
};

// Where a shortcut is allowed to fire
enum ShortcutScope {
  ScopeInGame = 1,
  ScopeInMenu = 2,
  ScopeAlways = ScopeInGame | ScopeInMenu,
};

struct ShortcutAction {
  ShortcutId id;
  std::string displayName;
  std::string category;
  ActivationType activation = ActivationType::Press;
  int scope = ScopeInGame;
};

enum class ShortcutPhase { Started, Ended };

struct ShortcutEvent {
  int playerIndex = -1;
  ShortcutId id;
  ShortcutPhase phase = ShortcutPhase::Started;
};

struct HotkeysToggledEvent {
  int playerIndex = -1;
  bool enabled = true;
};

} // namespace firelight::input
