#pragma once

#include <firelight/input/igamepad.hpp>
#include <firelight/input/key.hpp>

#include <QObject>
#include <mutex>
#include <set>

namespace firelight::input {
class KeyboardInputHandler final : public QObject, public IGamepad {
  Q_OBJECT

public:
  KeyboardInputHandler();

  [[nodiscard]] std::shared_ptr<GamepadProfile> getProfile() const override;
  void setProfile(const std::shared_ptr<GamepadProfile> &profile) override;

  [[nodiscard]] int16_t evaluateRawInput(GamepadInput input) const override;

  [[nodiscard]] int16_t readPhysical(GamepadInput input) const override;

  [[nodiscard]] std::string getName() const override;

  [[nodiscard]] int getPlayerIndex() const override;

  void setPlayerIndex(int playerIndex) override;

  [[nodiscard]] bool isWired() const override;

  [[nodiscard]] GamepadType getType() const override;

  [[nodiscard]] DeviceType getDeviceType() const override;

  int getInstanceId() const override;
  bool disconnect() override;
  [[nodiscard]] DeviceIdentifier getDeviceIdentifier() const override;

protected:
  bool eventFilter(QObject *obj, QEvent *event) override;

private:
  void publish(Key key, bool pressed) const;

  std::set<Key> m_heldKeys;

  std::mutex m_heldKeysMutex;

  std::shared_ptr<GamepadProfile> m_profile;

  int m_playerIndex = -1;
};
} // namespace firelight::input
