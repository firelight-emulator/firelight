#include "conversions.hpp"

#include "constants.hpp"

#include <memory>

namespace firelight::achievements {

namespace {

SetType typeOf(rc_client_t *client, const uint32_t setId, const SetTypes &types) {
  if (const auto it = types.find(setId); it != types.end()) {
    return it->second;
  }

  const std::unique_ptr<rc_client_subset_list_t, decltype(&rc_client_destroy_subset_list)> list(
      rc_client_create_subset_list(client), rc_client_destroy_subset_list);
  return list && list->num_subsets > 0 && list->subsets[0]->id == setId ? SetType::Core : SetType::Bonus;
}

} // namespace

AchievementInfo toAchievementInfo(const rc_client_achievement_t *achievement) {
  auto type = "unknown";

  switch (achievement->type) {
  case RC_CLIENT_ACHIEVEMENT_TYPE_STANDARD:
    type = "standard";
    break;
  case RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE:
    type = "missable";
    break;
  case RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION:
    type = "progression";
    break;
  case RC_CLIENT_ACHIEVEMENT_TYPE_WIN:
    type = "win";
    break;
  default:
    break;
  }

  AchievementInfo info{
    .id = achievement->id,
    .title = achievement->title,
    .description = achievement->description,
    .type = type,
    .badgeUrl = achievement->badge_url,
    .badgeLockedUrl = achievement->badge_locked_url,
    .points = achievement->points,
    .rarity = achievement->rarity,
    .rarityHardcore = achievement->rarity_hardcore
  };

  const auto unlockedAt = std::chrono::system_clock::from_time_t(achievement->unlock_time);
  if (achievement->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE) {
    info.earnedAt = unlockedAt;
  }

  if (achievement->unlocked & RC_CLIENT_ACHIEVEMENT_UNLOCKED_HARDCORE) {
    info.earnedHardcoreAt = unlockedAt;
  }

  return info;
}

Progress toProgress(const rc_client_achievement_t *achievement) {
  std::string digits = achievement->measured_progress;
  std::erase(digits, ',');

  const auto slash = digits.find('/');
  const auto target = slash == std::string::npos ? 100 : std::strtoul(digits.c_str() + slash + 1, nullptr, 10);

  return Progress{
    .value = static_cast<unsigned>(std::strtoul(digits.c_str(), nullptr, 10)),
    .target = static_cast<unsigned>(target),
    .text = achievement->measured_progress
  };
}

SetSummary toSetSummary(rc_client_t *client, const rc_client_subset_t *subset, const SetTypes &types) {
  SetSummary summary{.setId = subset->id,
                     .type = typeOf(client, subset->id, types),
                     .title = subset->title ? subset->title : "",
                     .iconUrl = subset->badge_url ? subset->badge_url : ""};

  const rc_client_achievement_list_params_t params{.subset_id = subset->id,
                                                   .grouping = RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE,
                                                   .category = RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED};
  const std::unique_ptr<rc_client_achievement_list_t, decltype(&rc_client_destroy_achievement_list)> list(
      rc_client_create_subset_achievement_list(client, &params), rc_client_destroy_achievement_list);
  if (!list) {
    return summary;
  }

  for (uint32_t b = 0; b < list->num_buckets; ++b) {
    const auto &bucket = list->buckets[b];
    for (uint32_t a = 0; a < bucket.num_achievements; ++a) {
      const auto *achievement = bucket.achievements[a];

      // rcheevos adds this fake one >:(
      if (achievement->id >= UNSUPPORTED_EMULATOR_ACHIEVEMENT_ID) {
        continue;
      }

      ++summary.numAchievements;
      summary.points += achievement->points;

      if (achievement->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE) {
        ++summary.numEarned;
        summary.pointsEarned += achievement->points;
      }

      if (achievement->unlocked & RC_CLIENT_ACHIEVEMENT_UNLOCKED_HARDCORE) {
        ++summary.numEarnedHardcore;
        summary.pointsEarnedHardcore += achievement->points;
      }
    }
  }

  return summary;
}

std::vector<SetSummary> toSetSummaries(rc_client_t *client, const SetTypes &types) {
  const std::unique_ptr<rc_client_subset_list_t, decltype(&rc_client_destroy_subset_list)> list(
      rc_client_create_subset_list(client), rc_client_destroy_subset_list);
  if (!list) {
    return {};
  }

  std::vector<SetSummary> sets;
  sets.reserve(list->num_subsets);

  for (uint32_t i = 0; i < list->num_subsets; ++i) {
    sets.push_back(toSetSummary(client, list->subsets[i], types));
  }
  return sets;
}

std::optional<GameSummary> toGameSummary(rc_client_t *client, const SetTypes &types) {
  const auto *game = rc_client_get_game_info(client);
  if (!game) {
    return std::nullopt;
  }

  return GameSummary{.gameId = game->id,
                     .title = game->title ? game->title : "",
                     .iconUrl = game->badge_url ? game->badge_url : "",
                     .sets = toSetSummaries(client, types)};
}

}