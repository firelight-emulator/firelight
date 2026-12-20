#include "firelight/util/timer.hpp"

namespace firelight::util {

Timer::Timer() = default;

void Timer::start() {
  if (!m_running) {
    m_startTime = m_nowSupplier();
    m_running = true;
  }
}

std::chrono::milliseconds Timer::pause() {
  if (m_running) {
    m_elapsedTime += m_nowSupplier() - m_startTime;
    m_running = false;
  }

  return std::chrono::duration_cast<std::chrono::milliseconds>(m_elapsedTime);
}

std::chrono::milliseconds Timer::restart() {
  const auto now = m_nowSupplier();

  std::chrono::steady_clock::duration elapsed = m_elapsedTime;
  if (m_running) {
    elapsed += now - m_startTime;
  }

  m_startTime = now;
  m_elapsedTime = std::chrono::milliseconds(0);

  m_running = true;
  return std::chrono::duration_cast<std::chrono::milliseconds>(elapsed);
}

std::chrono::milliseconds Timer::elapsed() const {
  auto total = m_elapsedTime;
  if (m_running) {
    total += m_nowSupplier() - m_startTime;
  }

  return std::chrono::duration_cast<std::chrono::milliseconds>(total);
}

std::chrono::milliseconds Timer::timeSinceEpoch() const {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch());
}

std::chrono::time_point<std::chrono::steady_clock> Timer::now() const {
  return m_nowSupplier();
}

} // namespace firelight::util