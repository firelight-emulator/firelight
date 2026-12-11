#include "gamepad_profile_item.hpp"

#include <firelight/input/controller_repository.hpp>
#include <firelight/input/input_service.hpp>

namespace firelight::gui {
int GamepadProfileItem::id() const { return m_id; }
void GamepadProfileItem::setId(const int id) {
  if (m_id != id) {
    m_id = id;

    m_profile = getGamepadProfileRepository()->getProfile(m_id);
    emit profileIdChanged(m_id);
    emit nameChanged(name());
    emit isKeyboardProfileChanged();
  }
}

QString GamepadProfileItem::name() const {
  if (!m_profile) {
    return {};
  }

  return QString::fromStdString(m_profile->getName());
}

void GamepadProfileItem::setName(const QString &name) {
  if (!m_profile) {
    return;
  }

  auto profileName = QString::fromStdString(m_profile->getName());
  if (profileName != name) {
    m_profile->setName(name.toStdString());
    emit nameChanged(name);
  }
}

bool GamepadProfileItem::isKeyboardProfile() const {
  if (!m_profile) {
    return false;
  }

  return m_profile->isKeyboardProfile();
}
} // namespace firelight::gui