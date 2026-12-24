#include "constants.hpp"
#include "rcheevos_client.hpp"
#include "conversions.hpp"

#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

namespace firelight::achievements {


void RcheevosClient::eventCallback(const rc_client_event_t *event, rc_client_t *client) {
  const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

  switch (event->type) {
  case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
    if (event->achievement->id >= UNSUPPORTED_EMULATOR_ACHIEVEMENT_ID) {
      // TODO: Show user a message or something... don't remember what to do here
      break;
    }

    EventDispatcher::instance().publish(AchievementUnlockedEvent{self->infoOf(event->achievement),
                                                                 rc_client_get_hardcore_enabled(self->m_client) != 0});
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW: {
    EventDispatcher::instance().publish(ChallengeShownEvent{self->infoOf(event->achievement)});
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE: {
    EventDispatcher::instance().publish(ChallengeHiddenEvent{event->achievement->id});
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE:
    EventDispatcher::instance().publish(ProgressShownEvent{.achievement = self->infoOf(event->achievement),
                                                           .progress = toProgress(event->achievement)});
    break;
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_HIDE:
    EventDispatcher::instance().publish(ProgressHiddenEvent{});
    break;
  case RC_CLIENT_EVENT_SUBSET_COMPLETED: {
    EventDispatcher::instance().publish(SetCompletedEvent{toSetSummary(client, event->subset, self->setTypes()),
                                                          rc_client_get_hardcore_enabled(self->m_client) != 0});
    break;
  }
  case RC_CLIENT_EVENT_GAME_COMPLETED: {
    EventDispatcher::instance().publish(GameCompletedEvent{toGameSummary(client, self->setTypes()).value(),
                                                           rc_client_get_hardcore_enabled(self->m_client) != 0});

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
    EventDispatcher::instance().publish(ResetRequestedEvent{});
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