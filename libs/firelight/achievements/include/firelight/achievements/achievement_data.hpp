#pragma once

#include <string>

#include "types.hpp"

namespace firelight::achievements {

class IAchievementData {
public:
  virtual ~IAchievementData() = default;
  virtual std::optional<GameSummary> getGameSummary(const std::string &username, const std::string &contentHash) const = 0;
  virtual std::vector<AchievementInfo> getAchievements(const std::string &username, unsigned setId) const = 0;
};
}