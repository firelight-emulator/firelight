#pragma once
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace firelight::achievements {

enum class SetType { Core, Bonus, Specialty, Exclusive, Challenge };

struct UserProfile {
  std::string username;
  std::string displayName;
  std::string avatarUrl;
  unsigned score = 0;
  unsigned softcoreScore = 0;
};

struct Progress {
  unsigned value = 0;
  unsigned target = 0;
  std::string text; /// The value from rcheevos directly
};

struct AchievementInfo {
  unsigned id = 0;
  unsigned setId = 0;
  std::string title;
  std::string description;
  std::string type;
  std::string badgeUrl;
  std::string badgeLockedUrl;
  unsigned points = 0;
  float rarity = 0;
  float rarityHardcore = 0;
  std::optional<std::chrono::system_clock::time_point> earnedAt;
  std::optional<std::chrono::system_clock::time_point> earnedHardcoreAt;
  std::optional<Progress> progress;
};

struct SetSummary {
  unsigned setId = 0;
  SetType type = SetType::Core;
  std::string title;
  std::string iconUrl;
  unsigned numAchievements = 0;
  unsigned numEarned = 0; /// Includes both hardcore and casual
  unsigned numEarnedHardcore = 0;
  unsigned points = 0;
  unsigned pointsEarned = 0;
  unsigned pointsEarnedHardcore = 0;
};

struct GameSummary {
  unsigned gameId = 0;
  std::string title;
  std::string iconUrl;
  std::vector<SetSummary> sets; /// First set is always the core set
};

}