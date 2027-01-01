#pragma once

#include "shortcut_actions.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <QObject>

namespace firelight::emulation {

class ShortcutDispatcher final : public QObject {
  Q_OBJECT
public:
  explicit ShortcutDispatcher(ShortcutActions &actions, QObject *parent = nullptr);

  Q_INVOKABLE void trigger(const QString &id);

signals:
  void openQuickMenuRequested();
  void openRewindMenuRequested();
  void toggleFullscreenRequested();

  void notified(const QString &message);

private:
  Q_INVOKABLE void run(const QString &id, int phase, int playerIndex);
  Q_INVOKABLE void announceHotkeysToggled(int playerIndex, bool enabled);
  Q_INVOKABLE void announceMicrophoneToggled(bool on);

  ShortcutActions &m_actions;
  ScopedConnection m_shortcutConnection;
  ScopedConnection m_hotkeysToggledConnection;
  ScopedConnection m_microphoneToggledConnection;
};

} // namespace firelight::emulation
