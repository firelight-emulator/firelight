#include <firelight/input/key.hpp>
#include <firelight/input/shortcut_registry.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>

#include <SQLiteCpp/Database.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace firelight::input {

namespace {
const platforms::ControllerTypeId N64{"n64.pad"};
const BindTarget N64_A{platforms::ControlId{"a"}};

Binding pad(const GamepadInput input) { return Binding{.source = {.type = SourceType::Button, .code = input}}; }

std::string tempDbPath() {
  namespace fs = std::filesystem;
  static std::atomic_int counter{0};
  const auto unique =
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++);
  return (fs::temp_directory_path() / ("fl_controllers_test_" + unique + ".db")).string();
}
} // namespace

static std::vector<InputSource> shortcut(const GamepadProfile &profile, const ShortcutId &id) {
  std::vector<InputSource> sources;
  const auto set = profile.effectiveBindings(ANY_CONTROLLER);
  if (const auto it = set->find(shortcutTarget(id)); it != set->end()) {
    for (const auto &binding : it->second) {
      sources.push_back(binding.source);
    }
  }
  return sources;
}

class ControllerRepositoryTest : public testing::Test {
protected:
  void TearDown() override { ShortcutRegistry::instance().clear(); }

  static void loadDefaults() {
    ShortcutRegistry::instance().loadFromString(R"({
      "actions": [{"id": "fast_forward"}, {"id": "save_state"},
                  {"id": "open_quick_menu"}],
      "defaults": {
        "gamepad": {"fast_forward": ["Select+RightTrigger"],
                    "open_quick_menu": ["Select+R3", "Select+Start"]},
        "keyboard": {"save_state": ["F1"]}
      }
    })");
  }

  SqliteControllerRepository m_repo{":memory:"};
};

TEST_F(ControllerRepositoryTest, CreateAndListProfiles) {
  const auto a = m_repo.createProfile("Alpha");
  const auto b = m_repo.createProfile("Beta");
  ASSERT_TRUE(a);
  ASSERT_TRUE(b);

  const auto all = m_repo.listProfiles();
  int found = 0;
  for (const auto &p : all) {
    if (p->getId() == a->getId() || p->getId() == b->getId()) {
      ++found;
    }
  }
  EXPECT_EQ(found, 2);
}

TEST_F(ControllerRepositoryTest, NewProfileUsesTheDefaults) {
  loadDefaults();

  const auto pad = m_repo.createProfile("SeededPad", DeviceType::Gamepad);
  ASSERT_TRUE(pad);
  EXPECT_FALSE(pad->isKeyboardProfile());

  const auto sources = shortcut(*pad, "fast_forward");
  ASSERT_EQ(sources.size(), 1u);
  EXPECT_EQ(sources[0].code, GamepadInput::RightTrigger);
  ASSERT_EQ(sources[0].modifiers.size(), 1u);
  EXPECT_EQ(sources[0].modifiers[0], GamepadInput::Select);

  EXPECT_EQ(shortcut(*pad, "open_quick_menu").size(), 2u);

  EXPECT_TRUE(shortcut(*pad, "save_state").empty());
}

TEST_F(ControllerRepositoryTest, KeyboardProfileUsesTheKeyboardDefaults) {
  loadDefaults();

  const auto keyboard = m_repo.createProfile("SeededKeys", DeviceType::Keyboard);
  ASSERT_TRUE(keyboard);
  EXPECT_TRUE(keyboard->isKeyboardProfile());

  const auto sources = shortcut(*keyboard, "save_state");
  ASSERT_EQ(sources.size(), 1u);
  EXPECT_EQ(sources[0].code, static_cast<int>(Key::F1));
  EXPECT_EQ(sources[0].type, SourceType::Key);

  EXPECT_TRUE(shortcut(*keyboard, "fast_forward").empty());
}

TEST_F(ControllerRepositoryTest, GlobalShortcutsApplyUntilAProfileChangesThem) {
  loadDefaults();
  const auto global = m_repo.getGlobalShortcutsProfile(DeviceType::Gamepad);
  ASSERT_TRUE(global);
  const auto first = m_repo.createProfile("First");
  const auto second = m_repo.createProfile("Second");
  const auto keyboard = m_repo.createProfile("Keys", DeviceType::Keyboard);
  const auto target = shortcutTarget("fast_forward");
  EXPECT_EQ(shortcut(*first, "fast_forward").at(0).code, RightTrigger);

  second->setBindings(ANY_CONTROLLER, target, {pad(WestFace)});
  global->setBindings(ANY_CONTROLLER, target, {pad(EastFace)});
  EXPECT_EQ(shortcut(*first, "fast_forward").at(0).code, EastFace);
  EXPECT_EQ(first->effectiveBindings(N64)->at(target).at(0).source.code, EastFace);
  EXPECT_EQ(shortcut(*second, "fast_forward").at(0).code, WestFace);
  EXPECT_TRUE(shortcut(*keyboard, "fast_forward").empty());
  EXPECT_TRUE(first->getAllOverrides().empty());

  second->resetBinding(ANY_CONTROLLER, target);
  EXPECT_EQ(shortcut(*second, "fast_forward").at(0).code, EastFace);

  global->resetBinding(ANY_CONTROLLER, target);
  EXPECT_EQ(shortcut(*first, "fast_forward").at(0).code, RightTrigger);
}

TEST_F(ControllerRepositoryTest, TheGlobalProfilesAreHiddenAndStay) {
  const auto pads = m_repo.getGlobalShortcutsProfile(DeviceType::Gamepad);
  const auto keys = m_repo.getGlobalShortcutsProfile(DeviceType::Keyboard);
  ASSERT_TRUE(pads && keys);
  EXPECT_NE(pads->getId(), keys->getId());
  EXPECT_TRUE(keys->isKeyboardProfile());

  EXPECT_TRUE(m_repo.listProfiles().empty());
  EXPECT_FALSE(m_repo.deleteProfile(pads->getId()));
  EXPECT_EQ(m_repo.getGlobalShortcutsProfile(DeviceType::Gamepad), pads);
}

TEST(ControllerRepositoryFileTest, PersistedProfileStateIsReadBack) {
  namespace fs = std::filesystem;
  static std::atomic_int counter{0};
  const auto unique =
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++);
  const auto dbPath = (fs::temp_directory_path() / ("fl_controllers_test_" + unique + ".db")).string();

  ShortcutRegistry::instance().loadFromString(R"({
    "actions": [{"id": "fast_forward"}, {"id": "save_state"}, {"id": "open_quick_menu"}],
    "defaults": {
      "gamepad": {"fast_forward": ["Select+RightTrigger"], "open_quick_menu": ["Select+R3", "Select+Start"]},
      "keyboard": {"save_state": ["F1"]}
    }
  })");

  int keyboardId = -1;
  int padId = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto keyboard = repo.createProfile("ReloadKeys", DeviceType::Keyboard);
    const auto pad = repo.createProfile("ReloadPad", DeviceType::Gamepad);
    ASSERT_TRUE(keyboard);
    ASSERT_TRUE(pad);
    keyboardId = keyboard->getId();
    padId = pad->getId();
  }

  {
    SqliteControllerRepository reopened(dbPath);

    const auto loadedKeyboard = reopened.getProfile(keyboardId);
    ASSERT_TRUE(loadedKeyboard);
    EXPECT_TRUE(loadedKeyboard->isKeyboardProfile());

    const auto loadedPad = reopened.getProfile(padId);
    ASSERT_TRUE(loadedPad);
    EXPECT_FALSE(loadedPad->isKeyboardProfile());
    EXPECT_EQ(shortcut(*loadedPad, "fast_forward").size(), 1u);
  }

  ShortcutRegistry::instance().clear();
  std::error_code ec;
  fs::remove(dbPath, ec);
}

TEST_F(ControllerRepositoryTest, ProfileWithNoDefaultsStartsUnbound) {
  const auto profile = m_repo.createProfile("Bare", DeviceType::Gamepad);
  ASSERT_TRUE(profile);
  EXPECT_TRUE(shortcut(*profile, "fast_forward").empty());
}

TEST_F(ControllerRepositoryTest, SetProfileAnalogSettingsPersistsToProfile) {
  const auto profile = m_repo.createProfile("Tuned");
  ASSERT_TRUE(profile);

  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.12f;
  settings.rightStick.sensitivity = 1.4f;
  m_repo.setProfileAnalogSettings(profile->getId(), settings);

  EXPECT_EQ(profile->getDefaultAnalogSettings(), settings);
}

TEST_F(ControllerRepositoryTest, CloneCopiesAnalogSettings) {
  const auto src = m_repo.createProfile("Source");
  ASSERT_TRUE(src);

  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.2f;
  m_repo.setProfileAnalogSettings(src->getId(), settings);

  const auto clone = m_repo.cloneProfile(src->getId(), "Clone");
  ASSERT_TRUE(clone);
  EXPECT_NE(clone->getId(), src->getId());
  EXPECT_EQ(clone->getDefaultAnalogSettings(), settings);
}

TEST_F(ControllerRepositoryTest, DeleteProfileRemovesIt) {
  const auto profile = m_repo.createProfile("Doomed");
  ASSERT_TRUE(profile);
  const auto id = profile->getId();

  EXPECT_TRUE(m_repo.deleteProfile(id));
  EXPECT_EQ(m_repo.getProfile(id), nullptr);
}

TEST_F(ControllerRepositoryTest, ExportImportRoundTrip) {
  const auto src = m_repo.createProfile("Exportable");
  ASSERT_TRUE(src);

  AnalogSettings settings;
  settings.leftStick.innerDeadzone = 0.17f;
  m_repo.setProfileAnalogSettings(src->getId(), settings);
  src->setBindings(N64, N64_A, {pad(EastFace)});
  src->setBindings(N64, BindTarget{platforms::ControlId{"b"}}, {});

  const auto json = m_repo.exportProfile(src->getId());
  ASSERT_FALSE(json.empty());

  const auto imported = m_repo.importProfile(json);
  ASSERT_TRUE(imported);
  EXPECT_NE(imported->getId(), src->getId());
  EXPECT_FALSE(imported->isKeyboardProfile());
  EXPECT_EQ(imported->getDefaultAnalogSettings(), settings);
  EXPECT_EQ(imported->getAllOverrides(), src->getAllOverrides());
}

TEST_F(ControllerRepositoryTest, ExportImportKeepsGameBindings) {
  const auto src = m_repo.createProfile("WithGames");
  ASSERT_TRUE(src);
  src->setGameBindings("zelda", N64, N64_A, {pad(EastFace)});
  src->setGameBindings("mario", N64, N64_A, {});

  const auto imported = m_repo.importProfile(m_repo.exportProfile(src->getId()));

  ASSERT_TRUE(imported);
  EXPECT_EQ(imported->getAllGameOverrides(), src->getAllGameOverrides());
}

TEST_F(ControllerRepositoryTest, ExportImportKeepsAKeyboardProfileAKeyboardProfile) {
  const auto src = m_repo.createProfile("Keys", DeviceType::Keyboard);
  ASSERT_TRUE(src);

  const auto imported = m_repo.importProfile(m_repo.exportProfile(src->getId()));
  ASSERT_TRUE(imported);
  EXPECT_TRUE(imported->isKeyboardProfile());
}

TEST_F(ControllerRepositoryTest, ImportSkipsMappingsFromBeforeBindings) {
  const auto imported = m_repo.importProfile(R"({
    "version": 3, "name": "Old",
    "analog": {"leftStick": {"innerDeadzone": 0.2}},
    "mappings": [{"platform_id": 1, "controller_type": 1, "data": {"bindings": {"0": [{"source": {"type": "button", "code": 8}}]}}}]
  })");

  ASSERT_TRUE(imported);
  EXPECT_EQ(imported->getName(), "Old");
  EXPECT_FLOAT_EQ(imported->getDefaultAnalogSettings().leftStick.innerDeadzone, 0.2f);
  EXPECT_TRUE(imported->getAllOverrides().empty());
}

TEST_F(ControllerRepositoryTest, AnOldKeyboardExportKeepsItsSeededKeys) {
  const auto keys = m_repo.createProfile("OldKeys", DeviceType::Keyboard);
  const auto pads = m_repo.createProfile("OldPads");
  ASSERT_TRUE(keys && pads);
  keys->setBindings(N64, N64_A, {Binding{.source = {.type = SourceType::Key, .code = 0x5A}}});
  pads->setBindings(N64, N64_A, {pad(EastFace)});

  const auto asVersion4 = [this](const int id) {
    auto j = nlohmann::json::parse(m_repo.exportProfile(id));
    j["version"] = 4;
    return j.dump();
  };

  const auto importedKeys = m_repo.importProfile(asVersion4(keys->getId()));
  const auto importedPads = m_repo.importProfile(asVersion4(pads->getId()));

  ASSERT_TRUE(importedKeys && importedPads);
  EXPECT_TRUE(importedKeys->getAllOverrides().empty());
  EXPECT_EQ(importedPads->getAllOverrides(), pads->getAllOverrides());
}

TEST_F(ControllerRepositoryTest, DeviceInfoLookupByVendorProductVersion) {
  const auto profile = m_repo.createProfile("For Device");
  ASSERT_TRUE(profile);

  const DeviceIdentifier identifier{
      .deviceName = "Xbox Controller",
      .type = DeviceType::Gamepad,
      .vendorId = 1118,
      .productId = 654,
      .productVersion = 272,
  };
  m_repo.updateDeviceInfo(identifier, DeviceInfo{"My Xbox", profile->getId()});

  const auto found = m_repo.getDeviceInfo(DeviceIdentifier{
      .deviceName = "Xbox Controller #2",
      .type = DeviceType::Gamepad,
      .vendorId = 1118,
      .productId = 654,
      .productVersion = 272,
  });
  ASSERT_TRUE(found.has_value());
  EXPECT_EQ(found->profileId, profile->getId());
  EXPECT_EQ(found->displayName, "My Xbox");

  const DeviceIdentifier other{.vendorId = 1118, .productId = 999, .productVersion = 272};
  EXPECT_FALSE(m_repo.getDeviceInfo(other).has_value());
}

TEST_F(ControllerRepositoryTest, PlatformPreferredTypeRoundTrip) {
  constexpr int platformId = 7;
  EXPECT_FALSE(m_repo.getPlatformPreferredType(platformId).has_value());

  m_repo.setPlatformPreferredType(platformId, NINTENDO_NSO_N64);
  const auto preferred = m_repo.getPlatformPreferredType(platformId);
  ASSERT_TRUE(preferred.has_value());
  EXPECT_EQ(preferred.value(), static_cast<int>(NINTENDO_NSO_N64));

  m_repo.setPlatformPreferredType(platformId, SONY_DUALSENSE);
  EXPECT_EQ(m_repo.getPlatformPreferredType(platformId).value(), static_cast<int>(SONY_DUALSENSE));

  m_repo.clearPlatformPreferredType(platformId);
  EXPECT_FALSE(m_repo.getPlatformPreferredType(platformId).has_value());
}

TEST_F(ControllerRepositoryTest, RenameProfilePersists) {
  const auto profile = m_repo.createProfile("Old Name");
  ASSERT_TRUE(profile);

  EXPECT_TRUE(m_repo.renameProfile(profile->getId(), "New Name"));
  EXPECT_EQ(profile->getName(), "New Name");

  bool found = false;
  for (const auto &p : m_repo.listProfiles()) {
    if (p->getId() == profile->getId()) {
      found = true;
      EXPECT_EQ(p->getName(), "New Name");
    }
  }
  EXPECT_TRUE(found);
}

TEST_F(ControllerRepositoryTest, GetProfileReturnsCachedInstance) {
  const auto created = m_repo.createProfile("Cached");
  ASSERT_TRUE(created);
  EXPECT_EQ(m_repo.getProfile(created->getId()), created);
}

TEST_F(ControllerRepositoryTest, CloneCopiesBindings) {
  const auto src = m_repo.createProfile("BindingSrc", DeviceType::Keyboard);
  ASSERT_TRUE(src);
  src->setBindings(N64, N64_A, {pad(EastFace)});

  const auto clone = m_repo.cloneProfile(src->getId(), "BindingClone");
  ASSERT_TRUE(clone);
  EXPECT_TRUE(clone->isKeyboardProfile());
  EXPECT_EQ(clone->getAllOverrides(), src->getAllOverrides());

  clone->resetBinding(N64, N64_A);
  EXPECT_FALSE(src->getOverrides(N64).empty());
}

TEST_F(ControllerRepositoryTest, CloneCopiesGameBindings) {
  const auto src = m_repo.createProfile("GameSrc");
  ASSERT_TRUE(src);
  src->setGameBindings("zelda", N64, N64_A, {pad(EastFace)});

  const auto clone = m_repo.cloneProfile(src->getId(), "GameClone");

  ASSERT_TRUE(clone);
  EXPECT_EQ(clone->getAllGameOverrides(), src->getAllGameOverrides());
}

TEST(ControllerRepositoryFileTest, BindingsAreReadBack) {
  const auto dbPath = tempDbPath();

  int id = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("Bound");
    ASSERT_TRUE(profile);
    id = profile->getId();
    profile->setBindings(N64, N64_A, {pad(EastFace)});
    profile->setBindings(platforms::ControllerTypeId{"snes.pad"}, BindTarget{platforms::ControlId{"x"}}, {});
    profile->resetBinding(platforms::ControllerTypeId{"snes.pad"}, BindTarget{platforms::ControlId{"x"}});
  }

  {
    SqliteControllerRepository reopened(dbPath);
    const auto profile = reopened.getProfile(id);
    ASSERT_TRUE(profile);

    const auto overrides = profile->getAllOverrides();
    ASSERT_EQ(overrides.size(), 1u); // the reset SNES type left nothing behind
    EXPECT_EQ(overrides.at(N64).at(N64_A), std::vector{pad(EastFace)});
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, GameBindingsAreReadBackForTheirProfile) {
  const auto dbPath = tempDbPath();

  int id = -1;
  int otherId = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("Bound");
    const auto other = repo.createProfile("Other");
    ASSERT_TRUE(profile && other);
    id = profile->getId();
    otherId = other->getId();
    profile->setGameBindings("zelda", N64, N64_A, {pad(EastFace)});
    profile->setGameBindings("mario", N64, N64_A, {pad(EastFace)});
    profile->resetGameBinding("mario", N64, N64_A);
  }

  {
    SqliteControllerRepository reopened(dbPath);
    const auto profile = reopened.getProfile(id);
    ASSERT_TRUE(profile);
    EXPECT_EQ(profile->gamesWithOverrides(), std::vector<std::string>{"zelda"});
    EXPECT_EQ(profile->getGameOverrides("zelda", N64).at(N64_A), std::vector{pad(EastFace)});
    EXPECT_TRUE(reopened.getProfile(otherId)->gamesWithOverrides().empty());
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, DeletingAProfileDeletesItsGameBindings) {
  const auto dbPath = tempDbPath();
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("Doomed");
    ASSERT_TRUE(profile);
    profile->setGameBindings("zelda", N64, N64_A, {pad(EastFace)});
    repo.deleteProfile(profile->getId());
  }
  {
    SQLite::Database db(dbPath);
    EXPECT_EQ(db.execAndGet("SELECT COUNT(*) FROM game_bindings").getInt(), 0);
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, GameBindingsFromBeforeProfilesOwnedThemAreDropped) {
  const auto dbPath = tempDbPath();
  { SqliteControllerRepository fresh(dbPath); }
  {
    // Back to version 3
    SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
    db.exec("DROP TABLE game_bindings;");
    db.exec("CREATE TABLE game_bindings(content_hash TEXT NOT NULL, device_kind INTEGER NOT NULL, "
            "controller_type TEXT NOT NULL, data TEXT NOT NULL, UNIQUE(content_hash, device_kind, controller_type));");
    db.exec("INSERT INTO game_bindings VALUES('zelda', 0, 'n64.pad', '[]');");
    db.exec("PRAGMA user_version = 3;");
  }

  int id = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("After");
    ASSERT_TRUE(profile);
    id = profile->getId();
    profile->setGameBindings("mario", N64, N64_A, {pad(EastFace)});
  }

  {
    SQLite::Database db(dbPath);
    EXPECT_EQ(db.execAndGet("PRAGMA user_version").getInt(), 8);
    SQLite::Statement rows(db, "SELECT profile_id, content_hash FROM game_bindings;");
    ASSERT_TRUE(rows.executeStep());
    EXPECT_EQ(rows.getColumn(0).getInt(), id);
    EXPECT_EQ(rows.getColumn(1).getString(), "mario");
    EXPECT_FALSE(rows.executeStep()); // zelda's row went with the old table
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, OnlyChangedShortcutsAreSaved) {
  const auto dbPath = tempDbPath();
  ShortcutRegistry::instance().loadFromString(R"({
    "actions": [{"id": "fast_forward"}, {"id": "save_state"}],
    "defaults": {"gamepad": {"fast_forward": ["RightTrigger"], "save_state": ["L3"]}}
  })");

  int id = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("Pad");
    ASSERT_TRUE(profile);
    id = profile->getId();
    profile->setBindings(ANY_CONTROLLER, shortcutTarget("save_state"), {pad(EastFace)});
  }

  ShortcutRegistry::instance().loadFromString(R"({
    "actions": [{"id": "fast_forward"}, {"id": "save_state"}],
    "defaults": {"gamepad": {"fast_forward": ["LeftTrigger"], "save_state": ["R3"]}}
  })");

  {
    SqliteControllerRepository reopened(dbPath);
    const auto profile = reopened.getProfile(id);
    ASSERT_TRUE(profile);
    EXPECT_EQ(shortcut(*profile, "save_state").at(0).code, EastFace);
    EXPECT_EQ(shortcut(*profile, "fast_forward").at(0).code, LeftTrigger);
  }

  ShortcutRegistry::instance().clear();
  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, GlobalShortcutsAreSaved) {
  const auto dbPath = tempDbPath();
  int id = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.createProfile("Pad");
    ASSERT_TRUE(profile);
    id = profile->getId();
    repo.getGlobalShortcutsProfile(DeviceType::Gamepad)
        ->setBindings(ANY_CONTROLLER, shortcutTarget("save_state"), {pad(EastFace)});
  }

  {
    SqliteControllerRepository reopened(dbPath);
    const auto profile = reopened.getProfile(id);
    ASSERT_TRUE(profile);
    EXPECT_EQ(shortcut(*profile, "save_state").at(0).code, EastFace);
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, KeyboardBindingsSavedAsQtKeysAreCleared) {
  const auto dbPath = tempDbPath();
  int keysId = -1;
  int padsId = -1;
  {
    SqliteControllerRepository repo(dbPath);
    const auto keys = repo.createProfile("Keys", DeviceType::Keyboard);
    const auto pads = repo.createProfile("Pads");
    ASSERT_TRUE(keys && pads);
    keysId = keys->getId();
    padsId = pads->getId();
    keys->setBindings(N64, N64_A, {Binding{.source = {.type = SourceType::Key, .code = 0x5A}}});
    keys->setGameBindings("zelda", N64, N64_A, {});
    pads->setBindings(N64, N64_A, {pad(EastFace)});
  }
  {
    SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
    db.exec("PRAGMA user_version = 4;");
  }

  {
    SqliteControllerRepository reopened(dbPath);
    EXPECT_TRUE(reopened.getProfile(keysId)->getAllOverrides().empty());
    EXPECT_TRUE(reopened.getProfile(keysId)->gamesWithOverrides().empty());
    EXPECT_FALSE(reopened.getProfile(padsId)->getAllOverrides().empty());
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

TEST(ControllerRepositoryFileTest, OpeningAnOldDatabaseDropsItsMappingsAndGameOverrides) {
  const auto dbPath = tempDbPath();
  {
    // Version 1, as it was before bindings had their own table
    SQLite::Database db(dbPath, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE profiles(id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE, kind INTEGER NOT "
            "NULL DEFAULT 0, builtin INTEGER NOT NULL DEFAULT 0, based_on_type INTEGER NOT NULL DEFAULT -1, icon TEXT, "
            "analog_json TEXT, preset_id TEXT NOT NULL DEFAULT '', created_at INTEGER NOT NULL, updated_at INTEGER "
            "NOT NULL);");
    db.exec("CREATE TABLE mappings(id INTEGER PRIMARY KEY AUTOINCREMENT, profile_id INTEGER NOT NULL, platform_id "
            "INTEGER NOT NULL, controller_type INTEGER NOT NULL, mapping_data TEXT, created_at INTEGER NOT NULL);");
    db.exec("CREATE TABLE game_overrides(id INTEGER PRIMARY KEY AUTOINCREMENT, content_hash TEXT NOT NULL UNIQUE, "
            "profile_id INTEGER NOT NULL, created_at INTEGER NOT NULL);");
    db.exec("INSERT INTO game_overrides(content_hash, profile_id, created_at) VALUES('abc', 1, 0);");
    db.exec("INSERT INTO profiles(name, created_at, updated_at) VALUES('Old', 0, 0);");
    db.exec("INSERT INTO mappings(profile_id, platform_id, controller_type, mapping_data, created_at) "
            "VALUES(1, 1, 1, '{}', 0);");
    db.exec("PRAGMA user_version = 1;");
  }

  {
    SqliteControllerRepository repo(dbPath);
    const auto profile = repo.getProfile(1);
    ASSERT_TRUE(profile);
    EXPECT_EQ(profile->getName(), "Old");
    EXPECT_TRUE(profile->getAllOverrides().empty());
  }

  {
    SQLite::Database db(dbPath, SQLite::OPEN_READONLY);
    EXPECT_EQ(db.execAndGet("PRAGMA user_version").getInt(), 8);
    EXPECT_FALSE(db.tableExists("mappings"));
    EXPECT_TRUE(db.tableExists("bindings"));
    EXPECT_FALSE(db.tableExists("game_overrides"));
    EXPECT_FALSE(db.tableExists("shortcuts"));
    EXPECT_EQ(db.execAndGet("SELECT COUNT(*) FROM pragma_table_info('profiles') WHERE name = 'preset_id';").getInt(),
              0);
    EXPECT_TRUE(db.tableExists("game_bindings"));
  }

  std::error_code ec;
  std::filesystem::remove(dbPath, ec);
}

}
