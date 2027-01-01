#include "shortcut_dispatcher.hpp"

#include "emulator_instance.hpp"

namespace firelight::emulation {

ShortcutDispatcher::ShortcutDispatcher(ShortcutActions &actions, QObject *parent)
    : QObject(parent), m_actions(actions) {
  m_shortcutConnection =
      EventDispatcher::instance().subscribe<input::ShortcutEvent>([this](const input::ShortcutEvent &event) {
        QMetaObject::invokeMethod(this, "run", Qt::QueuedConnection, Q_ARG(QString, QString::fromStdString(event.id)),
                                  Q_ARG(int, static_cast<int>(event.phase)), Q_ARG(int, event.playerIndex));
      });

  m_hotkeysToggledConnection = EventDispatcher::instance().subscribe<input::HotkeysToggledEvent>(
      [this](const input::HotkeysToggledEvent &event) {
        QMetaObject::invokeMethod(this, "announceHotkeysToggled", Qt::QueuedConnection, Q_ARG(int, event.playerIndex),
                                  Q_ARG(bool, event.enabled));
      });

  m_microphoneToggledConnection =
      EventDispatcher::instance().subscribe<MicrophoneToggledEvent>([this](const MicrophoneToggledEvent &event) {
        QMetaObject::invokeMethod(this, "announceMicrophoneToggled", Qt::QueuedConnection, Q_ARG(bool, event.on));
      });
}

void ShortcutDispatcher::run(const QString &id, const int phase, const int playerIndex) {
  m_actions.handle(id.toStdString(), static_cast<input::ShortcutPhase>(phase), playerIndex);
}

void ShortcutDispatcher::trigger(const QString &id) {
  m_actions.handle(id.toStdString(), input::ShortcutPhase::Started);
}

void ShortcutDispatcher::announceHotkeysToggled(const int playerIndex, const bool enabled) {
  const auto who = playerIndex >= 0 ? QString(" — Player %1").arg(playerIndex + 1) : QString();
  emit notified((enabled ? QStringLiteral("Hotkeys on") : QStringLiteral("Hotkeys off")) + who);
}

void ShortcutDispatcher::announceMicrophoneToggled(const bool on) {
  emit notified(on ? QStringLiteral("Microphone on") : QStringLiteral("Microphone off"));
}

} // namespace firelight::emulation
