#pragma once

#include <chrono>
#include <functional>

namespace firelight::util {
class Timer {
public:
  Timer();

  /// This is just for testing. Default constructor uses steady_clock::now()
  explicit Timer(std::function<std::chrono::steady_clock::time_point()> nowSupplier) : m_nowSupplier(std::move(nowSupplier)) {}

  /// Starts the timer if it is not already running
  void start();

  /// Pauses the timer and returns the total elapsed time in milliseconds.
  /// If the timer is already paused, returns the total elapsed time without changing it
  std::chrono::milliseconds pause();

  /// Restarts the timer and returns the total elapsed time in milliseconds
  std::chrono::milliseconds restart();

  [[nodiscard]] std::chrono::milliseconds elapsed() const;

  /// Returns unix epoch millis (since Jan 1, 1970). Mostly for convenience
  [[nodiscard]] std::chrono::milliseconds timeSinceEpoch() const;

  /// Returns the current time point according to the timer's clock. Mostly for convenience
  [[nodiscard]] std::chrono::time_point<std::chrono::steady_clock> now() const;

private:
  bool m_running = false;
  std::chrono::steady_clock::time_point m_startTime;
  std::chrono::steady_clock::duration m_elapsedTime{};

  std::function<std::chrono::steady_clock::time_point()> m_nowSupplier = [] {
    return std::chrono::steady_clock::now();
  };
};
} // namespace firelight::util