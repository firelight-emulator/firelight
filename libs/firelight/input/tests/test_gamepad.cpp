#include "test_gamepad.hpp"

namespace firelight::input {
TestGamepad::TestGamepad(const int instanceId, const int vendorId, const int productId, const int productVersion)
    : m_instanceId(instanceId), m_vendorId(vendorId), m_productId(productId), m_productVersion(productVersion) {}

bool TestGamepad::isButtonPressed(int platformId, int controllerTypeId, Input t_button) { return false; }

int16_t TestGamepad::getLeftStickXPosition(int platformId, int controllerTypeId) { return 0; }

int16_t TestGamepad::getLeftStickYPosition(int platformId, int controllerTypeId) { return 0; }

int16_t TestGamepad::getRightStickXPosition(int platformId, int controllerTypeId) { return 0; }

int16_t TestGamepad::getRightStickYPosition(int platformId, int controllerTypeId) { return 0; }

void TestGamepad::setStrongRumble(int platformId, uint16_t t_strength) {}

void TestGamepad::setWeakRumble(int platformId, uint16_t t_strength) {}

std::shared_ptr<GamepadProfile> TestGamepad::getProfile() const { return m_profile; }

void TestGamepad::setProfile(const std::shared_ptr<GamepadProfile> &profile) { m_profile = profile; }

int16_t TestGamepad::evaluateRawInput(const GamepadInput input) const { return 0; }

int16_t TestGamepad::readPhysical(const GamepadInput input) const {
  const auto it = m_physical.find(input);
  return it == m_physical.end() ? 0 : it->second;
}

void TestGamepad::setPhysical(const GamepadInput input, const int16_t value) { m_physical[input] = value; }

std::string TestGamepad::getName() const { return "TestGamepad"; }

int TestGamepad::getPlayerIndex() const { return m_playerIndex; }

void TestGamepad::setPlayerIndex(int playerIndex) { m_playerIndex = playerIndex; }

int TestGamepad::getInstanceId() const { return m_instanceId; }

bool TestGamepad::isWired() const { return true; }

GamepadType TestGamepad::getType() const { return m_type; }

void TestGamepad::setType(const GamepadType type) { m_type = type; }

DeviceType TestGamepad::getDeviceType() const { return m_deviceType; }

void TestGamepad::setDeviceType(const DeviceType device) { m_deviceType = device; }

bool TestGamepad::disconnect() { return true; }

DeviceIdentifier TestGamepad::getDeviceIdentifier() const {
  return DeviceIdentifier{
      .deviceName = "TestGamepad",
      .type = m_deviceType,
      .vendorId = m_vendorId,
      .productId = m_productId,
      .productVersion = m_productVersion,
  };
}

void TestGamepad::setRumbleScale(const int percent) { m_lastRumbleScale = percent; }

void TestGamepad::setRumble(const uint16_t strong, const uint16_t weak) { m_rumbleSent.emplace_back(strong, weak); }

void TestGamepad::setLightColor(const std::optional<uint32_t> rgb) {
  m_hasReceivedLightColor = true;
  m_lastLightColor = rgb;
}

std::optional<int> TestGamepad::getLastRumbleScale() const { return m_lastRumbleScale; }

bool TestGamepad::hasReceivedLightColor() const { return m_hasReceivedLightColor; }

std::optional<uint32_t> TestGamepad::getLastLightColor() const { return m_lastLightColor; }

}
