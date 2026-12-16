#include "rcheevos_client.hpp"

#include <firelight/achievements/events.hpp>
#include "constants.hpp"


#include <firelight/event_dispatcher.hpp>

#include <rc_client.h>

namespace firelight::achievements {
RcheevosClient::RcheevosClient(RcheevosGateway &gateway, ICredentialStore &credentialStore)
    : m_client(rc_client_create(readMemoryCallback, httpCallback)), m_gateway(gateway),
      m_credentialStore(credentialStore) {
  rc_client_set_userdata(m_client, this);
  rc_client_set_event_handler(m_client, eventCallback);
  rc_client_enable_logging(m_client, RC_CLIENT_LOG_LEVEL_VERBOSE, logCallback);
  rc_client_set_allow_background_memory_reads(m_client, 0);

  if (const auto creds = m_credentialStore.load()) {
    rc_client_begin_login_with_token(m_client, creds->username.c_str(), creds->token.c_str(), [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
      const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

      self->handleSignInResult(true, result, errorMessage, nullptr);
    }, nullptr);
  }
}

RcheevosClient::~RcheevosClient() {
  rc_client_unload_game(m_client);
  rc_client_destroy(m_client);
}

void RcheevosClient::signIn(const std::string &username, const std::string &password,
                            SignInCallback callback) {
  rc_client_begin_login_with_password(
    m_client, username.c_str(), password.c_str(), [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
      const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

      const std::unique_ptr<SignInCallback> signInCallback(static_cast<SignInCallback *>(userdata));

      self->handleSignInResult(false, result, errorMessage, signInCallback.get());
    }, new std::function(std::move(callback)));
}

void RcheevosClient::signOut() {
  rc_client_logout(m_client);
  m_loadResult = LoadResult::NotSignedIn;
  m_credentialStore.clear();
}

std::optional<UserProfile> RcheevosClient::user() const {
  const auto userInfo = rc_client_get_user_info(m_client);
  if (userInfo == nullptr) {
    return std::nullopt;
  }

  return {{.username = userInfo->username,
           .displayName = userInfo->display_name,
           .avatarUrl = userInfo->avatar_url,
           .score = userInfo->score,
           .softcoreScore = userInfo->score_casual}};
}

void RcheevosClient::loadGame(const std::string &contentHash, const bool hardcore, LoadGameCallback callback) {
  rc_client_unload_game(m_client);

  m_memoryReady = false;
  m_memory = nullptr;
  m_memoryRegions = {};

  setHardcore(hardcore);

  rc_client_begin_load_game(
      m_client, contentHash.c_str(),
      [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
        const std::unique_ptr<LoadGameCallback> loadGameCallback(static_cast<LoadGameCallback *>(userdata));

        const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));
        if (!self) {
          return;
        }

        if (result == RC_OK) {
          const auto gameInfo = rc_client_get_game_info(client);
          GameSummary summary{.gameId = gameInfo->id, .title = gameInfo->title, .iconUrl = gameInfo->badge_url, .sets = {}};

          self->m_loadResult = rc_client_has_achievements(client) ? LoadResult::Loaded : LoadResult::NoAchievements;

          EventDispatcher::instance().publish(GameLoadedEvent{summary, self->getHardcoreState()});
          if (loadGameCallback != nullptr && *loadGameCallback) {
            (*loadGameCallback)(std::move(summary));
          }

          return;
        }

        // TODO: Figure out a way to handle the game is identified but has no achievements

        switch (result) {
        case RC_ABORTED: return;
        case RC_NO_GAME_LOADED: self->m_loadResult = LoadResult::UnknownGame; break;
        case RC_LOGIN_REQUIRED: self->m_loadResult = LoadResult::NotSignedIn; break;
        case RC_INVALID_STATE:
        case RC_INVALID_JSON:
        case RC_MISSING_VALUE:
        case RC_API_FAILURE:
        default:
          self->m_loadResult = LoadResult::Failed;
          break;
        }

        EventDispatcher::instance().publish(GameLoadFailedEvent{self->m_loadResult, errorMessage});
        if (loadGameCallback != nullptr && *loadGameCallback) {
          (*loadGameCallback)(std::unexpected(self->m_loadResult));
        }
      },
      new std::function(std::move(callback)));
}

LoadResult RcheevosClient::getLoadResult() const {
  return m_loadResult;
}

void RcheevosClient::doFrame(ICoreMemory &memory) {
  m_memory = &memory;
  rc_client_do_frame(m_client);
  m_memory = nullptr;
}

void RcheevosClient::idle(ICoreMemory &memory) {
  m_memory = &memory;
  rc_client_idle(m_client);
  m_memory = nullptr;
}

void RcheevosClient::reset() {
  rc_client_reset(m_client);
}

std::vector<uint8_t> RcheevosClient::saveState() const {
  const auto size = rc_client_progress_size(m_client);

  std::vector<uint8_t> state(size);
  auto result =
      rc_client_serialize_progress_sized(m_client, state.data(), size);

  if (result != RC_OK) {
    spdlog::warn("[RetroAchievements] Failed to serialize state: {}", result);
    return {};
  }

  return state;
}

bool RcheevosClient::restoreState(const std::span<const uint8_t> state) {
  const auto result = rc_client_deserialize_progress_sized(m_client, state.data(),
                                           state.size());

  if (result != RC_OK) {
    spdlog::warn("[RetroAchievements] Failed to deserialize state: {}", result);
    return false;
  }

  return true;
}

bool RcheevosClient::setHardcore(const bool enabled) {
  // TODO: Do something else here?
  rc_client_set_hardcore_enabled(m_client, enabled);
  return true;
}

HardcoreState RcheevosClient::getHardcoreState() const {
  if (rc_client_get_hardcore_enabled(m_client)) {
    return HardcoreState::ON;
  }

  return m_gateway.startedOffline() ? HardcoreState::OFF_WHILE_OFFLINE : HardcoreState::OFF;
}

void RcheevosClient::handleSignInResult(bool usingToken, const int result, const char *errorMessage,
                                        const SignInCallback *callback) {

  if (result == RC_OK) {
    const auto userInfo = rc_client_get_user_info(m_client);
    UserProfile profile{
      .username = userInfo->username,
      .displayName = userInfo->display_name,
      .avatarUrl = userInfo->avatar_url,
      .score = userInfo->score,
      .softcoreScore = userInfo->score_casual
    };

    // TODO: Use usingToken to warn user if their previous login now fails

    m_credentialStore.save({userInfo->username, userInfo->token});
    EventDispatcher::instance().publish(SignedInEvent{profile});

    if (callback != nullptr) {
      (*callback)(std::move(profile));
    }

    return;
  }

  SignInError error;

  switch (result) {
  case RC_INVALID_CREDENTIALS:
    error = SignInError::WrongPassword;
    break;
  case RC_EXPIRED_TOKEN:
    error = SignInError::ExpiredToken;
    break;
  case RC_ACCESS_DENIED:
    error = SignInError::AccessDenied;
    break;
  case RC_NO_RESPONSE:
    error = SignInError::Offline;
    break;
  default:
    error = SignInError::Unknown;
    break;
  }

  if (callback != nullptr) {
    (*callback)(std::unexpected(error));
  }

  EventDispatcher::instance().publish(SignInFailedEvent{error, errorMessage});
}

uint32_t RcheevosClient::readMemoryCallback(uint32_t address, uint8_t *buffer, uint32_t numBytes,
                                            rc_client_t *client) {
  const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));
  const auto game = rc_client_get_game_info(client);
  if (!self || !self->m_memory || !game) {
    return 0;
  }

  if (!self->m_memoryReady) {
    thread_local const ICoreMemory *memory;
    memory = self->m_memory;

    self->m_memoryReady = rc_libretro_memory_init(&self->m_memoryRegions, memory->memoryMap(), [](unsigned id, rc_libretro_core_memory_info_t *info) {
      info->data = static_cast<unsigned char *>(memory->memoryData(id));
      info->size = memory->memorySize(id);
    }, game->console_id);
  }

  return self->m_memoryReady ? rc_libretro_memory_read(&self->m_memoryRegions, address, buffer, numBytes) : 0;
}

void RcheevosClient::httpCallback(const rc_api_request_t *request, rc_client_server_callback_t callback,
                                  void *callbackData, rc_client_t *client) {}
} // namespace firelight::achievements