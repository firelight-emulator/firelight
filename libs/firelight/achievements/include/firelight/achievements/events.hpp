#pragma once

#include "types.hpp"
#include "account.hpp"
#include "game_session.hpp"

namespace firelight::achievements {
struct SignedInEvent { UserProfile user; };
struct SignInFailedEvent { SignInError reason; std::string message; };
struct SignedOutEvent {};

struct GameLoadedEvent { GameSummary game; HardcoreState hardcore{}; };
struct HardcoreStateChangedEvent { HardcoreState state; };  // mid-game, e.g. turned on with a reset
struct GameLoadFailedEvent { LoadResult reason; std::string message; };
struct GameUnloadedEvent {};

struct AchievementUnlockedEvent { AchievementInfo achievement; bool hardcore{}; };
struct ProgressShownEvent { AchievementInfo achievement; Progress progress; };  // shown or updated
struct ProgressHiddenEvent {};
struct ChallengeShownEvent { AchievementInfo achievement; };
struct ChallengeHiddenEvent { unsigned achievementId; };
struct SetCompletedEvent { SetSummary set; bool hardcore{}; };
struct GameCompletedEvent { GameSummary game; bool hardcore{}; };
struct ResetRequestedEvent {};

struct AchievementDataChangedEvent { unsigned gameId; };  // screen tables for this game were rebuilt
}