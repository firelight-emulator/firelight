#pragma once
#include <firelight/input/binding.hpp>
#include <firelight/platforms/controller_type.hpp>

#include <string>
#include <vector>

namespace firelight::input {

using ShortcutId = std::string;

inline constexpr auto TOGGLE_HOTKEYS_ID = "toggle_hotkeys";

inline const platforms::ControllerTypeId ANY_CONTROLLER{""};

inline BindTarget shortcutTarget(const ShortcutId &id) { return {platforms::ControlId{"shortcut:" + id}}; }

enum class ActivationType {
  Press,
  Hold,
};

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
  bool disabled = false;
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
