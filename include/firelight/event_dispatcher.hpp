#pragma once
#include <any>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <typeindex>
#include <vector>

// A handle that automatically unsubscribes when it goes out of scope
class ScopedConnection {
public:
  ScopedConnection() = default;

  explicit ScopedConnection(std::function<void()> disconnect) : m_disconnect(std::move(disconnect)) {}

  ~ScopedConnection() {
    if (m_disconnect) {
      m_disconnect();
    }
  }

  ScopedConnection(ScopedConnection &&other) noexcept : m_disconnect(std::move(other.m_disconnect)) {}

  ScopedConnection &operator=(ScopedConnection &&other) noexcept {
    if (this != &other) {
      if (m_disconnect) {
        m_disconnect();
      }

      m_disconnect = std::move(other.m_disconnect);
    }
    return *this;
  }

private:
  std::function<void()> m_disconnect;
};

class EventDispatcher {
public:
  EventDispatcher() = default;

  static EventDispatcher &instance() {
    static EventDispatcher dispatcher;
    return dispatcher;
  }

  template <typename TEvent> [[nodiscard]] ScopedConnection subscribe(std::function<void(const TEvent &)> callback) {
    const auto type = std::type_index(typeid(TEvent));
    auto subscription = std::make_shared<Subscription>();
    subscription->callback = [cb = std::move(callback)](const std::any &event) {
      cb(std::any_cast<const TEvent &>(event));
    };

    {
      std::lock_guard lock(m_mutex);
      m_subscribers[type].push_back(subscription);
    }

    return ScopedConnection([this, type, subscription] {
      {
        std::lock_guard lock(m_mutex);
        std::erase(m_subscribers[type], subscription);
      }

      // Recursive, so a callback can disconnect itself or publish again on its own thread
      std::lock_guard calling(subscription->calling);
      subscription->connected = false;
    });
  }

  template <typename TEvent> void publish(const TEvent &event) {
    std::vector<std::shared_ptr<Subscription>> subscriptions;
    {
      std::lock_guard lock(m_mutex);
      if (const auto it = m_subscribers.find(std::type_index(typeid(TEvent))); it != m_subscribers.end()) {
        subscriptions = it->second;
      }
    }

    const std::any wrapped = event;
    for (const auto &subscription : subscriptions) {
      std::lock_guard calling(subscription->calling);
      if (subscription->connected) {
        subscription->callback(wrapped);
      }
    }
  }

private:
  struct Subscription {
    std::function<void(const std::any &)> callback;
    std::recursive_mutex calling;
    bool connected = true;
  };

  std::mutex m_mutex;
  std::map<std::type_index, std::vector<std::shared_ptr<Subscription>>> m_subscribers;
};
