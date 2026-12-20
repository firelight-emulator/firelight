#pragma once

#include <firelight/achievements/types.hpp>
#include <rc_client.h>

#include <cstdint>
#include <unordered_map>

namespace firelight::achievements {

// rcheevos doesn't keep set types, so they're read from the game data
using SetTypes = std::unordered_map<uint32_t, SetType>;

AchievementInfo toAchievementInfo(const rc_client_achievement_t *achievement);
Progress toProgress(const rc_client_achievement_t *achievement);
SetSummary toSetSummary(rc_client_t *client, const rc_client_subset_t *subset, const SetTypes &types);
std::vector<SetSummary> toSetSummaries(rc_client_t *client, const SetTypes &types);
std::optional<GameSummary> toGameSummary(rc_client_t *client, const SetTypes &types);

}