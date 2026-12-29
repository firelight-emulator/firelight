#include "gamepad_status_item.hpp"

#include <firelight/input/input_service.hpp>

namespace firelight::input {
GamepadStatusItem::GamepadStatusItem(QQuickItem *parent) : QQuickItem(parent) {
  m_gamepadInputHandler =
      EventDispatcher::instance().subscribe<GamepadInputEvent>(
          [this](const GamepadInputEvent &event) {
            if (event.playerIndex == m_playerNumber) {
              emit inputChanged(event.input, event.pressed);
            }
          });

  m_gamepadConnectedHandler =
      EventDispatcher::instance().subscribe<GamepadConnectedEvent>([this](const GamepadConnectedEvent &) {
        QMetaObject::invokeMethod(this, [this] { onGamepadConnected(); }, Qt::QueuedConnection);
      });

  m_gamepadDisconnectedHandler =
      EventDispatcher::instance().subscribe<GamepadDisconnectedEvent>([this](const GamepadDisconnectedEvent &event) {
        QMetaObject::invokeMethod(
            this, [this, playerIndex = event.playerIndex] { onGamepadDisconnected(playerIndex); },
            Qt::QueuedConnection);
      });

  // auto controllerManager = getControllerManager();
  //
  // connect(controllerManager, &input::ControllerManager::controllerConnected,
  //         this, [this](int playerNumber) {
  //           if (playerNumber == m_playerNumber) {
  //             m_controller =
  //                 getControllerManager()
  //                     ->getControllerForPlayerIndex(m_playerNumber - 1)
  //                     .value_or(nullptr);
  //             if (m_controller) {
  //               m_name = QString::fromStdString(m_controller->getName());
  //               emit nameChanged();
  //               emit profileIdChanged();
  //
  //               m_isConnected = true;
  //               emit isConnectedChanged();
  //             } else {
  //               m_isConnected = false;
  //               emit isConnectedChanged();
  //             }
  //           }
  //         });
  // connect(controllerManager,
  // &input::ControllerManager::controllerDisconnected,
  //         this, [this](int playerNumber) {
  //           if (playerNumber == m_playerNumber) {
  //             m_controller = nullptr;
  //             m_name.clear();
  //             m_isConnected = false;
  //             emit isConnectedChanged();
  //             emit profileIdChanged();
  //           }
  //         });
  // connect(controllerManager, &input::ControllerManager::buttonStateChanged,
  //         this, [this](int playerNumber, int button, bool pressed) {
  //           if (playerNumber == m_playerNumber) {
  //             if (button == SDL_CONTROLLER_BUTTON_Y) {
  //               if (pressed && !m_northFaceDown) {
  //                 m_northFaceDown = true;
  //                 emit northFaceDownChanged();
  //               } else if (!pressed && m_northFaceDown) {
  //                 m_northFaceDown = false;
  //                 emit northFaceDownChanged();
  //               }
  //             }
  //           }
  //         });
}

void GamepadStatusItem::onGamepadConnected() {
  const auto gamepad = getInputService()->getPlayerGamepad(m_playerNumber);
  if (!gamepad || m_isConnected) {
    return;
  }

  m_controller = gamepad.get();
  m_name = QString::fromStdString(gamepad->getName());
  m_isConnected = true;
  emit nameChanged();
  emit isConnectedChanged();
  emit profileIdChanged();
}

void GamepadStatusItem::onGamepadDisconnected(const int playerIndex) {
  if (playerIndex != m_playerNumber || !m_isConnected) {
    return;
  }

  m_controller = nullptr;
  m_isConnected = false;
  emit isConnectedChanged();
  emit profileIdChanged();
}

void GamepadStatusItem::setPlayerNumber(const int playerNumber) {
  if (m_playerNumber == playerNumber) {
    return;
  }

  m_playerNumber = playerNumber;
  m_controller = getInputService()->getPlayerGamepad(playerNumber).get();
  if (m_controller != nullptr) {
    if (!m_isConnected) {
      m_isConnected = true;
      emit isConnectedChanged();
    }
  }

  m_name = m_controller ? QString::fromStdString(m_controller->getName()) : QString();
  emit nameChanged();

  emit profileIdChanged();
  emit playerNumberChanged();
}

int GamepadStatusItem::getPlayerNumber() const { return m_playerNumber; }

bool GamepadStatusItem::isConnected() const { return m_isConnected; }

bool GamepadStatusItem::northFaceDown() const { return m_northFaceDown; }

QString GamepadStatusItem::getName() const { return m_name; }

QVariantMap GamepadStatusItem::getInputLabels() const {
  return {
      {QString::number(GamepadInput::NorthFace), "North Face"},
      {QString::number(GamepadInput::SouthFace), "South Face"},
      {QString::number(GamepadInput::EastFace), "East Face"},
      {QString::number(GamepadInput::WestFace), "West Face"},
      {QString::number(GamepadInput::Start), "Start"},
      {QString::number(GamepadInput::Select), "Select"},
      {QString::number(GamepadInput::LeftBumper), "L1"},
      {QString::number(GamepadInput::RightBumper), "R1"},
      {QString::number(GamepadInput::LeftTrigger), "L2"},
      {QString::number(GamepadInput::RightTrigger), "R2"},
      {QString::number(GamepadInput::L3), "L3"},
      {QString::number(GamepadInput::R3), "R3"},
      {QString::number(GamepadInput::DpadDown), "D-Pad Down"},
      {QString::number(GamepadInput::DpadLeft), "D-Pad Left"},
      {QString::number(GamepadInput::DpadRight), "D-Pad Right"},
      {QString::number(GamepadInput::DpadUp), "D-Pad Up"},
      {QString::number(GamepadInput::LeftStickLeft),
       "Left Stick Left"},
      {QString::number(GamepadInput::LeftStickRight),
       "Left Stick Right"},
      {QString::number(GamepadInput::LeftStickUp),
       "Left Stick Up"},
      {QString::number(GamepadInput::LeftStickDown),
       "Left Stick Down"},
      {QString::number(GamepadInput::RightStickLeft),
       "Right Stick Left"},
      {QString::number(GamepadInput::RightStickRight),
       "Right Stick Right"},
      {QString::number(GamepadInput::RightStickUp),
       "Right Stick Up"},
      {QString::number(GamepadInput::RightStickDown),
       "Right Stick Down"},
  };
}

int GamepadStatusItem::getProfileId() const {
  if (m_isConnected) {
    return m_controller->getProfileId();
  }

  return 0;
  // return m_controller->getProfileId();
}
bool GamepadStatusItem::isButtonPressed(int input) const {
  if (!m_controller) {
    return false;
  }

  return m_controller->evaluateRawInput(static_cast<GamepadInput>(input));
}
} // namespace firelight::input
// firelight
