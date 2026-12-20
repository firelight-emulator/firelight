#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <spdlog/sinks/callback_sink.h>
#include <spdlog/spdlog.h>
#include <string>
#include <string_view>
#include <vector>

namespace firelight::achievements {

class LogHook {
public:
  LogHook(std::string text, std::function<void()> action) : m_text(std::move(text)), m_action(std::move(action)) {
    const std::lock_guard lock(registryMutex());
    registry().push_back(this);
  }

  ~LogHook() {
    const std::lock_guard lock(registryMutex());
    std::erase(registry(), this);
  }

  LogHook(const LogHook &) = delete;
  LogHook &operator=(const LogHook &) = delete;

  static void install() {
    const auto logger = spdlog::default_logger();

    for (const auto &sink : logger->sinks()) {
      sink->set_level(logger->level());
    }
    logger->set_level(spdlog::level::info);
    logger->sinks().push_back(std::make_shared<spdlog::sinks::callback_sink_st>(&LogHook::run));
  }

private:
  static void run(const spdlog::details::log_msg &message) {
    const std::string_view text(message.payload.data(), message.payload.size());

    std::vector<std::function<void()>> actions;
    {
      const std::lock_guard lock(registryMutex());
      for (auto *hook : registry()) {
        if (!hook->m_fired && text.find(hook->m_text) != std::string_view::npos) {
          hook->m_fired = true;
          actions.push_back(hook->m_action);
        }
      }
    }

    for (const auto &action : actions) {
      action();
    }
  }

  static std::mutex &registryMutex() {
    static std::mutex mutex;
    return mutex;
  }

  static std::vector<LogHook *> &registry() {
    static std::vector<LogHook *> hooks;
    return hooks;
  }

  std::string m_text;
  std::function<void()> m_action;
  bool m_fired = false;
};

} // namespace firelight::achievements
