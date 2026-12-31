#include "shortcut_actions.hpp"

#include <firelight/saves/suspend_point.hpp>

#include <algorithm>

namespace firelight::emulation {

namespace {
constexpr float FAST_FORWARD_SPEED = 4.0f;
constexpr float SLOW_MOTION_SPEED = 0.5f;
constexpr float MIN_SPEED = 0.25f;
constexpr float MAX_SPEED = 16.0f;
} // namespace

ShortcutActions::ShortcutActions(std::function<bool()> hardcoreModeActive, Intents intents)
    : m_hardcoreModeActive(std::move(hardcoreModeActive)), m_intents(std::move(intents)) {}

void ShortcutActions::setController(IEmulatorController *controller) {
  m_controller = controller;
  if (!controller) {
    m_activeSpeedHold.clear();
    m_speedBeforeHold = 1.0f;
  }
}

bool ShortcutActions::isHardcore() const { return m_hardcoreModeActive && m_hardcoreModeActive(); }

bool ShortcutActions::blockedByHardcore(const input::ShortcutId &id) const {
  return isHardcore() &&
         (id == "open_rewind_menu" || id == "slow_motion" || id == "load_state" || id == "frame_advance");
}

void ShortcutActions::beginHold(const input::ShortcutId &id, const float multiplier, const int playerIndex) {
  if (!m_controller || !m_activeSpeedHold.empty()) {
    return;
  }
  m_activeSpeedHold = id;
  m_speedHoldPlayer = playerIndex;
  m_speedBeforeHold = m_controller->playbackMultiplier();
  m_controller->setPlaybackMultiplier(multiplier);
  notify("Speed " + speedLabel(multiplier));
}

void ShortcutActions::endHold(const input::ShortcutId &id, const int playerIndex) {
  if (!m_controller || m_activeSpeedHold != id || m_speedHoldPlayer != playerIndex) {
    return;
  }
  m_activeSpeedHold.clear();
  m_controller->setPlaybackMultiplier(m_speedBeforeHold);
  notify("Speed " + speedLabel(m_speedBeforeHold));
}

void ShortcutActions::stepSpeed(const bool faster) {
  if (!m_controller) {
    return;
  }
  const auto current = m_controller->playbackMultiplier();
  const auto next = faster ? current * 2.0f : current / 2.0f;
  // Hardcore allows coming back down from fast forward, but not going slower than normal
  const auto clamped = std::clamp(next, isHardcore() ? 1.0f : MIN_SPEED, MAX_SPEED);
  m_controller->setPlaybackMultiplier(clamped);
  notify("Speed " + speedLabel(clamped));
}

void ShortcutActions::setSuspendPointSlot(const int slot) {
  m_suspendPointSlot = slot < 1 ? saves::MAX_NUM_SUSPEND_POINTS : (slot > saves::MAX_NUM_SUSPEND_POINTS ? 1 : slot);
  notify("Suspend point slot " + std::to_string(m_suspendPointSlot));
}

void ShortcutActions::notify(const std::string &message) const {
  if (m_intents.notify) {
    m_intents.notify(message);
  }
}

std::string ShortcutActions::speedLabel(const float multiplier) {
  auto text = std::to_string(multiplier);
  text.erase(text.find_last_not_of('0') + 1);
  if (text.ends_with('.')) {
    text.pop_back();
  }
  return text + "x";
}

void ShortcutActions::handle(const input::ShortcutId &id, const input::ShortcutPhase phase, const int playerIndex) {
  if (blockedByHardcore(id)) {
    return;
  }

  const bool started = phase == input::ShortcutPhase::Started;

  if (id == "fast_forward") {
    started ? beginHold(id, FAST_FORWARD_SPEED, playerIndex) : endHold(id, playerIndex);
    return;
  }
  if (id == "slow_motion") {
    started ? beginHold(id, SLOW_MOTION_SPEED, playerIndex) : endHold(id, playerIndex);
    return;
  }

  if (id == "microphone_blow" || id == "microphone_noise") {
    if (m_controller) {
      const auto sound = id == "microphone_blow" ? audio::MicrophoneSound::Blow : audio::MicrophoneSound::Noise;
      m_controller->setMicrophoneSoundHeld(sound, started);
    }

    return;
  }

  if (!started) {
    return;
  }

  if (id == "toggle_fast_forward") {
    if (m_controller) {
      const auto atSpeed = m_controller->playbackMultiplier() != 1.0f;
      const auto next = atSpeed ? 1.0f : FAST_FORWARD_SPEED;
      m_controller->setPlaybackMultiplier(next);
      notify("Speed " + speedLabel(next));
    }
  } else if (id == "speed_up") {
    stepSpeed(true);
  } else if (id == "slow_down") {
    stepSpeed(false);
  } else if (id == "save_state") {
    if (m_controller) {
      m_controller->writeSuspendPoint(m_suspendPointSlot);
      notify("Created suspend point in slot " + std::to_string(m_suspendPointSlot));
    }
  } else if (id == "load_state") {
    if (m_controller) {
      m_controller->loadSuspendPoint(m_suspendPointSlot);
      notify("Loaded suspend point from slot " + std::to_string(m_suspendPointSlot));
    }
  } else if (id == "state_slot_next") {
    setSuspendPointSlot(m_suspendPointSlot + 1);
  } else if (id == "state_slot_prev") {
    setSuspendPointSlot(m_suspendPointSlot - 1);
  } else if (id == "pause") {
    if (m_controller) {
      const auto paused = !m_controller->paused();
      m_controller->setPaused(paused);
      notify(paused ? "Paused" : "Resumed");
    }
  } else if (id == "frame_advance") {
    if (m_controller) {
      m_controller->advanceOneFrame();
    }
  } else if (id == "reset") {
    if (m_intents.resetGame) {
      m_intents.resetGame();
    }
  } else if (id == "exit_game") {
    if (m_controller) {
      m_controller->exitGame();
    }
  } else if (id == "open_rewind_menu") {
    if (m_intents.openRewindMenu) {
      m_intents.openRewindMenu();
    }
  } else if (id == "open_quick_menu") {
    if (m_intents.openQuickMenu) {
      m_intents.openQuickMenu();
    }
  } else if (id == "toggle_fullscreen") {
    if (m_intents.toggleFullscreen) {
      m_intents.toggleFullscreen();
    }
  }
}

} // namespace firelight::emulation
