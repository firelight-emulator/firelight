#pragma once

#include "shortcut_actions.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <QObject>
#include <functional>

namespace firelight::emulation {

class ShortcutDispatcher final : public QObject {
  Q_OBJECT
public:
  explicit ShortcutDispatcher(ShortcutActions &actions, std::function<bool(int)> playerAllowed = {},
                              QObject *parent = nullptr);

  Q_INVOKABLE void trigger(const QString &id);

signals:
  void openQuickMenuRequested();
  void openRewindMenuRequested();
  void toggleFullscreenRequested();

  void notified(const QString &message);

private:
  Q_INVOKABLE void run(const QString &id, int phase);
  Q_INVOKABLE void announceHotkeysToggled(int playerIndex, bool enabled);

  ShortcutActions &m_actions;
  std::function<bool(int)> m_playerAllowed;
  ScopedConnection m_shortcutConnection;
  ScopedConnection m_hotkeysToggledConnection;
};

} // namespace firelight::emulation
