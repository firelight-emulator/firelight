#pragma once

#include <firelight/controls/feedback.hpp>
#include <firelight/controls/frame.hpp>
#include <firelight/controls/port_setup.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/input/controller_repository.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/player_slots.hpp>
#include <firelight/input/shortcut_engine.hpp>

#include <atomic>
#include <functional>
#include <mutex>
#include <shared_mutex>

namespace firelight::input {
class InputServiceImpl final : public InputService,
                              public controls::IControllerInput,
                              public controls::IControllerFeedback {
public:
  explicit InputServiceImpl(const controls::LayoutRegistry &layouts,
                           const controls::IPortSetupSource &portSetupSource, IControllerRepository &gamepadRepository);

  int addGamepad(std::shared_ptr<IGamepad> gamepad) override;
  bool removeGamepadByInstanceId(int instanceId) override;
  bool removeGamepadByPlayerIndex(int playerIndex) override;
  std::vector<std::shared_ptr<IGamepad>> listGamepads() override;
  std::shared_ptr<IGamepad> getPlayerGamepad(int playerIndex) override;

  std::shared_ptr<libretro::IRetroPad> getRetropadForPlayerIndex(int t_player) override;

  [[nodiscard]] std::pair<int16_t, int16_t> getPointerPosition() const override;
  [[nodiscard]] bool isPressed() const override;
  [[nodiscard]] std::pair<int16_t, int16_t> getRelativeMotion() override;
  [[nodiscard]] bool isMouseButtonPressed(int retroMouseButtonId) const override;
  [[nodiscard]] bool isPointerOffscreen() const override;
  void nudgeCursor(int dx, int dy) override;
  void updateMouseState(double x, double y, bool mousePressed) override;
  void updateMousePressed(bool mousePressed) override;
  void updateMouseButtons(bool left, bool right, bool middle) override;
  void updateMouseMotion(int dx, int dy) override;
  void updateMouseOffscreen(bool offscreen) override;

  /// The one entry point for a device's physical input. For a button, 0 is not pressed and 32767 (max value)
  /// is pressed
  void setInput(int instanceId, GamepadInput input, int16_t value);

  [[nodiscard]] bool hasGamepad(int instanceId) const;

  void changeGamepadOrder(const std::map<int, int> &oldToNewIndex) override;
  void swapGamepads(int firstIndex, int secondIndex) override;
  void moveGamepad(int from, int to) override;

  bool preferGamepadOverKeyboard() const override;
  void setPreferGamepadOverKeyboard(bool prefer) override;

  void applyGameContext(std::optional<std::string> contentHash, int platformId) override;
  void clearGameContext() override;

  void setSessionPreferredControllerType(int platformId, int gamepadType) override;

  void setShortcutContext(int scope) override;
  void setHotkeysEnabled(bool enabled, std::optional<DeviceType> only = {}) override;

  void setRumbleScale(int profileId, int percent) override;

  void setLightColor(int profileId, std::optional<uint32_t> rgb) override;

  std::string getProfileName(int profileId) override;
  bool renameProfile(int profileId, std::string name) override;
  bool isKeyboardProfile(int profileId) override;

  std::optional<int> getMappedInput(int profileId, int platformId, int controllerType, GamepadInput input) override;
  void setMappedInput(int profileId, int platformId, int controllerType, GamepadInput input, int mappedInput) override;
  void removeMappedInput(int profileId, int platformId, int controllerType, GamepadInput input) override;

  void setKeyboard(std::shared_ptr<IGamepad> keyboard);

  /// ***** NEW INTERFACE STUFF *************************************

  void setRumble(int port, controls::Motor motor, uint16_t strength) override;
  void stopAllFeedback() override;
  void poll() override;
  [[nodiscard]] controls::ControllerFrame getFrame(int port) const override;

private:
  uint64_t m_polls = 0;
  const controls::LayoutRegistry &m_layouts;
  const controls::IPortSetupSource &m_portSetupSource;

  struct PortBuffer {
    const controls::ControllerLayout *layout = nullptr; // what type is on this port
    std::vector<int16_t> values;
  };

  std::vector<PortBuffer> m_portBuffers;

  struct DeviceState {
    std::map<GamepadInput, int16_t> inputValues;
    std::map<GamepadInput, bool> pressed; // last pressed state seen by hotkeys and menu navigation
    std::vector<int> pressedKeys;
  };

  mutable std::mutex m_deviceStateMutex{};
  std::map<int, DeviceState> m_deviceStates{};
  DeviceState getDeviceState(int instanceId);

  int16_t evaluate(const DeviceState &state, const platforms::ControllerTypeId &controllerType,
                   const platforms::ControlId &control, controls::Part part);

  std::shared_ptr<IGamepad> findGamepadByInstanceId(int instanceId) const;

  std::shared_ptr<InputMapping> findMapping(int profileId, int platformId, int controllerType) const;

  std::shared_ptr<GamepadProfile> resolveProfileForGamepad(const std::shared_ptr<IGamepad> &gamepad);

  void publishConnected(const std::shared_ptr<IGamepad> &gamepad);
  void publishDisconnected(int playerIndex);

  void reapplyDeviceProfiles();

  void forEachGamepadUsingProfile(int profileId, const std::function<void(IGamepad &)> &apply);

  IControllerRepository &m_gamepadRepository;

  mutable std::shared_mutex m_devicesMutex;

  std::optional<int> m_gameProfileOverride;
  std::map<int, int> m_sessionPreferredTypes;
  PlayerSlots m_slots;

  ShortcutEngine m_shortcutEngine;
  ScopedConnection m_keyboardKeyConnection;


  std::atomic<int16_t> m_mouseX{0}; // Absolute mouse X position
  std::atomic<int16_t> m_mouseY{0}; // Absolute mouse Y position
  std::atomic<bool> m_mousePressed{false};
  std::atomic<bool> m_mouseRightPressed{false};
  std::atomic<bool> m_mouseMiddlePressed{false};
  std::atomic<int> m_mouseRelX{0}; // Relative motion since last consumed, consumed per frame
  std::atomic<int> m_mouseRelY{0}; // Relative motion since last consumed, consumed per frame
  std::atomic<bool> m_mouseOffscreen{false};
};

} // namespace firelight::input
