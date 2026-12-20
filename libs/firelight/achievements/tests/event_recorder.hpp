#pragma once

#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

#include <any>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <vector>

namespace firelight::achievements {

class EventRecorder {
public:
  static constexpr std::chrono::milliseconds WAIT{2000};

  EventRecorder() {
    listen<SignedInEvent, SignInFailedEvent, SignedOutEvent, ScoresChangedEvent, GameLoadedEvent,
           HardcoreStateChangedEvent, GameLoadFailedEvent, GameUnloadedEvent, AchievementUnlockedEvent,
           ProgressShownEvent, ProgressHiddenEvent, ChallengeShownEvent, ChallengeHiddenEvent, SetCompletedEvent,
           GameCompletedEvent, ResetRequestedEvent, AchievementDataChangedEvent>();
  }

  EventRecorder(const EventRecorder &) = delete;
  EventRecorder &operator=(const EventRecorder &) = delete;

  template <typename TEvent> [[nodiscard]] std::vector<TEvent> all() const {
    const std::lock_guard lock(m_mutex);
    return matching<TEvent>();
  }

  template <typename TEvent> [[nodiscard]] std::size_t count() const { return all<TEvent>().size(); }

  template <typename TEvent> [[nodiscard]] bool has() const { return count<TEvent>() > 0; }

  template <typename TEvent> [[nodiscard]] std::optional<TEvent> last() const {
    const auto events = all<TEvent>();
    return events.empty() ? std::nullopt : std::optional<TEvent>(events.back());
  }

  template <typename TEvent>
  [[nodiscard]] bool waitFor(const std::size_t count = 1, const std::chrono::milliseconds timeout = WAIT) const {
    std::unique_lock lock(m_mutex);
    return m_changed.wait_for(lock, timeout, [&] { return matching<TEvent>().size() >= count; });
  }

  void clear() {
    const std::lock_guard lock(m_mutex);
    m_events.clear();
  }

private:
  template <typename... TEvents> void listen() {
    (m_connections.push_back(
         EventDispatcher::instance().subscribe<TEvents>([this](const TEvents &event) { record(event); })),
     ...);
  }

  void record(std::any event) {
    {
      const std::lock_guard lock(m_mutex);
      m_events.push_back(std::move(event));
    }
    m_changed.notify_all();
  }

  template <typename TEvent> std::vector<TEvent> matching() const {
    std::vector<TEvent> events;
    for (const auto &event : m_events) {
      if (const auto *typed = std::any_cast<TEvent>(&event)) {
        events.push_back(*typed);
      }
    }
    return events;
  }

  mutable std::mutex m_mutex;
  mutable std::condition_variable m_changed;
  std::vector<std::any> m_events;
  std::vector<ScopedConnection> m_connections;
};

} // namespace firelight::achievements
