#pragma once

#include "emulator_controller.hpp"

#include <firelight/input/shortcut_action.hpp>

#include <functional>
#include <string>

namespace firelight::emulation {

class ShortcutActions {
public:
  struct Intents {
    std::function<void()> openQuickMenu;
    std::function<void()> openRewindMenu;
    std::function<void()> toggleFullscreen;
    std::function<void()> resetGame;
    std::function<void(const std::string &)> notify;
  };

  ShortcutActions(std::function<bool()> hardcoreModeActive, Intents intents);

  void setController(IEmulatorController *controller);

  void setIntents(Intents intents) { m_intents = std::move(intents); }

  void handle(const input::ShortcutId &id, input::ShortcutPhase phase);

  [[nodiscard]] int suspendPointSlot() const { return m_suspendPointSlot; }

private:
  void beginHold(const input::ShortcutId &id, float multiplier);
  void endHold(const input::ShortcutId &id);
  void stepSpeed(bool faster);
  void setSuspendPointSlot(int slot);
  void notify(const std::string &message) const;
  [[nodiscard]] static std::string speedLabel(float multiplier);

  [[nodiscard]] bool isHardcore() const;
  [[nodiscard]] bool blockedByHardcore(const input::ShortcutId &id) const;

  std::function<bool()> m_hardcoreModeActive;
  Intents m_intents;

  IEmulatorController *m_controller = nullptr;

  int m_suspendPointSlot = 1;
  float m_speedBeforeHold = 1.0f;
  input::ShortcutId m_activeSpeedHold;
};

} // namespace firelight::emulation
