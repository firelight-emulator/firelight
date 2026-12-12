#include "gamepad_profile_item.hpp"

#include <firelight/input/input_service.hpp>

namespace firelight::gui {
int GamepadProfileItem::id() const { return m_id; }
void GamepadProfileItem::setId(const int id) {
  if (m_id != id) {
    m_id = id;

    emit profileIdChanged(m_id);
    emit nameChanged(name());
    emit isKeyboardProfileChanged();
  }
}

QString GamepadProfileItem::name() const {
  if (m_id == -1) {
    return {};
  }

  return QString::fromStdString(getInputService()->getProfileName(m_id));
}

void GamepadProfileItem::setName(const QString &name) {
  if (m_id == -1 || this->name() == name) {
    return;
  }

  if (getInputService()->renameProfile(m_id, name.toStdString())) {
    emit nameChanged(name);
  }
}

bool GamepadProfileItem::isKeyboardProfile() const {
  return m_id != -1 && getInputService()->isKeyboardProfile(m_id);
}
} // namespace firelight::gui
