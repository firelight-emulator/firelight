#pragma once

#include <optional>
#include <map>
#include <string>

namespace firelight::db {
  class IUserdataDatabase {
  protected:
    virtual ~IUserdataDatabase() = default;

  public:
    /**
     * @param tableName The name of the table to check for.
     * @return true if the table exists, false otherwise.
     */
    virtual bool tableExists(std::string tableName) = 0;

    virtual std::optional<std::string> getPlatformSettingValue(int platformId, std::string key) = 0;

    virtual std::map<std::string, std::string> getAllPlatformSettings(int platformId) = 0;

    virtual void setPlatformSettingValue(int platformId, std::string key, std::string value) = 0;
  };
} // namespace firelight::db
