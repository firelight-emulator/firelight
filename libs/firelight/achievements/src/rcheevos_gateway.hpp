#pragma once
#include "reply_cache.hpp"
#include "unlock_log.hpp"

#include <firelight/achievements/credential_store.hpp>
#include <firelight/http_client.hpp>
#include <firelight/util/timer.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <thread>

namespace firelight::achievements {

class RcheevosGateway {
public:
  explicit RcheevosGateway(IHttpClient &httpClient, ICredentialStore &credentialStore, IReplyCache &replyCache,
                           IUnlockLog &unlockLog, std::chrono::milliseconds checkInterval = std::chrono::seconds(60));

  [[nodiscard]] bool isOnline() const;
  [[nodiscard]] bool startedOffline() const;

  void post(std::string url, std::string body, std::string contentType, int64_t sessionId, ReplyCallback onReply);

  void sync();

  void setScoresChangedHandler(std::function<void()> handler);

  void checkScores();

  void stop();
private:
  using Task = std::function<void()>;

  void run(const std::stop_token &stopToken);
  std::optional<Task> waitForTask(const std::stop_token &stopToken);
  void queue(Task task);
  void goOffline();
  void checkServer();

  void startSending();
  void sendNextUnsent();
  void scoresMayHaveChanged();

  Request createRequest(std::string url, std::string body, std::string contentType);

  HttpResponse sendOnline(const Request &request);
  HttpResponse replyOffline(const Request &request);

  static RequestType fromString(const std::string &requestType);
  [[nodiscard]] static bool passwordIsPresent(const std::string& bodyString);

  IHttpClient &m_httpClient;
  ICredentialStore &m_credentialStore;
  IReplyCache &m_replyCache;
  IUnlockLog &m_log;

  std::atomic<bool> m_online = true;
  std::atomic<bool> m_startedOffline = false;

  util::Timer m_timer{};

  std::chrono::time_point<std::chrono::steady_clock> m_nextCheck{};
  std::chrono::milliseconds m_checkInterval;

  bool m_sending = false;
  bool m_resendDue = false;

  std::mutex m_mutex;
  std::condition_variable_any m_wake;
  std::deque<Task> m_tasks;
  std::function<void()> m_scoresChanged;
  std::jthread m_thread;
};

} // namespace firelight::achievements