#pragma once
#include <firelight/input/shortcut_action.hpp>

#include <map>
#include <mutex>
#include <vector>

namespace firelight::input {
class IGamepad;

/// Detects shortcut triggers from raw device input and publishes ShortcutEvents via EventDispatcher
class ShortcutEngine {
public:
  void setContext(int scope);
  [[nodiscard]] int context() const;

  void onInput(int playerIndex, IGamepad *device, const BindingSet &bindings, int code, bool pressed);

  void forgetDevice(IGamepad *device);

  [[nodiscard]] bool hotkeysEnabled(IGamepad *device) const;
  void setHotkeysEnabled(IGamepad *device, bool enabled);

  void setOnlyPlayerOneHotkeys(bool onlyPlayerOne);

private:
  [[nodiscard]] bool isSourceSatisfied(IGamepad *device, const InputSource &source) const;
  [[nodiscard]] std::vector<ShortcutEvent> endActiveHolds(IGamepad *device);

  mutable std::mutex m_mutex;
  int m_context = ScopeInMenu;
  bool m_onlyPlayerOneHotkeys = false;
  std::map<IGamepad *, std::map<int, bool>> m_held;
  std::map<IGamepad *, std::map<ShortcutId, bool>> m_satisfied;
  std::map<IGamepad *, std::map<ShortcutId, int>> m_activeHoldPlayers;
  std::map<IGamepad *, bool> m_hotkeysDisabled;
};

} // namespace firelight::input
