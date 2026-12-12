#include <firelight/input/shortcut_mapping.hpp>
#include <firelight/input/shortcut_registry.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/migrations/migration_runner.hpp>

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Statement.h>
#include <SQLiteCpp/Transaction.h>
#include <chrono>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <utility>

namespace firelight::input {
namespace {
int64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string serializeAnalog(const AnalogSettings &settings) { return nlohmann::json(settings).dump(); }

AnalogSettings deserializeAnalog(const std::string &data) {
  if (data.empty()) {
    return {};
  }
  const auto j = nlohmann::json::parse(data, nullptr, false);
  if (j.is_discarded()) {
    return {};
  }
  return j.get<AnalogSettings>();
}
} // namespace

SqliteControllerRepository::SqliteControllerRepository(std::string dbFilePath)
    : m_dbFilePath(std::move(dbFilePath)) {
  m_db = std::make_unique<SQLite::Database>(m_dbFilePath, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);

  const std::vector<migrations::Migration> schema = {
      {1,
       [this] {
         m_db->exec("CREATE TABLE IF NOT EXISTS profiles("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "name TEXT NOT NULL UNIQUE,"
                    "kind INTEGER NOT NULL DEFAULT 0,"
                    "builtin INTEGER NOT NULL DEFAULT 0,"
                    "based_on_type INTEGER NOT NULL DEFAULT -1,"
                    "icon TEXT,"
                    "analog_json TEXT,"
                    "preset_id TEXT NOT NULL DEFAULT '',"
                    "created_at INTEGER NOT NULL,"
                    "updated_at INTEGER NOT NULL);");

         m_db->exec("CREATE TABLE IF NOT EXISTS mappings("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "profile_id INTEGER NOT NULL,"
                    "platform_id INTEGER NOT NULL,"
                    "controller_type INTEGER NOT NULL,"
                    "mapping_data TEXT,"
                    "created_at INTEGER NOT NULL,"
                    "UNIQUE(profile_id, platform_id, controller_type));");

         m_db->exec("CREATE TABLE IF NOT EXISTS shortcuts("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "profile_id INTEGER NOT NULL UNIQUE,"
                    "mapping_data TEXT,"
                    "created_at INTEGER NOT NULL);");

         m_db->exec("CREATE TABLE IF NOT EXISTS devices("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "device_name TEXT,"
                    "device_type INTEGER NOT NULL DEFAULT 0,"
                    "vendor_id INTEGER NOT NULL,"
                    "product_id INTEGER NOT NULL,"
                    "product_version INTEGER NOT NULL,"
                    "display_name TEXT,"
                    "active_profile_id INTEGER NOT NULL,"
                    "created_at INTEGER NOT NULL,"
                    "UNIQUE(vendor_id, product_id, product_version));");

         m_db->exec("CREATE TABLE IF NOT EXISTS game_overrides("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "content_hash TEXT NOT NULL UNIQUE,"
                    "profile_id INTEGER NOT NULL,"
                    "created_at INTEGER NOT NULL);");

         m_db->exec("CREATE TABLE IF NOT EXISTS platform_preferences("
                    "platform_id INTEGER PRIMARY KEY,"
                    "gamepad_type INTEGER NOT NULL);");
       }},
      {2,
       [this] {
         m_db->exec("DROP TABLE IF EXISTS mappings;");
         m_db->exec("CREATE TABLE IF NOT EXISTS bindings("
                    "profile_id INTEGER NOT NULL,"
                    "controller_type TEXT NOT NULL,"
                    "data TEXT NOT NULL,"
                    "UNIQUE(profile_id, controller_type));");
       }},
      {3,
       [this] {
         m_db->exec("DROP TABLE IF EXISTS game_overrides;");
         m_db->exec("CREATE TABLE IF NOT EXISTS game_bindings("
                    "content_hash TEXT NOT NULL,"
                    "device_kind INTEGER NOT NULL,"
                    "controller_type TEXT NOT NULL,"
                    "data TEXT NOT NULL,"
                    "UNIQUE(content_hash, device_kind, controller_type));");
       }},
      {4,
       [this] {
         // Nothing wrote the old table, so dropping it loses nothing
         m_db->exec("DROP TABLE IF EXISTS game_bindings;");
         m_db->exec("CREATE TABLE game_bindings("
                    "profile_id INTEGER NOT NULL,"
                    "content_hash TEXT NOT NULL,"
                    "controller_type TEXT NOT NULL,"
                    "data TEXT NOT NULL,"
                    "UNIQUE(profile_id, content_hash, controller_type));");
       }},
      {5,
       [this] {
         for (const char *table : {"bindings", "game_bindings", "shortcuts"}) {
           if (!m_db->tableExists(table)) {
             continue;
           }
           m_db->exec(std::string("DELETE FROM ") + table +
                      " WHERE profile_id IN (SELECT id FROM profiles WHERE kind = 1);");
         }
       }},
  };

  try {
    SQLite::Transaction transaction(*m_db);
    const int currentVersion = m_db->execAndGet("PRAGMA user_version").getInt();
    migrations::applyMigrations(currentVersion, schema,
                                [this](const int v) { m_db->exec("PRAGMA user_version = " + std::to_string(v)); });
    transaction.commit();
  } catch (const std::exception &e) {
    spdlog::error("Failed to initialize controller store: {}", e.what());
  }
}

SqliteControllerRepository::~SqliteControllerRepository() = default;

void SqliteControllerRepository::setPlatformPreferredType(const int platformId, const int gamepadType) {
  std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "INSERT OR REPLACE INTO platform_preferences(platform_id, gamepad_type) "
                                   "VALUES(:platformId, :gamepadType);");
    query.bind(":platformId", platformId);
    query.bind(":gamepadType", gamepadType);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to set platform preference for {}: {}", platformId, e.what());
  }
}

void SqliteControllerRepository::clearPlatformPreferredType(const int platformId) {
  std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "DELETE FROM platform_preferences WHERE platform_id = :platformId;");
    query.bind(":platformId", platformId);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to clear platform preference for {}: {}", platformId, e.what());
  }
}

std::optional<int> SqliteControllerRepository::getPlatformPreferredType(const int platformId) const {
  std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "SELECT gamepad_type FROM platform_preferences WHERE platform_id = :platformId;");
    query.bind(":platformId", platformId);
    if (query.executeStep()) {
      return query.getColumn("gamepad_type").getInt();
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to read platform preference for {}: {}", platformId, e.what());
  }

  return std::nullopt;
}

std::optional<DeviceInfo> SqliteControllerRepository::getDeviceInfo(DeviceIdentifier identifier) const {
  std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "SELECT * FROM devices WHERE vendor_id = :vendorId AND product_id = :productId "
                                   "AND product_version = :productVersion;");
    query.bind(":vendorId", identifier.vendorId);
    query.bind(":productId", identifier.productId);
    query.bind(":productVersion", identifier.productVersion);

    if (query.executeStep()) {
      return DeviceInfo{
          .displayName = query.getColumn("display_name").getString(),
          .profileId = query.getColumn("active_profile_id").getInt(),
      };
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to read device info for {}: {}", identifier.deviceName, e.what());
  }

  spdlog::debug("Device info not found for: {}", identifier.deviceName);
  return std::nullopt;
}

void SqliteControllerRepository::updateDeviceInfo(DeviceIdentifier identifier, const DeviceInfo &info) {
  std::lock_guard lock(m_mutex);
  try {
    SQLite::Statement query(*m_db, "INSERT OR REPLACE INTO devices(device_name, device_type, vendor_id, product_id, "
                                   "product_version, display_name, active_profile_id, created_at) "
                                   "VALUES(:deviceName, :deviceType, :vendorId, :productId, :productVersion, "
                                   ":displayName, :activeProfileId, :createdAt);");
    query.bind(":deviceName", identifier.deviceName);
    query.bind(":deviceType", static_cast<int>(identifier.type));
    query.bind(":vendorId", identifier.vendorId);
    query.bind(":productId", identifier.productId);
    query.bind(":productVersion", identifier.productVersion);
    query.bind(":displayName", info.displayName);
    query.bind(":activeProfileId", info.profileId);
    query.bind(":createdAt", nowMs());
    query.exec();
    spdlog::debug("Updated device info for: {}", identifier.deviceName);
  } catch (const std::exception &e) {
    spdlog::error("Failed to update device info: {}", e.what());
  }
}

namespace {
void seedShortcuts(ShortcutMapping &mapping, const std::string &presetId, const DeviceType device) {
  const auto *preset = ShortcutRegistry::instance().findPreset(presetId);
  if (!preset) {
    if (!presetId.empty()) {
      spdlog::warn("Profile asks for shortcut preset '{}', which the catalog "
                   "doesn't declare; it starts unbound",
                   presetId);
    }
    return;
  }

  if (!preset->bindings.contains(device)) {
    return;
  }
  for (const auto &[id, sources] : preset->bindings.at(device)) {
    if (!sources.empty()) {
      mapping.setBindings(id, sources);
    }
  }

  mapping.sync();
}
} // namespace

void SqliteControllerRepository::loadProfileContents(const std::shared_ptr<GamepadProfile> &profile) {
  std::lock_guard lock(m_mutex);

  try {
    SQLite::Statement query(*m_db, "SELECT controller_type, data FROM bindings WHERE profile_id = :profileId;");
    query.bind(":profileId", profile->getId());
    while (query.executeStep()) {
      const auto data = nlohmann::json::parse(query.getColumn("data").getString(), nullptr, false);
      profile->setOverrides(platforms::ControllerTypeId{query.getColumn("controller_type").getString()},
                            bindingSetFromJson(data));
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to read bindings for profile {}: {}", profile->getId(), e.what());
  }

  try {
    SQLite::Statement query(*m_db, "SELECT content_hash, controller_type, data FROM game_bindings "
                                   "WHERE profile_id = :profileId;");
    query.bind(":profileId", profile->getId());
    while (query.executeStep()) {
      const auto data = nlohmann::json::parse(query.getColumn("data").getString(), nullptr, false);
      profile->setGameOverrides(query.getColumn("content_hash").getString(),
                                platforms::ControllerTypeId{query.getColumn("controller_type").getString()},
                                bindingSetFromJson(data));
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to read game bindings for profile {}: {}", profile->getId(), e.what());
  }

  profile->setBindingsSync([id = profile->getId(), this](const platforms::ControllerTypeId &type,
                                                          const BindingSet &overrides) {
    saveBindings(id, type, overrides);
  });
  profile->setGameBindingsSync([id = profile->getId(), this](const std::string &game,
                                                              const platforms::ControllerTypeId &type,
                                                              const BindingSet &overrides) {
    saveGameBindings(id, game, type, overrides);
  });

  const auto syncShortcuts = [id = profile->getId(), this](const ShortcutMapping &mapping) {
    std::lock_guard syncLock(m_mutex);
    try {
      SQLite::Statement update(*m_db,
                               "UPDATE shortcuts SET mapping_data = :mappingData WHERE profile_id = :profileId;");
      update.bind(":mappingData", mapping.serialize());
      update.bind(":profileId", id);
      update.exec();
    } catch (const std::exception &e) {
      spdlog::error("Failed to update shortcuts: {}", e.what());
    }
  };

  bool hasRow = false;
  std::string mappingData;
  try {
    SQLite::Statement query(*m_db, "SELECT mapping_data FROM shortcuts WHERE profile_id = :profileId;");
    query.bind(":profileId", profile->getId());
    if (query.executeStep()) {
      hasRow = true;
      mappingData = query.getColumn("mapping_data").getString();
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to read shortcuts for profile {}: {}", profile->getId(), e.what());
  }

  if (hasRow) {
    auto shortcutMapping = std::make_shared<ShortcutMapping>(syncShortcuts);
    shortcutMapping->deserialize(mappingData);
    profile->setShortcutMapping(shortcutMapping);
  } else {
    try {
      SQLite::Statement insert(*m_db, "INSERT INTO shortcuts(profile_id, mapping_data, created_at) "
                                      "VALUES(:profileId, :mappingData, :createdAt);");
      insert.bind(":profileId", profile->getId());
      insert.bind(":mappingData", "");
      insert.bind(":createdAt", nowMs());
      insert.exec();
    } catch (const std::exception &e) {
      spdlog::error("Failed to create shortcuts for profile ID {}: {}", profile->getId(), e.what());
    }

    auto shortcutMapping = std::make_shared<ShortcutMapping>(syncShortcuts);
    seedShortcuts(*shortcutMapping, profile->getPresetId(),
                  profile->isKeyboardProfile() ? DeviceType::Keyboard : DeviceType::Gamepad);
    profile->setShortcutMapping(shortcutMapping);
  }
}

std::shared_ptr<GamepadProfile> SqliteControllerRepository::createProfile(const std::string name,
                                                                          const DeviceType device) {
  std::lock_guard lock(m_mutex);

  const auto presetId = ShortcutRegistry::instance().defaultPresetId();

  int newId = -1;
  try {
    SQLite::Statement query(*m_db, "INSERT INTO profiles(name, kind, builtin, based_on_type, icon, analog_json, "
                                   "preset_id, created_at, updated_at) "
                                   "VALUES(:name, :kind, 0, -1, '', :analog, :presetId, :createdAt, :updatedAt);");
    const auto now = nowMs();
    query.bind(":name", name);
    query.bind(":kind", device == DeviceType::Keyboard ? 1 : 0);
    query.bind(":analog", serializeAnalog(AnalogSettings{}));
    query.bind(":presetId", presetId);
    query.bind(":createdAt", now);
    query.bind(":updatedAt", now);
    query.exec();
    newId = static_cast<int>(m_db->getLastInsertRowid());
  } catch (const std::exception &e) {
    spdlog::error("Failed to create new profile: {}", e.what());
    return nullptr;
  }

  auto profile = std::make_shared<GamepadProfile>(newId);
  profile->setName(name);
  profile->setIsKeyboardProfile(device == DeviceType::Keyboard);
  profile->setPresetId(presetId);
  loadProfileContents(profile);

  m_profiles.emplace_back(profile);
  return profile;
}

std::shared_ptr<GamepadProfile> SqliteControllerRepository::getProfile(const int id) {
  std::lock_guard lock(m_mutex);

  for (const auto &profile : m_profiles) {
    if (profile->getId() == id) {
      return profile;
    }
  }

  std::shared_ptr<GamepadProfile> profile;
  try {
    SQLite::Statement query(*m_db, "SELECT * FROM profiles WHERE id = :id;");
    query.bind(":id", id);
    if (!query.executeStep()) {
      spdlog::error("Profile with ID {} not found", id);
      return nullptr;
    }

    profile = std::make_shared<GamepadProfile>(query.getColumn("id").getInt());
    profile->setName(query.getColumn("name").getString());
    profile->setIsKeyboardProfile(query.getColumn("kind").getInt() == 1);
    profile->setBuiltin(query.getColumn("builtin").getInt() != 0);
    profile->setBasedOnType(query.getColumn("based_on_type").getInt());
    profile->setIcon(query.getColumn("icon").getString());
    profile->setPresetId(query.getColumn("preset_id").getString());
    profile->setDefaultAnalogSettings(deserializeAnalog(query.getColumn("analog_json").getString()));
  } catch (const std::exception &e) {
    spdlog::error("Failed to read profile {}: {}", id, e.what());
    return nullptr;
  }

  loadProfileContents(profile);

  m_profiles.emplace_back(profile);
  return profile;
}

std::vector<std::shared_ptr<GamepadProfile>> SqliteControllerRepository::listProfiles() {
  std::lock_guard lock(m_mutex);

  std::vector<int> ids;
  try {
    SQLite::Statement query(*m_db, "SELECT id FROM profiles ORDER BY id;");
    while (query.executeStep()) {
      ids.push_back(query.getColumn("id").getInt());
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to list profiles: {}", e.what());
    return {};
  }

  std::vector<std::shared_ptr<GamepadProfile>> result;
  for (const int id : ids) {
    if (auto profile = getProfile(id)) {
      result.emplace_back(profile);
    }
  }
  return result;
}

std::shared_ptr<GamepadProfile> SqliteControllerRepository::cloneProfile(const int sourceId, std::string newName) {
  std::lock_guard lock(m_mutex);

  const auto source = getProfile(sourceId);
  if (!source) {
    spdlog::error("Cannot clone: source profile {} not found", sourceId);
    return nullptr;
  }

  auto clone =
      createProfile(std::move(newName), source->isKeyboardProfile() ? DeviceType::Keyboard : DeviceType::Gamepad);
  if (!clone) {
    return nullptr;
  }

  setProfileAnalogSettings(clone->getId(), source->getDefaultAnalogSettings());

  for (auto &[type, overrides] : source->getAllOverrides()) {
    clone->setOverrides(type, std::move(overrides));
  }

  for (auto &[game, types] : source->getAllGameOverrides()) {
    for (auto &[type, overrides] : types) {
      clone->setGameOverrides(game, type, std::move(overrides));
    }
  }

  if (source->getShortcutMapping() && clone->getShortcutMapping()) {
    clone->getShortcutMapping()->deserialize(source->getShortcutMapping()->serialize());
    clone->getShortcutMapping()->sync();
  }

  return clone;
}

bool SqliteControllerRepository::deleteProfile(const int id) {
  std::lock_guard lock(m_mutex);

  const auto profile = getProfile(id);
  if (profile && profile->isBuiltin()) {
    spdlog::warn("Refusing to delete built-in profile {}", id);
    return false;
  }

  try {
    for (const char *sql : {"DELETE FROM profiles WHERE id = :id;", "DELETE FROM bindings WHERE profile_id = :id;",
                            "DELETE FROM game_bindings WHERE profile_id = :id;",
                            "DELETE FROM shortcuts WHERE profile_id = :id;"}) {
      SQLite::Statement query(*m_db, sql);
      query.bind(":id", id);
      query.exec();
    }
  } catch (const std::exception &e) {
    spdlog::error("Failed to delete profile {}: {}", id, e.what());
    return false;
  }

  std::erase_if(m_profiles, [id](const std::shared_ptr<GamepadProfile> &p) { return p->getId() == id; });
  return true;
}

bool SqliteControllerRepository::renameProfile(const int id, std::string newName) {
  std::lock_guard lock(m_mutex);

  try {
    SQLite::Statement query(*m_db, "UPDATE profiles SET name = :name, updated_at = :updatedAt WHERE id = :id;");
    query.bind(":name", newName);
    query.bind(":updatedAt", nowMs());
    query.bind(":id", id);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to rename profile {}: {}", id, e.what());
    return false;
  }

  if (const auto profile = getProfile(id)) {
    profile->setName(std::move(newName));
  }
  return true;
}

void SqliteControllerRepository::setProfileAnalogSettings(const int profileId, const AnalogSettings &settings) {
  std::lock_guard lock(m_mutex);

  try {
    SQLite::Statement query(*m_db,
                            "UPDATE profiles SET analog_json = :analog, updated_at = :updatedAt WHERE id = :id;");
    query.bind(":analog", serializeAnalog(settings));
    query.bind(":updatedAt", nowMs());
    query.bind(":id", profileId);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to update analog settings for profile {}: {}", profileId, e.what());
    return;
  }

  if (const auto profile = getProfile(profileId)) {
    profile->setDefaultAnalogSettings(settings);
  }
}

void SqliteControllerRepository::setProfilePresetId(const int profileId, const std::string &presetId) {
  std::lock_guard lock(m_mutex);

  try {
    SQLite::Statement query(*m_db,
                            "UPDATE profiles SET preset_id = :presetId, updated_at = :updatedAt WHERE id = :id;");
    query.bind(":presetId", presetId);
    query.bind(":updatedAt", nowMs());
    query.bind(":id", profileId);
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to update preset for profile {}: {}", profileId, e.what());
    return;
  }

  if (const auto profile = getProfile(profileId)) {
    profile->setPresetId(presetId);
  }
}

std::string SqliteControllerRepository::exportProfile(const int id) {
  std::lock_guard lock(m_mutex);

  const auto profile = getProfile(id);
  if (!profile) {
    return {};
  }

  nlohmann::json bindings = nlohmann::json::array();
  for (const auto &[type, overrides] : profile->getAllOverrides()) {
    bindings.push_back({{"controller_type", type.value}, {"data", bindingSetToJson(overrides)}});
  }

  nlohmann::json games = nlohmann::json::array();
  for (const auto &[game, types] : profile->getAllGameOverrides()) {
    nlohmann::json gameBindings = nlohmann::json::array();
    for (const auto &[type, overrides] : types) {
      gameBindings.push_back({{"controller_type", type.value}, {"data", bindingSetToJson(overrides)}});
    }
    games.push_back({{"game", game}, {"bindings", gameBindings}});
  }

  nlohmann::json j;
  j["version"] = 5;
  j["name"] = profile->getName();
  j["keyboard"] = profile->isKeyboardProfile();
  j["analog"] = profile->getDefaultAnalogSettings();
  j["bindings"] = bindings;
  j["games"] = games;
  if (profile->getShortcutMapping()) {
    j["shortcuts"] = profile->getShortcutMapping()->serialize();
  }
  return j.dump(2);
}

std::shared_ptr<GamepadProfile> SqliteControllerRepository::importProfile(const std::string &json) {
  std::lock_guard lock(m_mutex);

  const auto j = nlohmann::json::parse(json, nullptr, false);
  if (j.is_discarded() || !j.is_object()) {
    spdlog::error("Cannot import profile: invalid JSON");
    return nullptr;
  }

  std::string baseName = j.value("name", std::string("Imported Profile"));
  std::string name = baseName;
  std::shared_ptr<GamepadProfile> profile;
  for (int attempt = 1; attempt <= 100; ++attempt) {
    profile = createProfile(name, j.value("keyboard", false) ? DeviceType::Keyboard : DeviceType::Gamepad);
    if (profile) {
      break;
    }
    name = baseName + " (" + std::to_string(attempt) + ")";
  }
  if (!profile) {
    return nullptr;
  }

  if (j.contains("analog")) {
    setProfileAnalogSettings(profile->getId(), j.at("analog").get<AnalogSettings>());
  }

  // Before version 5 a keyboard profile's keys were Qt key codes, so it keeps what it was seeded with instead
  if (profile->isKeyboardProfile() && j.value("version", 0) < 5) {
    return profile;
  }

  if (j.contains("bindings") && j.at("bindings").is_array()) {
    for (const auto &item : j.at("bindings")) {
      if (!item.is_object() || !item.contains("controller_type") || !item.contains("data")) {
        continue;
      }
      profile->setOverrides(platforms::ControllerTypeId{item.at("controller_type").get<std::string>()},
                            bindingSetFromJson(item.at("data")));
    }
  }

  if (j.contains("games") && j.at("games").is_array()) {
    for (const auto &game : j.at("games")) {
      if (!game.is_object() || !game.contains("game") || !game.at("game").is_string() || !game.contains("bindings") ||
          !game.at("bindings").is_array()) {
        continue;
      }
      for (const auto &item : game.at("bindings")) {
        if (!item.is_object() || !item.contains("controller_type") || !item.contains("data")) {
          continue;
        }
        profile->setGameOverrides(game.at("game").get<std::string>(),
                                  platforms::ControllerTypeId{item.at("controller_type").get<std::string>()},
                                  bindingSetFromJson(item.at("data")));
      }
    }
  }

  if (j.contains("shortcuts") && profile->getShortcutMapping()) {
    profile->getShortcutMapping()->deserialize(j.at("shortcuts").get<std::string>());
    profile->getShortcutMapping()->sync();
  }

  return profile;
}

void SqliteControllerRepository::saveBindings(const int profileId, const platforms::ControllerTypeId &type,
                                              const BindingSet &overrides) {
  std::lock_guard lock(m_mutex);
  try {
    if (overrides.empty()) {
      SQLite::Statement query(*m_db, "DELETE FROM bindings WHERE profile_id = :profileId AND controller_type = :type;");
      query.bind(":profileId", profileId);
      query.bind(":type", type.value);
      query.exec();
      return;
    }

    SQLite::Statement query(*m_db, "INSERT OR REPLACE INTO bindings(profile_id, controller_type, data) "
                                   "VALUES(:profileId, :type, :data);");
    query.bind(":profileId", profileId);
    query.bind(":type", type.value);
    query.bind(":data", bindingSetToJson(overrides).dump());
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to save {} bindings for profile {}: {}", type.value, profileId, e.what());
  }
}

void SqliteControllerRepository::saveGameBindings(const int profileId, const std::string &game,
                                                  const platforms::ControllerTypeId &type,
                                                  const BindingSet &overrides) {
  std::lock_guard lock(m_mutex);
  try {
    if (overrides.empty()) {
      SQLite::Statement query(*m_db, "DELETE FROM game_bindings WHERE profile_id = :profileId "
                                     "AND content_hash = :game AND controller_type = :type;");
      query.bind(":profileId", profileId);
      query.bind(":game", game);
      query.bind(":type", type.value);
      query.exec();
      return;
    }

    SQLite::Statement query(*m_db, "INSERT OR REPLACE INTO game_bindings(profile_id, content_hash, controller_type, "
                                   "data) VALUES(:profileId, :game, :type, :data);");
    query.bind(":profileId", profileId);
    query.bind(":game", game);
    query.bind(":type", type.value);
    query.bind(":data", bindingSetToJson(overrides).dump());
    query.exec();
  } catch (const std::exception &e) {
    spdlog::error("Failed to save {} bindings for game {} on profile {}: {}", type.value, game, profileId, e.what());
  }
}

} // namespace firelight::input
