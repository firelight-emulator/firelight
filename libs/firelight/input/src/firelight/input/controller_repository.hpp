#pragma once

#include <firelight/input/analog_settings.hpp>
#include <firelight/input/device_identifier.hpp>
#include <firelight/input/device_info.hpp>
#include <firelight/input/gamepad_profile.hpp>

#include <optional>
#include <string>
#include <vector>

namespace firelight::input {
class IControllerRepository {
public:
  virtual ~IControllerRepository() = default;

  // --- Devices ---
  virtual std::optional<DeviceInfo> getDeviceInfo(DeviceIdentifier identifier) const = 0;

  virtual void updateDeviceInfo(DeviceIdentifier identifier, const DeviceInfo &info) = 0;

  // --- Profiles ---
  virtual std::shared_ptr<GamepadProfile> getProfile(int id) = 0;

  virtual std::shared_ptr<GamepadProfile> createProfile(std::string name, DeviceType device = DeviceType::Gamepad) = 0;

  virtual std::shared_ptr<GamepadProfile> getGlobalShortcutsProfile(DeviceType device) = 0;

  virtual std::vector<std::shared_ptr<GamepadProfile>> listProfiles() = 0;

  virtual std::shared_ptr<GamepadProfile> cloneProfile(int sourceId, std::string newName) = 0;

  virtual bool deleteProfile(int id) = 0;

  virtual bool renameProfile(int id, std::string newName) = 0;

  virtual void setProfileAnalogSettings(int profileId, const AnalogSettings &settings) = 0;

  virtual std::string exportProfile(int id) = 0;
  virtual std::shared_ptr<GamepadProfile> importProfile(const std::string &json) = 0;

  // --- Preferred controller type per platform (GamepadType as int) ---
  virtual void setPlatformPreferredType(int platformId, int gamepadType) = 0;
  virtual void clearPlatformPreferredType(int platformId) = 0;
  virtual std::optional<int> getPlatformPreferredType(int platformId) const = 0;
};
} // namespace firelight::input
