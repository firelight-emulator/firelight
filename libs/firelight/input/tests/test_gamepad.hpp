#pragma once
#include <firelight/input/igamepad.hpp>

#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace firelight::input {

class TestGamepad final : public IGamepad {
public:
  explicit TestGamepad(int instanceId = 0, int vendorId = 0, int productId = 0, int productVersion = 0);
  bool isButtonPressed(int platformId, int controllerTypeId, Input t_button) override;
  int16_t getLeftStickXPosition(int platformId, int controllerTypeId) override;
  int16_t getLeftStickYPosition(int platformId, int controllerTypeId) override;
  int16_t getRightStickXPosition(int platformId, int controllerTypeId) override;
  int16_t getRightStickYPosition(int platformId, int controllerTypeId) override;
  void setStrongRumble(int platformId, uint16_t t_strength) override;
  void setWeakRumble(int platformId, uint16_t t_strength) override;
  std::shared_ptr<GamepadProfile> getProfile() const override;
  void setProfile(const std::shared_ptr<GamepadProfile> &profile) override;
  int16_t evaluateRawInput(const GamepadInput input) const override;
  int16_t readPhysical(GamepadInput input) const override;
  std::string getName() const override;
  int getPlayerIndex() const override;
  void setPlayerIndex(int playerIndex) override;
  int getInstanceId() const override;
  bool isWired() const override;
  GamepadType getType() const override;
  DeviceType getDeviceType() const override;
  void setType(GamepadType type);
  void setDeviceType(DeviceType device);
  bool disconnect() override;
  DeviceIdentifier getDeviceIdentifier() const override;

  void setRumbleScale(int percent) override;

  void setRumble(uint16_t strong, uint16_t weak) override;

  [[nodiscard]] const std::vector<std::pair<uint16_t, uint16_t>> &rumbleSent() const { return m_rumbleSent; }

  void setLightColor(std::optional<uint32_t> rgb) override;

  void setPhysical(GamepadInput input, int16_t value);

  [[nodiscard]] std::optional<int> getLastRumbleScale() const;

  [[nodiscard]] bool hasReceivedLightColor() const;

  [[nodiscard]] std::optional<uint32_t> getLastLightColor() const;

private:
  int m_instanceId;
  int m_vendorId = 0;
  int m_productId = 0;
  int m_productVersion = 0;
  int m_playerIndex = -1;
  GamepadType m_type = MICROSOFT_XBOX_ONE;
  DeviceType m_deviceType = DeviceType::Gamepad;
  std::shared_ptr<GamepadProfile> m_profile;
  std::map<GamepadInput, int16_t> m_physical;
  std::optional<int> m_lastRumbleScale;
  std::vector<std::pair<uint16_t, uint16_t>> m_rumbleSent;
  bool m_hasReceivedLightColor = false;
  std::optional<uint32_t> m_lastLightColor;
};

}
