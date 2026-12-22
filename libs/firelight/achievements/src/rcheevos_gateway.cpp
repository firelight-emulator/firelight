#include "rcheevos_gateway.hpp"

#include "constants.hpp"
#include "offline_responses.hpp"

#include <firelight/util/timer.hpp>

#include <algorithm>
#include <chrono>
#include <rc_api_request.h>
#include <rc_api_runtime.h>
#include <spdlog/spdlog.h>
#include <sstream>

namespace firelight::achievements {

namespace {

constexpr std::string PARAM_USER = "u";
constexpr std::string PARAM_PASSWORD = "p";
constexpr std::string PARAM_TOKEN = "t";
constexpr std::string PARAM_REQUEST_TYPE = "r";

std::unordered_map<std::string, std::string> parseQueryParams(const std::string &query) {
  std::unordered_map<std::string, std::string> params;
  std::istringstream stream(query);
  std::string param;

  while (std::getline(stream, param, '&')) {
    if (const std::size_t pos = param.find('='); pos != std::string::npos) {
      std::string key = param.substr(0, pos);
      params[key] = param.substr(pos + 1);
    }
  }

  return params;
}

HttpResponse offlineError(const std::string &message) {
  return HttpResponse{
    .status = RC_API_SERVER_RESPONSE_CLIENT_ERROR,
    .body = message
  };
}

const std::string FORM_CONTENT_TYPE = "application/x-www-form-urlencoded";

bool isAnswer(const HttpResponse &response) { return response.status > 0 && response.status < 500; }

constexpr int64_t MAX_UNLOCK_AGE = 14 * 24 * 60 * 60;

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::optional<Request> awardRequestFor(const Credentials &credentials, const LoggedUnlock &entry) {
  const rc_api_award_achievement_request_t params{
      .username = credentials.username.c_str(),
      .api_token = credentials.token.c_str(),
      .achievement_id = entry.achievementId,
      .hardcore = entry.hardcore && !entry.demoted ? 1u : 0u,
      .game_hash = entry.contentHash.c_str(),
      .seconds_since_unlock =
          static_cast<uint32_t>(std::clamp<int64_t>(unixNow() - entry.unlockedAt, 0, MAX_UNLOCK_AGE))};

  rc_api_request_t built{};
  std::optional<Request> request;
  if (rc_api_init_award_achievement_request(&built, &params) == RC_OK) {
    request = Request{.type = RequestType::AwardAchievement,
                      .url = built.url ? built.url : "",
                      .body = built.post_data ? built.post_data : "",
                      .contentType = built.content_type ? built.content_type : FORM_CONTENT_TYPE,
                      .logEntryId = entry.id};
  }
  rc_api_destroy_request(&built);
  return request;
}

}

RcheevosGateway::RcheevosGateway(IHttpClient &httpClient, ICredentialStore &credentialStore, IReplyCache &replyCache,
                                 IUnlockLog &unlockLog, const std::chrono::milliseconds checkInterval)
    : m_httpClient(httpClient), m_credentialStore(credentialStore), m_replyCache(replyCache), m_log(unlockLog),
      m_checkInterval(checkInterval), m_thread([this](const std::stop_token &stopToken) { run(stopToken); }) {
  // No session is running yet, so any unsent hardcore unlock is from one that ended without demoting it, like a crash
  m_log.demoteAll();
}

bool RcheevosGateway::isOnline() const { return m_online; }

bool RcheevosGateway::startedOffline() const {
  return m_startedOffline;
}

void RcheevosGateway::post(std::string url, std::string body, std::string contentType, const int64_t sessionId,
                           ReplyCallback onReply) {
  const auto params = parseQueryParams(body);
  if (!params.contains(PARAM_REQUEST_TYPE)) {
    // Invalid request, no type specified
    return;
  }

  Request request{fromString(params.at(PARAM_REQUEST_TYPE)), std::move(url), std::move(body), std::move(contentType),
                  std::move(onReply)};

  if (request.type == RequestType::AwardAchievement) {
    request.logEntryId = m_log.record(request, sessionId);
  }

  queue([this, request = std::move(request)] {
    request.onReply(m_online ? sendOnline(request) : replyOffline(request));
    scoresMayHaveChanged();
  });
}

void RcheevosGateway::sync() {
  queue([this] { startSending(); });
}

void RcheevosGateway::setScoresChangedHandler(std::function<void()> handler) {
  const std::lock_guard lock(m_mutex);
  m_scoresChanged = std::move(handler);
}

void RcheevosGateway::checkScores() {
  queue([this] { scoresMayHaveChanged(); });
}

void RcheevosGateway::scoresMayHaveChanged() {
  std::function<void()> handler;
  {
    const std::lock_guard lock(m_mutex);
    handler = m_scoresChanged;
  }

  if (handler) {
    handler();
  }
}

void RcheevosGateway::queue(Task task) {
  {
    const std::lock_guard lock(m_mutex);
    m_tasks.push_back(std::move(task));
  }

  m_wake.notify_one();
}

void RcheevosGateway::stop() {
  m_thread.request_stop();

  if (m_thread.joinable()) {
    m_thread.join();
  }
}

void RcheevosGateway::run(const std::stop_token &stopToken) {
  while (true) {
    if (auto task = waitForTask(stopToken)) {
      (*task)();
    } else if (stopToken.stop_requested()) {
      return;
    }

    if (!stopToken.stop_requested() && m_timer.now() >= m_nextCheck) {
      if (!m_online) {
        checkServer();
      } else if (m_resendDue) {
        startSending();
      }
    }
  }
}

std::optional<RcheevosGateway::Task> RcheevosGateway::waitForTask(const std::stop_token &stopToken) {
  std::unique_lock lock(m_mutex);
  const auto hasTask = [this] { return !m_tasks.empty(); };

  if (m_online && !m_resendDue) {
    m_wake.wait(lock, stopToken, hasTask);
  } else {
    m_wake.wait_until(lock, stopToken, m_nextCheck, hasTask);
  }

  if (m_tasks.empty()) {
    return std::nullopt;
  }
  auto task = std::move(m_tasks.front());
  m_tasks.pop_front();
  return task;
}

void RcheevosGateway::goOffline() {
  m_online = false;
  m_nextCheck = m_timer.now() + m_checkInterval;
}

void RcheevosGateway::checkServer() {
  // Any answer means the server is back, so don't bother with credentials
  if (!isAnswer(m_httpClient.post(RA_DOREQUEST_URL, "r=ping", FORM_CONTENT_TYPE, USER_AGENT))) {
    m_nextCheck = m_timer.now() + m_checkInterval;
    return;
  }

  m_online = true;
  // TODO: Possibly send a start session request
  startSending();
}

void RcheevosGateway::startSending() {
  m_resendDue = false;
  if (!m_sending) {
    m_sending = true;
    sendNextUnsent();
  }
}

// One entry per task, so a long backlog doesn't hold up the requests queued behind it
void RcheevosGateway::sendNextUnsent() {
  const auto credentials = m_credentialStore.loadCredentials();
  const auto unsent = credentials ? m_log.unsentOf(credentials->username) : std::vector<LoggedUnlock>{};
  if (unsent.empty() || m_thread.get_stop_token().stop_requested()) {
    m_sending = false;
    return;
  }

  const auto &entry = unsent.front();
  const auto request = awardRequestFor(*credentials, entry);
  if (!request) {

    // Settled as refused, or it would stay first in line and block every entry behind it
    spdlog::error("Couldn't build the request to send unlock {}", entry.id);
    if (m_log.recordResult(entry.id, {200, R"({"Success":false,"Error":"Couldn't build the request"})"})) {
      scoresMayHaveChanged();
      queue([this] { sendNextUnsent(); });
    } else {
      m_sending = false;
    }

    return;
  }

  const auto response = m_httpClient.post(request->url, request->body, request->contentType, OFFLINE_USER_AGENT);
  if (!isAnswer(response)) {
    goOffline();
    m_sending = false;
    return;
  }

  m_online = true;

  // A refused sign in leaves the entry unsent until the next sign in starts the sender again. Anything else that leaves
  // it unsent, like a busy server, is tried again after a while
  if (!m_log.recordResult(entry.id, response)) {
    m_sending = false;
    if (response.status != 401 && response.status != 403) {
      m_resendDue = true;
      m_nextCheck = m_timer.now() + m_checkInterval;
    }
    return;
  }

  scoresMayHaveChanged();
  queue([this] { sendNextUnsent(); });
}

HttpResponse RcheevosGateway::sendOnline(const Request &request) {
  auto response = m_httpClient.post(request.url, request.body, request.contentType, USER_AGENT);
  if (!isAnswer(response)) {
    goOffline();
    return replyOffline(request);
  }

  m_replyCache.saveResponse(request, response);
  if (request.type == RequestType::AwardAchievement && request.logEntryId) {
    m_log.recordResult(*request.logEntryId, response);
  }

  if (request.type == RequestType::Login && response.status == 200) {
    queue([this] { startSending(); });
  }

  if (request.type == RequestType::StartSession) {
    m_startedOffline = false;
  }

  return response;
}

HttpResponse RcheevosGateway::replyOffline(const Request &request) {
  const auto params = parseQueryParams(request.body);

  switch (request.type) {
  case RequestType::Login:
    if (params.contains(PARAM_PASSWORD) && !params.contains(PARAM_TOKEN)) {
      return offlineError("Can't sign in with a password while offline");
    }

    return m_replyCache.createLoginResponse(params.at(PARAM_USER), params.at(PARAM_TOKEN));
  case RequestType::AchievementSets:
    return m_replyCache.getResponse(request).value_or(offlineError("This game isn't available offline"));
  case RequestType::StartSession:
    m_startedOffline = true;
    return generateStartSessionResponse(request, m_replyCache, m_log);
  case RequestType::AwardAchievement:
    return generateAwardAchievementResponse(request, m_replyCache, m_log);
  case RequestType::Ping:
    return generateGenericSuccessResponse(request);
  case RequestType::SubmitLeaderboardEntry:
    return generateLeaderboardEntryResponse(request);
  default:
    return offlineError("Not available offline");
  }
}

RequestType RcheevosGateway::fromString(const std::string &requestType) {
  static const std::unordered_map<std::string_view, RequestType> TYPES{
        {"login2", RequestType::Login},
        {"achievementsets", RequestType::AchievementSets},
        {"startsession", RequestType::StartSession},
        {"awardachievement", RequestType::AwardAchievement},
        {"ping", RequestType::Ping},
        {"submitlbentry", RequestType::SubmitLeaderboardEntry}};

  const auto it = TYPES.find(requestType);
  return it == TYPES.end() ? RequestType::Unknown : it->second;
}

} // namespace firelight::achievements