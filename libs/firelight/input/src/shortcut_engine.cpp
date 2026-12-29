#include "firelight/event_dispatcher.hpp"

#include <firelight/input/igamepad.hpp>
#include <firelight/input/shortcut_engine.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <algorithm>
#include <vector>

namespace firelight::input {

void ShortcutEngine::setContext(const int scope) {
  std::lock_guard lock(m_mutex);
  m_context = scope;

  for (const auto &[device, held] : m_held) {
    device->clearSuppressed();
  }
}

int ShortcutEngine::context() const {
  std::lock_guard lock(m_mutex);
  return m_context;
}

bool ShortcutEngine::hotkeysEnabled(IGamepad *device) const {
  std::lock_guard lock(m_mutex);
  const auto it = m_hotkeysDisabled.find(device);
  return it == m_hotkeysDisabled.end() || !it->second;
}

void ShortcutEngine::setHotkeysEnabled(IGamepad *device, const bool enabled) {
  std::vector<ShortcutEvent> ended;
  {
    std::lock_guard lock(m_mutex);
    m_hotkeysDisabled[device] = !enabled;
    if (!enabled) {
      device->clearSuppressed();
      ended = endActiveHolds(device);
    }
  }

  for (const auto &event : ended) {
    EventDispatcher::instance().publish(event);
  }
}

void ShortcutEngine::setOnlyPlayerOneHotkeys(const bool onlyPlayerOne) {
  std::lock_guard lock(m_mutex);
  m_onlyPlayerOneHotkeys = onlyPlayerOne;
}

void ShortcutEngine::forgetDevice(IGamepad *device) {
  std::vector<ShortcutEvent> ended;
  {
    std::lock_guard lock(m_mutex);
    device->clearSuppressed();
    m_held.erase(device);
    m_satisfied.erase(device);
    ended = endActiveHolds(device);
  }

  for (const auto &event : ended) {
    EventDispatcher::instance().publish(event);
  }
}

std::vector<ShortcutEvent> ShortcutEngine::endActiveHolds(IGamepad *device) {
  std::vector<ShortcutEvent> events;
  for (const auto &[id, playerIndex] : m_activeHoldPlayers[device]) {
    events.push_back(ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = ShortcutPhase::Ended});
  }

  m_activeHoldPlayers.erase(device);
  return events;
}

bool ShortcutEngine::isSourceSatisfied(IGamepad *device, const InputSource &source) const {
  if (source.type == SourceType::None) {
    return false;
  }
  const auto devIt = m_held.find(device);
  if (devIt == m_held.end()) {
    return false;
  }
  const auto &held = devIt->second;
  const auto isHeld = [&held](const int code) {
    const auto it = held.find(code);
    return it != held.end() && it->second;
  };

  if (!isHeld(source.code)) {
    return false;
  }
  for (const auto mod : source.modifiers) {
    if (!isHeld(mod)) {
      return false;
    }
  }
  return true;
}

void ShortcutEngine::onInput(const int playerIndex, IGamepad *device, const BindingSet &bindings, const int code,
                             const bool pressed) {
  if (!device) {
    return;
  }

  std::vector<ShortcutEvent> events;
  std::vector<HotkeysToggledEvent> toggles;
  {
    std::lock_guard lock(m_mutex);
    m_held[device][code] = pressed;

    if (!pressed) {
      device->unsuppress(code);
    }

    const bool disabled = m_hotkeysDisabled[device];

    const auto canFireNow = [&](const ShortcutAction &action) {
      const bool playerAllowed = !m_onlyPlayerOneHotkeys || playerIndex <= 0 || action.id == TOGGLE_HOTKEYS_ID;
      return playerAllowed && (action.scope & m_context) != 0;
    };

    size_t mostModifiers = 0;
    for (const auto &action : ShortcutRegistry::instance().listActions()) {
      const auto bound = bindings.find(shortcutTarget(action.id));
      if (!pressed || bound == bindings.end() || action.disabled || (disabled && action.id != TOGGLE_HOTKEYS_ID) ||
          !canFireNow(action)) {
        continue;
      }

      for (const auto &binding : bound->second) {
        if (binding.source.code == code && isSourceSatisfied(device, binding.source)) {
          mostModifiers = std::max(mostModifiers, binding.source.modifiers.size());
        }
      }
    }

    for (const auto &action : ShortcutRegistry::instance().listActions()) {
      const auto &id = action.id;
      const auto bound = bindings.find(shortcutTarget(id));
      if (action.disabled || (disabled && id != TOGGLE_HOTKEYS_ID)) {
        continue;
      }

      bool &previous = m_satisfied[device][id];
      bool satisfied = false;
      int satisfiedBy = -1;
      for (const auto &binding : bound == bindings.end() ? std::vector<Binding>{} : bound->second) {

        // Makes sure to pick the longest binding so something like "Select+Start" doesn't trigger another shortcut
        // that only has "Start", etc
        const bool canStart = pressed && binding.source.code == code && binding.source.modifiers.size() >= mostModifiers;
        if ((previous || canStart) && isSourceSatisfied(device, binding.source)) {
          satisfied = true;
          satisfiedBy = binding.source.code;
          break;
        }
      }

      if (satisfied == previous) {
        continue;
      }

      const bool rising = satisfied && !previous;
      previous = satisfied;

      const bool canFire = canFireNow(action);

      if (rising && canFire) {
        device->suppress(satisfiedBy);
      }

      switch (action.activation) {
      case ActivationType::Press:
        if (rising && canFire) {
          if (id == TOGGLE_HOTKEYS_ID) {
            m_hotkeysDisabled[device] = !disabled;
            if (!disabled) {
              device->clearSuppressed();
            }
            toggles.push_back(HotkeysToggledEvent{.playerIndex = playerIndex, .enabled = disabled});
          }
          events.push_back(ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = ShortcutPhase::Started});
        }
        break;

      case ActivationType::Hold: {
        auto &holdPlayers = m_activeHoldPlayers[device];
        if (rising && canFire) {
          holdPlayers[id] = playerIndex;
          events.push_back(ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = ShortcutPhase::Started});
        } else if (!satisfied && holdPlayers.contains(id)) {
          events.push_back(ShortcutEvent{.playerIndex = holdPlayers[id], .id = id, .phase = ShortcutPhase::Ended});
          holdPlayers.erase(id);
        }
        break;
      }
      }
    }

    if (!disabled && m_hotkeysDisabled[device]) {
      const auto ended = endActiveHolds(device);
      events.insert(events.end(), ended.begin(), ended.end());
    }
  }

  auto &dispatcher = EventDispatcher::instance();
  for (const auto &toggle : toggles) {
    EventDispatcher::instance().publish(toggle);
  }
  for (const auto &event : events) {
    dispatcher.publish(event);
  }
}

} // namespace firelight::input
