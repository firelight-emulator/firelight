#include "firelight/event_dispatcher.hpp"

#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/igamepad.hpp>
#include <firelight/input/shortcut_engine.hpp>
#include <firelight/input/shortcut_mapping.hpp>
#include <firelight/input/shortcut_registry.hpp>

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
  std::lock_guard lock(m_mutex);
  m_hotkeysDisabled[device] = !enabled;
  if (!enabled) {
    // Anything this device was withholding goes back to the game immediately;
    // handing the game its inputs is the entire point of turning these off
    device->clearSuppressed();
  }
}

void ShortcutEngine::forgetDevice(IGamepad *device) {
  std::lock_guard lock(m_mutex);
  device->clearSuppressed();
  m_held.erase(device);
  m_satisfied.erase(device);
  m_holdActive.erase(device);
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

void ShortcutEngine::onInput(const int playerIndex, IGamepad *device, const int code, const bool pressed) {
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

    const auto profile = device->getProfile();
    if (!profile) {
      return;
    }
    const auto shortcuts = profile->getShortcutMapping();
    if (!shortcuts) {
      return;
    }

    auto &registry = ShortcutRegistry::instance();

    const bool disabled = m_hotkeysDisabled[device];

    for (const auto &[id, sources] : shortcuts->getAll()) {
      const auto *action = registry.getAction(id);
      if (!action) {
        continue;
      }

      if (disabled && id != TOGGLE_HOTKEYS_ID) {
        continue;
      }

      bool satisfied = false;
      int satisfiedBy = -1;
      for (const auto &source : sources) {
        if (isSourceSatisfied(device, source)) {
          satisfied = true;
          satisfiedBy = source.code;
          break;
        }
      }

      bool &previous = m_satisfied[device][id];
      if (satisfied == previous) {
        continue;
      }
      const bool rising = satisfied && !previous;
      previous = satisfied;

      const bool inScope = (action->scope & m_context) != 0;

      if (rising && inScope) {
        device->suppress(satisfiedBy);
      }

      switch (action->activation) {
      case ActivationType::Press:
        if (rising && inScope) {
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
        bool &active = m_holdActive[device][id];
        if (rising && inScope) {
          active = true;
          events.push_back(ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = ShortcutPhase::Started});
        } else if (!satisfied && active) {
          active = false;
          events.push_back(ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = ShortcutPhase::Ended});
        }
        break;
      }
      }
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
