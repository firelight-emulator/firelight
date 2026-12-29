#pragma once

#include <firelight/input/binding.hpp>
#include <firelight/input/igamepad.hpp>
#include <firelight/input/key.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace firelight::input {

struct GamepadConnectedEvent {
  std::shared_ptr<IGamepad> gamepad;
};

struct GamepadDisconnectedEvent {
  int playerIndex;
};

struct GamepadOrderChangedEvent {
  int from = -1;
  int to = -1;
};

struct GamepadInputEvent {
  IGamepad *gamepad;
  int playerIndex;
  GamepadInput input;
  bool pressed;
  bool autoRepeat = false;
};

struct KeyboardKeyEvent {
  int playerIndex;
  Key key;
  bool pressed;
};

class InputService {
public:
  virtual ~InputService() = default;
  virtual int addGamepad(std::shared_ptr<IGamepad> gamepad) = 0;

  virtual bool removeGamepadByInstanceId(int instanceId) = 0;
  virtual bool removeGamepadByPlayerIndex(int playerIndex) = 0;

  virtual std::vector<std::shared_ptr<IGamepad>> listGamepads() = 0;
  virtual std::shared_ptr<IGamepad> getPlayerGamepad(int playerIndex) = 0;

  virtual void changeGamepadOrder(const std::map<int, int> &oldToNewIndex) = 0;
  virtual void swapGamepads(int firstIndex, int secondIndex) = 0;

  virtual void moveGamepad(int from, int to) = 0;

  virtual bool preferGamepadOverKeyboard() const = 0;
  virtual void setPreferGamepadOverKeyboard(bool prefer) = 0;

  virtual void updateMouseState(double x, double y, bool mousePressed) = 0;
  virtual void updateMousePressed(bool mousePressed) = 0;

  virtual void updateMouseButtons(bool left, bool right, bool middle) {}

  virtual void updateMouseMotion(int dx, int dy) {}

  virtual void updateMouseOffscreen(bool offscreen) {}

  virtual void applyGameContext(std::optional<std::string> contentHash, int platformId) = 0;
  virtual void clearGameContext() = 0;

  virtual void setSessionPreferredControllerType(int platformId, int gamepadType) {}

  virtual void setShortcutContext(int scope) = 0;

  virtual void setHotkeysEnabled(bool enabled, std::optional<DeviceType> only = {}) = 0;
  virtual void setOnlyPlayerOneHotkeys(bool onlyPlayerOne) = 0;

  virtual void setRumbleScale(int profileId, int percent) = 0;

  virtual void setLightColor(int profileId, std::optional<uint32_t> rgb) = 0;

  [[nodiscard]] virtual std::string getProfileName(int profileId) = 0;
  virtual bool renameProfile(int profileId, std::string name) = 0;
  [[nodiscard]] virtual bool isKeyboardProfile(int profileId) = 0;

  [[nodiscard]] virtual int getGlobalShortcutsProfileId(DeviceType device) = 0;

  [[nodiscard]] virtual std::vector<Binding> getBindings(int profileId, const platforms::ControllerTypeId &type,
                                                         const BindTarget &target) = 0;
  [[nodiscard]] virtual bool isDefaultBinding(int profileId, const platforms::ControllerTypeId &type,
                                              const BindTarget &target) = 0;
  virtual void setBindings(int profileId, const platforms::ControllerTypeId &type, const BindTarget &target,
                           std::vector<Binding> bindings) = 0;
  virtual void resetBinding(int profileId, const platforms::ControllerTypeId &type, const BindTarget &target) = 0;

  [[nodiscard]] virtual BindingSet getGameChanges(int profileId, const std::string &contentHash,
                                                  const platforms::ControllerTypeId &type) = 0;
  [[nodiscard]] virtual std::vector<std::string> gamesWithChanges(int profileId) = 0;
  virtual void setGameBinding(int profileId, const std::string &contentHash, const platforms::ControllerTypeId &type,
                              const BindTarget &target, std::vector<Binding> bindings) = 0;
  virtual void resetGameBinding(int profileId, const std::string &contentHash,
                                const platforms::ControllerTypeId &type, const BindTarget &target) = 0;
};

} // namespace firelight::input
