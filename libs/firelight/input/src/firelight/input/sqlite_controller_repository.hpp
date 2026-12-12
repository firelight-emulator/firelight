#pragma once

#include <firelight/input/controller_repository.hpp>
#include <firelight/input/gamepad_profile.hpp>

#include <memory>
#include <mutex>
#include <string>

namespace SQLite {
class Database;
}

namespace firelight::input {
class SqliteControllerRepository final : public IControllerRepository {
public:
  SqliteControllerRepository(std::string dbFilePath);

  ~SqliteControllerRepository() override;

  std::shared_ptr<GamepadProfile> getProfile(int id) override;
  std::shared_ptr<GamepadProfile> createProfile(std::string name, DeviceType device = DeviceType::Gamepad) override;
  std::vector<std::shared_ptr<GamepadProfile>> listProfiles() override;
  std::shared_ptr<GamepadProfile> cloneProfile(int sourceId, std::string newName) override;
  bool deleteProfile(int id) override;
  bool renameProfile(int id, std::string newName) override;
  void setProfileAnalogSettings(int profileId, const AnalogSettings &settings) override;
  void setProfilePresetId(int profileId, const std::string &presetId) override;
  std::string exportProfile(int id) override;
  std::shared_ptr<GamepadProfile> importProfile(const std::string &json) override;

  [[nodiscard]] std::optional<DeviceInfo> getDeviceInfo(DeviceIdentifier identifier) const override;

  void updateDeviceInfo(DeviceIdentifier identifier, const DeviceInfo &info) override;

  void setPlatformPreferredType(int platformId, int gamepadType) override;
  void clearPlatformPreferredType(int platformId) override;
  [[nodiscard]] std::optional<int> getPlatformPreferredType(int platformId) const override;

  [[nodiscard]] std::map<platforms::ControllerTypeId, BindingSet> getGameBindings(const std::string &contentHash,
                                                                                  DeviceType device) const override;
  void setGameBindings(const std::string &contentHash, DeviceType device, const platforms::ControllerTypeId &type,
                       const BindingSet &changes) override;

private:
  std::string m_dbFilePath;
  std::unique_ptr<SQLite::Database> m_db;
  mutable std::recursive_mutex m_mutex;

  void saveBindings(int profileId, const platforms::ControllerTypeId &type, const BindingSet &overrides);
  void loadProfileContents(const std::shared_ptr<GamepadProfile> &profile);

  std::vector<std::shared_ptr<GamepadProfile>> m_profiles{};
};
} // namespace firelight::input
