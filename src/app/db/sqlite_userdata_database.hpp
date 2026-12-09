#pragma once

#include "firelight/userdata_database.hpp"

#include <firelight/activity/activity_log.hpp>

#include <QSqlDatabase>
#include <filesystem>

namespace firelight::db {
  class SqliteUserdataDatabase final : public IUserdataDatabase {
  public:
    explicit SqliteUserdataDatabase(const QString &dbFile);

    ~SqliteUserdataDatabase() override;

    bool tableExists(std::string tableName) override;

    std::optional<std::string>
    getPlatformSettingValue(int platformId, std::string key) override;

    std::map<std::string, std::string> getAllPlatformSettings(int platformId) override;

    void setPlatformSettingValue(int platformId, std::string key, std::string value) override;

  private:
    QString m_database_path;
    QSqlDatabase m_database;
  };
} // namespace firelight::db
