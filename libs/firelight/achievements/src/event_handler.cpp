#include "rcheevos_client.hpp"

#include "constants.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/achievements/events.hpp>
#include <firelight/achievements/types.hpp>

namespace firelight::achievements {

namespace {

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

  return AchievementInfo{
    .id = achievement->id,
    // .setId = get from DB?
    .title = achievement->title,
    .description = achievement->description,
    .type = type,
    .badgeUrl = achievement->badge_url,
    .badgeLockedUrl = achievement->badge_locked_url,
    .points = achievement->points,
    .rarity = achievement->rarity,
    .rarityHardcore = achievement->rarity_hardcore
  };
}

}

void RcheevosClient::eventCallback(const rc_client_event_t *event, rc_client_t *client) {
  const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

  switch (event->type) {
  case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
    if (event->achievement->id >= UNSUPPORTED_EMULATOR_ACHIEVEMENT_ID) {
      // TODO: Show user a message or something... don't remember what to do here
      break;
    }

    EventDispatcher::instance().publish(AchievementUnlockedEvent{toAchievementInfo(event->achievement), rc_client_get_hardcore_enabled(self->m_client) != 0});
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW: {
    EventDispatcher::instance().publish(ChallengeShownEvent{toAchievementInfo(event->achievement)});
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE: {
    // emit raClient->hideChallengeIndicator(event->achievement->id);
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE:
    // if (event->achievement->measured_progress[0] != '\0') {
    //   std::string progress(event->achievement->measured_progress);
    //
    //   if (progress.find('/') != std::string::npos) {
    //     const auto slashPos = progress.find('/');
    //     auto current = progress.substr(0, slashPos);
    //     auto desired = progress.substr(slashPos + 1);
    //
    //     erase(current, ' ');
    //     erase(desired, ' ');
    //
    //     if (std::ranges::all_of(current, isdigit) &&
    //         std::ranges::all_of(desired, isdigit)) {
    //       char urlBuffer[256];
    //
    //       auto success = rc_client_achievement_get_image_url(
    //           event->achievement, event->achievement->unlocked, urlBuffer, 256);
    //
    //       emit raClient->achievementProgressUpdated(
    //           QString(urlBuffer), event->achievement->id,
    //           event->achievement->title, event->achievement->description,
    //           std::stoi(current), std::stoi(desired));
    //
    //       raClient->m_service.updateAchievementProgress(AchievementProgress{
    //           .username = raClient->getCurrentUser()->username,
    //           .achievementId = event->achievement->id,
    //           .numerator = static_cast<unsigned>(std::stoi(current)),
    //           .denominator = static_cast<unsigned>(std::stoi(desired))});
    //     }
    //   }
    // }
    // emit raClient->achievementProgressPercentUpdated(
    //     event->achievement->id, event->achievement->measured_percent);

    break;
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_HIDE:
    // Intentionally ignored as we dynamically update the same popup and set our
    // own duration.
    break;
  case RC_CLIENT_EVENT_SUBSET_COMPLETED: {
    break;
  }
  case RC_CLIENT_EVENT_GAME_COMPLETED: {
    // auto gameInfo = rc_client_get_game_info(client);
    //
    // char urlBuffer[256];
    // auto imageUrlResult =
    //     rc_client_game_get_image_url(gameInfo, urlBuffer, 256);
    //
    // if (raClient->hardcoreModeActive()) {
    //   emit raClient->gameMastered(
    //       urlBuffer, QString(gameInfo->title),
    //       "You got all the achievements in hardcore mode!");
    // } else {
    //   emit raClient->gameBeaten(urlBuffer, QString(gameInfo->title),
    //                             "You got all the achievements in the game!");
    // }
    break;
  }
  case RC_CLIENT_EVENT_LEADERBOARD_STARTED:
  case RC_CLIENT_EVENT_LEADERBOARD_FAILED:
  case RC_CLIENT_EVENT_LEADERBOARD_SUBMITTED:
  case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_SHOW:
  case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_UPDATE:
  case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_HIDE:
  case RC_CLIENT_EVENT_LEADERBOARD_SCOREBOARD:
    // printf("leaderboard: %d\n", event->type);
    break;
  case RC_CLIENT_EVENT_RESET:
    printf("reset: %d\n", event->type);
    break;
  case RC_CLIENT_EVENT_SERVER_ERROR:
    printf("server error: %d\n", event->type);
    break;
  case RC_CLIENT_EVENT_DISCONNECTED:
    printf("disconnected\n");
    break;
  case RC_CLIENT_EVENT_RECONNECTED:
    printf("reconnected\n");
    break;
  default:
    printf("Unhandled event! (%d)\n", event->type);
  }
}

}