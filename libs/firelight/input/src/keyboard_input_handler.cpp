#include "firelight/event_dispatcher.hpp"

#include <firelight/input/gamepad_key_event.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/keyboard_input_handler.hpp>

#include <QKeyEvent>
#include <spdlog/spdlog.h>

namespace firelight::input {
KeyboardInputHandler::KeyboardInputHandler() = default;

const QMap<GamepadInput, Qt::Key> &KeyboardInputHandler::defaultKeyMap() {
  static const QMap<GamepadInput, Qt::Key> KEYS = {
      {GamepadInput::DpadUp, Qt::Key_Up},
      {GamepadInput::DpadDown, Qt::Key_Down},
      {GamepadInput::DpadLeft, Qt::Key_Left},
      {GamepadInput::DpadRight, Qt::Key_Right},
      {GamepadInput::LeftStickUp, Qt::Key_I},
      {GamepadInput::LeftStickDown, Qt::Key_K},
      {GamepadInput::LeftStickLeft, Qt::Key_J},
      {GamepadInput::LeftStickRight, Qt::Key_L},
      {GamepadInput::RightStickUp, Qt::Key_T},
      {GamepadInput::RightStickDown, Qt::Key_G},
      {GamepadInput::RightStickLeft, Qt::Key_F},
      {GamepadInput::RightStickRight, Qt::Key_H},
      {GamepadInput::L3, Qt::Key_M},
      {GamepadInput::R3, Qt::Key_B},
      {GamepadInput::WestFace, Qt::Key_A},
      {GamepadInput::SouthFace, Qt::Key_Z},
      {GamepadInput::EastFace, Qt::Key_X},
      {GamepadInput::NorthFace, Qt::Key_S},
      {GamepadInput::LeftBumper, Qt::Key_Q},
      {GamepadInput::RightBumper, Qt::Key_W},
      {GamepadInput::LeftTrigger, Qt::Key_E},
      {GamepadInput::RightTrigger, Qt::Key_R},
      {GamepadInput::Start, Qt::Key_Return},
      {GamepadInput::Select, Qt::Key_Shift},
  };
  return KEYS;
}

Qt::Key KeyboardInputHandler::getDefaultKey(const GamepadInput input) {
  return defaultKeyMap().value(input, Qt::Key_unknown);
}

QString KeyboardInputHandler::getKeyLabel(const Qt::Key key) {
  return QKeySequence(key).toString(QKeySequence::NativeText);
}

bool KeyboardInputHandler::isButtonPressed(int platformId, int controllerTypeId, Input t_button) {
  std::lock_guard lock(m_keyStatesMutex);
  return isDefaultKeyHeld(static_cast<GamepadInput>(t_button));
}

bool KeyboardInputHandler::isDefaultKeyHeld(const GamepadInput input) const {
  const auto key = getDefaultKey(input);
  if (key == Qt::Key_unknown || isSuppressed(key)) {
    return false;
  }
  return m_keyStates.value(key, false);
}

int16_t KeyboardInputHandler::defaultKeyAxis(const GamepadInput negative, const GamepadInput positive) const {
  const int value = (isDefaultKeyHeld(positive) ? 32767 : 0) - (isDefaultKeyHeld(negative) ? 32767 : 0);
  return static_cast<int16_t>(value);
}

int16_t KeyboardInputHandler::getLeftStickXPosition(int platformId, int controllerTypeId) {
  std::lock_guard lock(m_keyStatesMutex);
  return defaultKeyAxis(GamepadInput::LeftStickLeft, GamepadInput::LeftStickRight);
}

int16_t KeyboardInputHandler::getLeftStickYPosition(int platformId, int controllerTypeId) {
  std::lock_guard lock(m_keyStatesMutex);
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
  if (event->type() == QEvent::KeyPress) {
    if (GamepadKeyEvent::isFromGamepad(event)) {
      return false;
    }

    const auto keyEvent = dynamic_cast<QKeyEvent *>(event);
    const auto key = static_cast<Qt::Key>(keyEvent->key());
    bool rising = false;
    {
      std::lock_guard lock(m_keyStatesMutex);

      // Ignore auto-repeat: only report the rising edge to the shortcut engine
      if (!m_keyStates.value(key, false)) {
        m_keyStates[key] = true;
        rising = true;
      }
    }
    if (rising) {
      EventDispatcher::instance().publish(
          KeyboardKeyEvent{.playerIndex = m_playerIndex, .key = keyEvent->key(), .pressed = true});
    }
  } else if (event->type() == QEvent::KeyRelease) {
    if (GamepadKeyEvent::isFromGamepad(event)) {
      return false;
    }

    const auto keyEvent = dynamic_cast<QKeyEvent *>(event);
    const auto key = static_cast<Qt::Key>(keyEvent->key());
    {
      std::lock_guard lock(m_keyStatesMutex);
      m_keyStates[key] = false;
    }
    EventDispatcher::instance().publish(
        KeyboardKeyEvent{.playerIndex = m_playerIndex, .key = keyEvent->key(), .pressed = false});
  }

  return QObject::eventFilter(obj, event);
}

std::shared_ptr<GamepadProfile> KeyboardInputHandler::getProfile() const { return m_profile; }

void KeyboardInputHandler::setProfile(const std::shared_ptr<GamepadProfile> &profile) { m_profile = profile; }

int16_t KeyboardInputHandler::evaluateRawInput(const GamepadInput input) const { return 0; }

int16_t KeyboardInputHandler::readPhysical(const GamepadInput input) const { return 0; }
} // namespace firelight::input
