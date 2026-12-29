#pragma once
#include "firelight/event_dispatcher.hpp"

#include <firelight/input/input_service.hpp>
#include <firelight/settings/setting_watcher.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QObject>
#include <QTimer>
#include <QVariant>
#include <atomic>
#include <chrono>

namespace firelight::gui {

class QtInputServiceProxy final : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool onlyPlayerOneCanNavigateMenus READ getOnlyPlayerOneCanNavigateMenus NOTIFY
                 onlyPlayerOneCanNavigateMenusChanged)
  Q_PROPERTY(QVariantMap currentGamepadButtonIcons READ getCurrentGamepadButtonIcons NOTIFY currentGamepadTypeChanged)
  Q_PROPERTY(int currentGamepadType READ getCurrentGamepadType NOTIFY currentGamepadTypeChanged)
public:
  QtInputServiceProxy(input::InputService &inputService, settings::SettingsService &settingsService);

  [[nodiscard]] bool getOnlyPlayerOneCanNavigateMenus() const;

  [[nodiscard]] bool isAllowedToNavigateMenus(int playerIndex) const;

  QVariantMap getCurrentGamepadButtonIcons() const;

  [[nodiscard]] int getCurrentGamepadType() const;

  Q_INVOKABLE void setShortcutsInGame(bool inGame);

  Q_INVOKABLE void setShortcutsSuspended(bool suspended);

  Q_INVOKABLE void swapGamepads(int firstIndex, int secondIndex);

  Q_INVOKABLE void moveGamepad(int from, int to);

  /// Steam can start or quit at any time, so don't cache this
  [[nodiscard]] Q_INVOKABLE bool isSteamRunning() const;
signals:
  void onlyPlayerOneCanNavigateMenusChanged();
  void currentGamepadTypeChanged();

protected:
  bool eventFilter(QObject *obj, QEvent *event) override;

private:
  void markGamepadTypeChanged();

  void updateShortcutContext();

  input::InputService *m_inputService;

  std::atomic<bool> m_onlyPlayerOneCanNavigateMenus{false};
  std::atomic<bool> m_shortcutsInGame{false};
  bool m_shortcutsSuspended = false;

  settings::SettingWatcher m_onlyPlayerOneCanNavigateMenusWatcher;

  ScopedConnection gamepadInputConnection;

  struct AutoRepeatState {
    std::chrono::steady_clock::time_point pressTime;
    std::chrono::steady_clock::time_point lastRepeatTime;
    bool isRepeating = false;
    int playerIndex;
    input::GamepadInput input;
  };

  GamepadType m_currentGamepadType = KEYBOARD;
  QVariantMap m_currentGamepadButtonIcons;

  // Keyed by instance id, not player index
  std::map<std::pair<int, input::GamepadInput>, AutoRepeatState> m_autoRepeatStates;

  QTimer *m_autoRepeatTimer;

  static constexpr std::chrono::milliseconds AUTO_REPEAT_INITIAL_DELAY{500};
  static constexpr std::chrono::milliseconds AUTO_REPEAT_INTERVAL{30};

  void startAutoRepeat(int instanceId, int playerIndex, input::GamepadInput input);
  void stopAutoRepeat(int instanceId, input::GamepadInput input);
  void processAutoRepeat();
};

} // namespace firelight::gui
