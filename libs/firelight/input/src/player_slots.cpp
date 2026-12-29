#include <firelight/input/player_slots.hpp>

#include <algorithm>
#include <spdlog/spdlog.h>

namespace firelight::input {

void PlayerSlots::assign(const int slot, const std::shared_ptr<IGamepad> &gamepad) {
  m_slots[slot] = gamepad;
  gamepad->setPlayerIndex(slot);
  spdlog::info("Assigned {} to player number {}", gamepad->getName(), slot + 1);
}

int PlayerSlots::firstFreeSlot() const {
  for (int i = 0; i < MAX_PLAYERS; ++i) {
    if (!m_slots.contains(i)) {
      return i;
    }
  }
  return -1;
}

std::optional<int> PlayerSlots::takeRememberedSlot(const DeviceIdentifier &identifier) {
  const auto matches = [&](const auto &entry) { return entry.second == identifier; };

  auto it = std::ranges::find_if(
      m_rememberedSlots, [&](const auto &entry) { return matches(entry) && !m_slots.contains(entry.first); });
  if (it != m_rememberedSlots.end()) {
    const int slot = it->first;
    m_rememberedSlots.erase(it);
    return slot;
  }

  it = std::ranges::find_if(m_rememberedSlots, matches);
  if (it != m_rememberedSlots.end()) {
    m_rememberedSlots.erase(it);
  }

  return std::nullopt;
}

bool PlayerSlots::addGamepad(const std::shared_ptr<IGamepad> &gamepad) {
  m_gamepads.push_back(gamepad);

  if (const auto slot = takeRememberedSlot(gamepad->getDeviceIdentifier())) {
    assign(*slot, gamepad);
    return true;
  }

  if (gamepad->getDeviceType() == DeviceType::Gamepad && m_preferGamepadOverKeyboard && m_keyboard) {
    const int freeSlot = firstFreeSlot();
    for (int i = 0; i < MAX_PLAYERS; ++i) {
      const auto it = m_slots.find(i);
      if (it == m_slots.end()) {
        assign(i, gamepad);
        return true;
      }

      if (it->second == m_keyboard) {
        m_slots.erase(it);
        if (freeSlot != -1) {
          assign(freeSlot, m_keyboard);
        } else {
          m_keyboard->setPlayerIndex(-1);
        }
        assign(i, gamepad);
        return true;
      }
    }

    gamepad->setPlayerIndex(-1);
    return false;
  }

  const int freeSlot = firstFreeSlot();
  if (freeSlot == -1) {
    gamepad->setPlayerIndex(-1);
    return false;
  }

  assign(freeSlot, gamepad);
  return true;
}

std::optional<PlayerSlots::Removed> PlayerSlots::removeGamepad(const int instanceId) {
  for (auto it = m_gamepads.begin(); it != m_gamepads.end(); ++it) {
    if (!*it || (*it)->getInstanceId() != instanceId) {
      continue;
    }

    Removed removed{.gamepad = *it, .slot = (*it)->getPlayerIndex()};
    std::erase_if(m_slots, [&](const auto &entry) { return entry.second == removed.gamepad; });
    if (removed.slot >= 0) {
      m_rememberedSlots.emplace(removed.slot, removed.gamepad->getDeviceIdentifier());
    }

    removed.gamepad->setPlayerIndex(-1);
    m_gamepads.erase(it);

    return removed;
  }
  return std::nullopt;
}

void PlayerSlots::setKeyboard(std::shared_ptr<IGamepad> keyboard) {
  m_keyboard = std::move(keyboard);

  if (const int freeSlot = firstFreeSlot(); freeSlot == -1) {
    m_keyboard->setPlayerIndex(-1);
  } else {
    assign(freeSlot, m_keyboard);
  }
}

bool PlayerSlots::promoteToPlayerOne(const std::shared_ptr<IGamepad> &gamepad) {
  const int current = gamepad->getPlayerIndex();
  if (current == 0) {
    return false;
  }

  const auto occupant = gamepadInSlot(0);
  assign(0, gamepad);

  if (current >= 0) {
    if (occupant) {
      assign(current, occupant);
    } else {
      m_slots.erase(current);
    }
  } else if (occupant) {
    if (const int freeSlot = firstFreeSlot(); freeSlot != -1) {
      assign(freeSlot, occupant);
    } else {
      occupant->setPlayerIndex(-1);
    }
  }

  return true;
}

void PlayerSlots::reorder(const std::map<int, int> &oldToNewIndex) {
  std::map<int, std::shared_ptr<IGamepad>> newSlots;

  for (const auto &[oldIndex, newIndex] : oldToNewIndex) {
    const auto it = m_slots.find(oldIndex);
    if (it == m_slots.end()) {
      continue;
    }

    const auto gamepad = it->second;
    m_slots.erase(it);
    if (newIndex >= 0 && newIndex < MAX_PLAYERS) {
      newSlots[newIndex] = gamepad;
      gamepad->setPlayerIndex(newIndex);
      spdlog::info("Changed player slot for {} to {}", gamepad->getName(), newIndex + 1);
    }
  }

  for (const auto &[slot, gamepad] : m_slots) {
    gamepad->setPlayerIndex(-1);
  }

  m_slots = std::move(newSlots);
}

bool PlayerSlots::move(const int from, const int to) {
  if (from == to || from < 0 || to < 0 || from >= MAX_PLAYERS || to >= MAX_PLAYERS || !m_slots.contains(from)) {
    return false;
  }

  std::map<int, int> oldToNewIndex;
  for (int i = 0; i < MAX_PLAYERS; ++i) {
    oldToNewIndex[i] = i;
  }

  oldToNewIndex[from] = to;
  if (from < to) {
    for (int i = from + 1; i <= to; ++i) {
      oldToNewIndex[i] = i - 1;
    }
  } else {
    for (int i = to; i < from; ++i) {
      oldToNewIndex[i] = i + 1;
    }
  }

  reorder(oldToNewIndex);
  return true;
}

bool PlayerSlots::swap(const int first, const int second) {
  if (first == second || first < 0 || second < 0 || first >= MAX_PLAYERS || second >= MAX_PLAYERS) {
    return false;
  }

  const auto firstGamepad = gamepadInSlot(first);
  const auto secondGamepad = gamepadInSlot(second);
  if (!firstGamepad && !secondGamepad) {
    return false;
  }

  m_slots.erase(first);
  m_slots.erase(second);

  if (secondGamepad) {
    assign(first, secondGamepad);
  }

  if (firstGamepad) {
    assign(second, firstGamepad);
  }

  return true;
}

std::shared_ptr<IGamepad> PlayerSlots::gamepadInSlot(const int slot) const {
  const auto it = m_slots.find(slot);
  return it != m_slots.end() ? it->second : nullptr;
}

std::shared_ptr<IGamepad> PlayerSlots::find(const int instanceId) const {
  for (const auto &gamepad : m_gamepads) {
    if (gamepad && gamepad->getInstanceId() == instanceId) {
      return gamepad;
    }
  }

  return nullptr;
}

} // namespace firelight::input
