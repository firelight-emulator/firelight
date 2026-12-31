#include "rcheevos_client.hpp"

#include "constants.hpp"
#include "conversions.hpp"
#include "reply_fields.hpp"

#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

#include <nlohmann/json.hpp>
#include <rc_client.h>

namespace firelight::achievements {

namespace {

SetType setTypeNamed(const std::string &name) {
  static const std::unordered_map<std::string, SetType> TYPES{{"core", SetType::Core},
                                                              {"bonus", SetType::Bonus},
                                                              {"specialty", SetType::Specialty},
                                                              {"exclusive", SetType::Exclusive},
                                                              {"challenge", SetType::Challenge}};

  // Matches rcheevos, which reads an unknown type as bonus
  const auto it = TYPES.find(name);
  return it == TYPES.end() ? SetType::Bonus : it->second;
}

} // namespace

RcheevosClient::RcheevosClient(RcheevosGateway &gateway, ICredentialStore &credentialStore,
                               const IReplyCache &replyCache, IUnlockLog &unlockLog,
                               const std::chrono::milliseconds progressInterval,
                               const std::chrono::milliseconds idleInterval)
    : m_client(rc_client_create(readMemoryCallback, httpCallback)), m_gateway(gateway),
      m_credentialStore(credentialStore), m_replyCache(replyCache), m_log(unlockLog),
      m_progressInterval(progressInterval), m_idleInterval(idleInterval) {
  rc_client_set_userdata(m_client, this);
  m_gateway.setScoresChangedHandler([this] { publishScoresIfChanged(); });
  rc_client_set_event_handler(m_client, eventCallback);
  rc_client_enable_logging(m_client, RC_CLIENT_LOG_LEVEL_VERBOSE, logCallback);
  rc_client_set_allow_background_memory_reads(m_client, 0);

  if (const auto creds = m_credentialStore.loadCredentials()) {
    rc_client_begin_login_with_token(
        m_client, creds->username.c_str(), creds->token.c_str(),
        [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
          const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

          self->handleSignInResult(true, result, errorMessage, nullptr);
        },
        nullptr);
  }

  m_idleThread = std::jthread([this](const std::stop_token &stopToken) { runIdleThread(stopToken); });
}

RcheevosClient::~RcheevosClient() {
  m_idleThread.request_stop();
  m_idleThread.join();

  m_gateway.setScoresChangedHandler({});
  unloadGame();
  m_gateway.stop();
  rc_client_destroy(m_client);
}

void RcheevosClient::signIn(const std::string &username, const std::string &password, SignInCallback callback) {
  rc_client_begin_login_with_password(
      m_client, username.c_str(), password.c_str(),
      [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
        const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

        const std::unique_ptr<SignInCallback> signInCallback(static_cast<SignInCallback *>(userdata));

        self->handleSignInResult(false, result, errorMessage, signInCallback.get());
      },
      new std::function(std::move(callback)));
}

void RcheevosClient::signOut() {
  unloadGame();

  m_loadResult = LoadResult::NotSignedIn;
  {
    const std::lock_guard lock(m_userMutex);
    m_credentialStore.clearCredentials();
    rc_client_logout(m_client);
    m_user.reset();
  }
  EventDispatcher::instance().publish(SignedOutEvent{});
}

std::optional<UserProfile> RcheevosClient::user() const {
  std::optional<UserProfile> profile;
  {
    const std::lock_guard lock(m_userMutex);
    profile = m_user;
  }

  if (!profile) {
    return std::nullopt;
  }

  return withCurrentScores(std::move(*profile));
}

UserProfile RcheevosClient::withCurrentScores(UserProfile profile) const {
  if (const auto scores = m_replyCache.scoresOf(profile.username)) {
    profile.score = static_cast<unsigned>(scores->hardcore);
    profile.casualScore = static_cast<unsigned>(scores->softcore);
  }

  return profile;
}

void RcheevosClient::publishScoresIfChanged() {
  const auto profile = user();
  if (!profile) {
    return;
  }

  const std::pair current{profile->score, profile->casualScore};
  {
    const std::lock_guard lock(m_scoresMutex);
    if (m_publishedScores == current) {
      return;
    }
    m_publishedScores = current;
  }

  EventDispatcher::instance().publish(ScoresChangedEvent{.score = current.first, .casualScore = current.second});
}

void RcheevosClient::unloadGame(const uint64_t sessionId) {
  if (sessionId != m_sessionId) {
    return;
  }

  unloadGame();
}

uint64_t RcheevosClient::loadGame(const std::string &contentHash, const bool hardcore, LoadGameCallback callback) {
  unloadGame();
  rc_client_set_hardcore_enabled(m_client, hardcore && m_gateway.isOnline() ? 1 : 0);

  const uint64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  m_sessionId = std::max(now, m_sessionId + 1);

  rc_client_begin_load_game(
      m_client, contentHash.c_str(),
      [](const int result, const char *errorMessage, rc_client_t *client, void *userdata) {
        const std::unique_ptr<LoadGameCallback> loadGameCallback(static_cast<LoadGameCallback *>(userdata));

        const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));
        if (!self) {
          return;
        }

        if (result == RC_OK) {
          // A session the server never saw can't be hardcore. The load ends before rcheevos checks any achievement
          if (self->m_gateway.startedOffline()) {
            rc_client_set_hardcore_enabled(client, 0);
          }

          if (const auto *game = rc_client_get_game_info(client); game && game->hash) {
            self->readSets(game->hash);
          }

          auto summary = toGameSummary(client, self->setTypes());
          self->m_loadResult = rc_client_has_achievements(client) ? LoadResult::Loaded : LoadResult::NoAchievements;

          EventDispatcher::instance().publish(GameLoadedEvent{summary.value(), self->getHardcoreState()});
          if (loadGameCallback != nullptr && *loadGameCallback) {
            (*loadGameCallback)(std::move(summary.value()));
          }

          return;
        }

        switch (result) {
        case RC_ABORTED:
          return;
        case RC_NO_GAME_LOADED:
          self->m_loadResult = LoadResult::UnknownGame;
          break;
        case RC_LOGIN_REQUIRED:
          self->m_loadResult = LoadResult::NotSignedIn;
          break;
        case RC_NO_RESPONSE:
          self->m_loadResult = LoadResult::NotAvailableOffline;
          break;
        case RC_INVALID_STATE:
        case RC_INVALID_JSON:
        case RC_MISSING_VALUE:
        case RC_API_FAILURE:
        default:
          self->m_loadResult = LoadResult::Failed;
          break;
        }

        EventDispatcher::instance().publish(GameLoadFailedEvent{self->m_loadResult.load().value(), errorMessage});
        if (loadGameCallback != nullptr && *loadGameCallback) {
          (*loadGameCallback)(std::unexpected(self->m_loadResult.load().value()));
        }
      },
      new std::function(std::move(callback)));

  return m_sessionId;
}

bool RcheevosClient::isCurrent(const uint64_t sessionId) const { return sessionId == m_sessionId; }

std::optional<LoadResult> RcheevosClient::getLoadResult() const {
  return m_loadResult;
}

std::optional<GameSummary> RcheevosClient::getLoadedGame() const {
  if (!rc_client_is_game_loaded(m_client)) {
    return std::nullopt;
  }

  return toGameSummary(m_client, setTypes());
}

bool RcheevosClient::isWaitingForServer() const { return m_pendingReplies > 0; }

void RcheevosClient::doFrame(const uint64_t sessionId, ICoreMemory &memory) {
  const std::lock_guard lock(m_frameMutex);

  if (sessionId != m_sessionId) {
    return;
  }

  m_memory = &memory;
  rc_client_do_frame(m_client);
  m_memory = nullptr;

  m_idleTimer.restart();
  saveProgressIfDue();
}

void RcheevosClient::runIdleThread(const std::stop_token &stopToken) {
  std::mutex mutex;
  std::condition_variable_any wake;
  std::unique_lock lock(mutex);

  while (!stopToken.stop_requested()) {
    wake.wait_for(lock, stopToken, m_idleInterval, [] { return false; });
    if (!stopToken.stop_requested()) {
      idleIfDue();
    }
  }
}

void RcheevosClient::idleIfDue() {
  const std::lock_guard lock(m_frameMutex);

  // A load that finishes in idle without readable memory would disable the game's achievements
  if (!m_memoryReady || m_idleTimer.elapsed() < m_idleInterval) {
    return;
  }

  rc_client_idle(m_client);
  saveProgressIfDue();
}

void RcheevosClient::saveProgressIfDue() {
  if (m_progressTimer.elapsed() >= m_progressInterval) {
    saveProgress();
    m_progressTimer.restart();
  }
}

void RcheevosClient::saveProgress() {
  const auto *user = rc_client_get_user_info(m_client);
  if (user == nullptr || !rc_client_is_game_loaded(m_client)) {
    return;
  }

  auto *list = rc_client_create_achievement_list(m_client, RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED,
                                                 RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
  if (list == nullptr) {
    return;
  }

  std::map<uint32_t, Progress> changed;
  for (uint32_t b = 0; b < list->num_buckets; ++b) {
    const auto &bucket = list->buckets[b];
    for (uint32_t i = 0; i < bucket.num_achievements; ++i) {
      const auto *achievement = bucket.achievements[i];

      if (achievement->measured_progress[0] == '\0') {
        continue;
      }

      if (const auto saved = m_savedProgress.find(achievement->id);
          saved != m_savedProgress.end() && saved->second == achievement->measured_progress) {
        continue;
      }

      changed.emplace(achievement->id, toProgress(achievement));
    }
  }
  rc_client_destroy_achievement_list(list);

  if (changed.empty()) {
    return;
  }

  if (!m_log.saveProgress(user->username, changed)) {
    return;
  }

  for (const auto &[achievementId, progress] : changed) {
    m_savedProgress[achievementId] = progress.text;
  }
}

void RcheevosClient::reset() { rc_client_reset(m_client); }

std::vector<uint8_t> RcheevosClient::saveState() const {
  const auto size = rc_client_progress_size(m_client);

  std::vector<uint8_t> state(size);
  auto result = rc_client_serialize_progress_sized(m_client, state.data(), size);

  if (result != RC_OK) {
    spdlog::warn("[RetroAchievements] Failed to serialize state: {}", result);
    return {};
  }

  return state;
}

bool RcheevosClient::restoreState(const std::span<const uint8_t> state) {
  const auto result = rc_client_deserialize_progress_sized(m_client, state.data(), state.size());

  if (result != RC_OK) {
    spdlog::warn("[RetroAchievements] Failed to deserialize state: {}", result);
    return false;
  }

  return true;
}

bool RcheevosClient::setHardcore(const bool enabled) {

  // Disabling hardcore is always ok
  if (!enabled) {
    rc_client_set_hardcore_enabled(m_client, enabled);

    EventDispatcher::instance().publish(HardcoreStateChangedEvent{HardcoreState::OFF});
    return true;
  }

  if (m_gateway.startedOffline() || !m_gateway.isOnline()) {
    return false;
  }

  rc_client_set_hardcore_enabled(m_client, enabled);
  EventDispatcher::instance().publish(HardcoreStateChangedEvent{HardcoreState::ON});
  return true;
}

HardcoreState RcheevosClient::getHardcoreState() const {
  if (rc_client_get_hardcore_enabled(m_client)) {
    return HardcoreState::ON;
  }

  return m_gateway.startedOffline() ? HardcoreState::OFF_WHILE_OFFLINE : HardcoreState::OFF;
}

void RcheevosClient::unloadGame() {
  bool hadGame = false;
  {
    const std::lock_guard lock(m_frameMutex);

    saveProgress();
    m_savedProgress.clear();
    m_progressTimer.restart();

    hadGame = rc_client_is_game_loaded(m_client);
    rc_client_reset(m_client);
    rc_client_unload_game(m_client);
    m_loadResult = std::nullopt;
    m_memoryReady = false;
  }

  m_log.demote(static_cast<int64_t>(m_sessionId.load()));
  m_gateway.checkScores();

  {
    const std::lock_guard lock(m_setsMutex);
    m_setTypes.clear();
    m_achievementSets.clear();
  }

  if (hadGame) {
    EventDispatcher::instance().publish(GameUnloadedEvent{});
  }
}

void RcheevosClient::handleSignInResult(bool usingToken, const int result, const char *errorMessage,
                                        const SignInCallback *callback) {

  if (result == RC_OK) {
    std::optional<UserProfile> signedIn;
    {
      const std::lock_guard lock(m_userMutex);
      if (const auto *userInfo = rc_client_get_user_info(m_client)) {
        m_user = UserProfile{.username = userInfo->username,
                             .displayName = userInfo->display_name,
                             .avatarUrl = userInfo->avatar_url,
                             .score = userInfo->score,
                             .casualScore = userInfo->score_casual};
        m_credentialStore.saveCredentials({userInfo->username, userInfo->token});
        signedIn = m_user;
      }
    }

    if (!signedIn) {
      handleSignInResult(usingToken, RC_ABORTED, "Login aborted", callback);
      return;
    }

    auto profile = withCurrentScores(std::move(*signedIn));
    {
      const std::lock_guard lock(m_scoresMutex);
      m_publishedScores = std::pair{profile.score, profile.casualScore};
    }

    EventDispatcher::instance().publish(SignedInEvent{profile});

    if (callback != nullptr && *callback) {
      (*callback)(std::move(profile));
    }

    return;
  }

  // TODO: Use usingToken to warn user if their previous login now fails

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

  if (callback != nullptr && *callback) {
    (*callback)(std::unexpected(error));
  }

  EventDispatcher::instance().publish(SignInFailedEvent{error, errorMessage});
}

void RcheevosClient::readSets(const std::string &contentHash) {
  const auto saved =
      m_replyCache.getResponse({.type = RequestType::AchievementSets, .body = "r=achievementsets&m=" + contentHash});
  const auto gameData = saved ? nlohmann::json::parse(saved->body, nullptr, false) : nlohmann::json{};

  SetTypes types;
  std::unordered_map<uint32_t, uint32_t> achievementSets;
  for (const auto &set : listIn(gameData, "Sets")) {
    const auto setId = static_cast<uint32_t>(numberIn(set, "AchievementSetId"));
    types[setId] = setTypeNamed(textIn(set, "Type"));
    for (const auto &achievement : listIn(set, "Achievements")) {
      achievementSets[static_cast<uint32_t>(numberIn(achievement, "ID"))] = setId;
    }
  }

  const std::lock_guard lock(m_setsMutex);
  m_setTypes = std::move(types);
  m_achievementSets = std::move(achievementSets);
}

SetTypes RcheevosClient::setTypes() const {
  const std::lock_guard lock(m_setsMutex);
  return m_setTypes;
}

AchievementInfo RcheevosClient::infoOf(const rc_client_achievement_t *achievement) const {
  auto info = toAchievementInfo(achievement);

  const std::lock_guard lock(m_setsMutex);
  if (const auto it = m_achievementSets.find(info.id); it != m_achievementSets.end()) {
    info.setId = it->second;
  }
  return info;
}

uint32_t RcheevosClient::readMemoryCallback(uint32_t address, uint8_t *buffer, uint32_t numBytes, rc_client_t *client) {
  const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));
  if (!self) {
    return 0;
  }

  if (!self->m_memoryReady) {
    const auto game = rc_client_get_game_info(client);
    if (!self->m_memory || !game) {
      return 0;
    }

    thread_local const ICoreMemory *memory;
    memory = self->m_memory;

    self->m_memoryReady = rc_libretro_memory_init(
        &self->m_memoryRegions, memory->memoryMap(),
        [](unsigned id, rc_libretro_core_memory_info_t *info) {
          info->data = static_cast<unsigned char *>(memory->memoryData(id));
          info->size = memory->memorySize(id);
        },
        game->console_id);
  }

  return self->m_memoryReady ? rc_libretro_memory_read(&self->m_memoryRegions, address, buffer, numBytes) : 0;
}

void RcheevosClient::httpCallback(const rc_api_request_t *request, rc_client_server_callback_t callback,
                                  void *callbackData, rc_client_t *client) {
  const auto self = static_cast<RcheevosClient *>(rc_client_get_userdata(client));

  self->m_pendingReplies.fetch_add(1);
  self->m_gateway.post(request->url, request->post_data ? request->post_data : "",
                       request->content_type ? request->content_type : "",
                       static_cast<int64_t>(self->m_sessionId.load()),
                       [self, callback, callbackData](const HttpResponse &response) {
                         const rc_api_server_response_t reply{.body = response.body.c_str(),
                                                              .body_length = response.body.size(),
                                                              .http_status_code = response.status};
                         callback(&reply, callbackData);

                         // Do it after callback in case the callback sends another request
                         self->m_pendingReplies.fetch_sub(1);
                       });
}
} // namespace firelight::achievements