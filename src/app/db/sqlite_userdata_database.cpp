#include "sqlite_userdata_database.hpp"

#include <QSqlError>
#include <QSqlQuery>
#include <spdlog/spdlog.h>

namespace firelight::db {
  constexpr auto DATABASE_PREFIX = "userdata_";

  SqliteUserdataDatabase::SqliteUserdataDatabase(
    const QString &dbFile)
    : m_database_path(dbFile) {
    m_database = QSqlDatabase::addDatabase("QSQLITE", "userdata");
    m_database.setDatabaseName(dbFile);
    if (!m_database.open()) {
      throw std::runtime_error("Couldn't open Userdata database");
    }

    QSqlQuery createControllerProfiles(m_database);
    createControllerProfiles.prepare("CREATE TABLE IF NOT EXISTS controller_profiles("
      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
      "display_name TEXT NOT NULL);");

    if (!createControllerProfiles.exec()) {
      spdlog::error("Table creation failed: {}",
                    createControllerProfiles.lastError().text().toStdString());
    }

    QSqlQuery createInputMappings(m_database);
    createInputMappings.prepare("CREATE TABLE IF NOT EXISTS input_mappings("
      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
      "controller_profile_id INTEGER NOT NULL,"
      "platform_id INTEGER NOT NULL, "
      "UNIQUE(controller_profile_id, platform_id));");

    if (!createInputMappings.exec()) {
      spdlog::error("Table creation failed: {}",
                    createInputMappings.lastError().text().toStdString());
    }

    QSqlQuery createPlatformSettings(m_database);
    createPlatformSettings.prepare("CREATE TABLE IF NOT EXISTS platform_settings("
      "platform_id INTEGER NOT NULL, "
      "key TEXT NOT NULL,"
      "value TEXT NOT NULL,"
      "UNIQUE(platform_id, key));");

    if (!createPlatformSettings.exec()) {
      spdlog::error("Table creation failed: {}",
                    createPlatformSettings.lastError().text().toStdString());
    }
  }

  SqliteUserdataDatabase::~SqliteUserdataDatabase() {
    m_database.close();
    QSqlDatabase::removeDatabase(m_database.connectionName());
  }

  bool SqliteUserdataDatabase::tableExists(const std::string tableName) {
    QSqlQuery query(m_database);
    query.prepare("SELECT 1 FROM " + QString::fromStdString(tableName) +
                  " LIMIT 1;");

    return query.exec();
  }

  // bool SqliteUserdataDatabase::createControllerProfile(ControllerProfile &profile) {
  //   return false;
  // }
  //
  // std::optional<ControllerProfile> SqliteUserdataDatabase::getControllerProfile(const int id) {
  //   printf("Getting controller profile: %d\n", id);
  //   return {
  //     {
  //       id,
  //       "Test",
  //       {
  //         {
  //           0, id, 1
  //         }
  //       }
  //     }
  //   };
  // }
  //
  // std::vector<ControllerProfile> SqliteUserdataDatabase::getControllerProfiles() {
  //   return {};
  // }

  std::optional<std::string> SqliteUserdataDatabase::getPlatformSettingValue(
    const int platformId, const std::string key) {
    const QString queryString = "SELECT value FROM platform_settings "
        "WHERE platform_id = :platformId AND key = :key LIMIT 1;";
    auto query = QSqlQuery(m_database);
    query.prepare(queryString);

    query.bindValue(":platformId", platformId);
    query.bindValue(":key", QString::fromStdString(key));

    if (!query.exec()) {
      spdlog::warn("Get from platform_settings failed: {}",
                   query.lastError().text().toStdString());
      return std::nullopt;
    }

    if (query.next()) {
      return query.value("value").toString().toStdString();
    }

    return std::nullopt;
  }

  std::map<std::string, std::string> SqliteUserdataDatabase::getAllPlatformSettings(int platformId) {
    const QString queryString = "SELECT key, value FROM platform_settings "
        "WHERE platform_id = :platformId;";
    auto query = QSqlQuery(m_database);
    query.prepare(queryString);

    query.bindValue(":platformId", platformId);

    if (!query.exec()) {
      spdlog::warn("Get all from platform_settings failed: {}",
                   query.lastError().text().toStdString());
      return {};
    }

    std::map<std::string, std::string> settings;
    while (query.next()) {
      settings[query.value("key").toString().toStdString()] = query.value("value").toString().toStdString();
    }

    return settings;
  }

  void SqliteUserdataDatabase::setPlatformSettingValue(const int platformId, const std::string key,
                                                       const std::string value) {
    const QString queryString = "INSERT OR REPLACE INTO platform_settings "
        "(platform_id, key, value) "
        "VALUES (:platformId, :key, :value);";
    auto query = QSqlQuery(m_database);
    query.prepare(queryString);

    query.bindValue(":platformId", platformId);
    query.bindValue(":key", QString::fromStdString(key));
    query.bindValue(":value", QString::fromStdString(value));

    if (!query.exec()) {
      spdlog::warn("Insert into platform_settings failed: {}",
                   query.lastError().text().toStdString());
    }
  }
} // namespace firelight::db
