#include "firelight/event_dispatcher.hpp"

#include <firelight/input/default_bindings.hpp>
#include <firelight/input/gamepad_key_event.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/keyboard_input_handler.hpp>

#include <QKeyEvent>
#include <spdlog/spdlog.h>

namespace firelight::input {
KeyboardInputHandler::KeyboardInputHandler() = default;

bool KeyboardInputHandler::isButtonPressed(int platformId, int controllerTypeId, Input t_button) {
  std::lock_guard lock(m_heldKeysMutex);
  return isDefaultKeyHeld(static_cast<GamepadInput>(t_button));
}

bool KeyboardInputHandler::isDefaultKeyHeld(const GamepadInput input) const {
  const auto key = defaultKey(input);
  return key && !isSuppressed(static_cast<int>(*key)) && m_heldKeys.contains(*key);
}

int16_t KeyboardInputHandler::defaultKeyAxis(const GamepadInput negative, const GamepadInput positive) const {
  const int value = (isDefaultKeyHeld(positive) ? 32767 : 0) - (isDefaultKeyHeld(negative) ? 32767 : 0);
  return static_cast<int16_t>(value);
}

int16_t KeyboardInputHandler::getLeftStickXPosition(int platformId, int controllerTypeId) {
  std::lock_guard lock(m_heldKeysMutex);
  return defaultKeyAxis(GamepadInput::LeftStickLeft, GamepadInput::LeftStickRight);
}

int16_t KeyboardInputHandler::getLeftStickYPosition(int platformId, int controllerTypeId) {
  std::lock_guard lock(m_heldKeysMutex);
  return defaultKeyAxis(GamepadInput::LeftStickUp, GamepadInput::LeftStickDown);
}

int16_t KeyboardInputHandler::getRightStickXPosition(int platformId, int controllerTypeId) { return 0; }

int16_t KeyboardInputHandler::getRightStickYPosition(int platformId, int controllerTypeId) { return 0; }

void KeyboardInputHandler::setStrongRumble(int platformId, uint16_t t_strength) {}

void KeyboardInputHandler::setWeakRumble(int platformId, uint16_t t_strength) {}

std::string KeyboardInputHandler::getName() const { return "Keyboard"; }

int KeyboardInputHandler::getPlayerIndex() const { return m_playerIndex; }

void KeyboardInputHandler::setPlayerIndex(const int playerIndex) { m_playerIndex = playerIndex; }

bool KeyboardInputHandler::isWired() const { return true; }

GamepadType KeyboardInputHandler::getType() const { return KEYBOARD; }

DeviceType KeyboardInputHandler::getDeviceType() const { return DeviceType::Keyboard; }

int KeyboardInputHandler::getInstanceId() const { return -2; }

bool KeyboardInputHandler::disconnect() { return true; }

DeviceIdentifier KeyboardInputHandler::getDeviceIdentifier() const {
  return DeviceIdentifier{
      .deviceName = "Keyboard",
      .type = DeviceType::Keyboard,
      .vendorId = -1,
      .productId = -1,
      .productVersion = -1,
  };
}

bool KeyboardInputHandler::eventFilter(QObject *obj, QEvent *event) {
  const auto type = event->type();
  if ((type == QEvent::KeyPress || type == QEvent::KeyRelease) && !GamepadKeyEvent::isFromGamepad(event)) {
    const auto keyEvent = static_cast<QKeyEvent *>(event);
    // Native codes name the physical key, so a release matches its press even if Shift changed the character
    if (const auto key = keyFromNative(keyEvent->nativeScanCode(), keyEvent->nativeVirtualKey())) {
      const bool pressed = type == QEvent::KeyPress;
      bool changed;
      {
        std::lock_guard lock(m_heldKeysMutex);
        changed = pressed ? m_heldKeys.insert(*key).second : m_heldKeys.erase(*key) > 0;
      }
      if (changed) {
        publish(*key, pressed);
      }
    }
  } else if (type == QEvent::WindowDeactivate) {
    // The window won't see the releases of keys held while it's in the background
    std::set<Key> held;
    {
      std::lock_guard lock(m_heldKeysMutex);
      held.swap(m_heldKeys);
    }
    for (const auto key : held) {
      publish(key, false);
    }
  }

  return QObject::eventFilter(obj, event);
}

void KeyboardInputHandler::publish(const Key key, const bool pressed) const {
  EventDispatcher::instance().publish(KeyboardKeyEvent{.playerIndex = m_playerIndex, .key = key, .pressed = pressed});
}

std::shared_ptr<GamepadProfile> KeyboardInputHandler::getProfile() const { return m_profile; }

void KeyboardInputHandler::setProfile(const std::shared_ptr<GamepadProfile> &profile) { m_profile = profile; }

int16_t KeyboardInputHandler::evaluateRawInput(const GamepadInput input) const { return 0; }

int16_t KeyboardInputHandler::readPhysical(const GamepadInput input) const { return 0; }
} // namespace firelight::input
