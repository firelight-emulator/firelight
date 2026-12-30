#pragma once

#include <firelight/input/igamepad.hpp>

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace firelight::input {

/// Which connected device is which player. Slot N is player N + 1
class PlayerSlots {
public:
  static constexpr int MAX_PLAYERS = 16;

  struct Removed {
    std::shared_ptr<IGamepad> gamepad;
    int slot = -1;
  };

  bool addGamepad(const std::shared_ptr<IGamepad> &gamepad);

  std::optional<Removed> removeGamepad(int instanceId);

  void setKeyboard(std::shared_ptr<IGamepad> keyboard);

  [[nodiscard]] bool preferGamepadOverKeyboard() const { return m_preferGamepadOverKeyboard; }
  void setPreferGamepadOverKeyboard(const bool prefer) { m_preferGamepadOverKeyboard = prefer; }

  bool promoteToPlayerOne(const std::shared_ptr<IGamepad> &gamepad);

  /// Moves every device in oldToNewIndex to its new slot. A device whose slot isn't in the map loses its slot
  void reorder(const std::map<int, int> &oldToNewIndex);

  bool move(int from, int to);
  bool swap(int first, int second);

  [[nodiscard]] std::shared_ptr<IGamepad> gamepadInSlot(int slot) const;

  [[nodiscard]] std::shared_ptr<IGamepad> find(int instanceId) const;

  /// Excludes the keyboard. Returns gamepads that aren't in a player slot as well
  [[nodiscard]] const std::vector<std::shared_ptr<IGamepad>> &gamepads() const { return m_gamepads; }

  [[nodiscard]] const std::shared_ptr<IGamepad> &keyboard() const { return m_keyboard; }

  [[nodiscard]] const std::map<int, std::shared_ptr<IGamepad>> &occupiedSlots() const { return m_slots; }

private:
  void assign(int slot, const std::shared_ptr<IGamepad> &gamepad);
  [[nodiscard]] int firstFreeSlot() const;
  std::optional<int> takeRememberedSlot(const DeviceIdentifier &identifier);

  std::vector<std::shared_ptr<IGamepad>> m_gamepads;
  std::map<int, std::shared_ptr<IGamepad>> m_slots;
  std::multimap<int, DeviceIdentifier> m_rememberedSlots;
  std::shared_ptr<IGamepad> m_keyboard;
  bool m_preferGamepadOverKeyboard = true;
};

} // namespace firelight::input
