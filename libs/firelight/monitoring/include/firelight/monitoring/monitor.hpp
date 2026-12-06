#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace firelight::monitoring {

class Monitor;

/// One recording thread's records since the last collect
struct ThreadBuffer;

/// Identifies one registered span, marker or series
using KindId = uint16_t;

enum class KindType : uint8_t { Span, Marker, Series };

struct KindInfo {
  KindId id = 0;
  KindType type = KindType::Span;
  std::string name;
  std::string summary;
};

/// One timed stretch of work, or an instant when startNs equals endNs
struct SpanRecord {
  int64_t startNs = 0;
  int64_t endNs = 0;
  KindId kind = 0;
  uint8_t depth = 0;
  uint16_t threadId = 0;
};

/// One value of a series
struct SampleRecord {
  int64_t atNs = 0;
  double value = 0.0;
  KindId kind = 0;
  uint16_t threadId = 0;
};

/// Everything one collect() found, oldest first
struct Snapshot {
  std::vector<SpanRecord> spans;
  std::vector<SampleRecord> samples;
  uint64_t droppedRecords = 0; /// Writes that found their thread's buffer full
};

/// Handle for one kind of span. Copyable and safe to share across threads: the start stamp is returned to the caller
/// rather than kept here
class Span {
public:
  Span() = default;

  Span(Monitor *monitor, KindId kind);

  /// Stamps the start and enters one level of nesting on the calling thread
  /// @return The start stamp, or 0 when nothing will be recorded
  [[nodiscard]] int64_t begin() const;

  /// Leaves the nesting level and writes the record; a startNs of 0 writes nothing
  void end(int64_t startNs) const;

  [[nodiscard]] KindId getKind() const;

private:
  Monitor *m_monitor = nullptr;
  KindId m_kind = 0;
};

/// Brackets a scope with one span
class ScopedSpan {
public:
  explicit ScopedSpan(Span span);

  ~ScopedSpan();

  ScopedSpan(const ScopedSpan &) = delete;

  ScopedSpan &operator=(const ScopedSpan &) = delete;

private:
  Span m_span;
  int64_t m_startNs = 0;
};

/// Handle for one kind of instant event
class Marker {
public:
  Marker() = default;

  Marker(Monitor *monitor, KindId kind);

  void mark() const;

  [[nodiscard]] KindId getKind() const;

private:
  Monitor *m_monitor = nullptr;
  KindId m_kind = 0;
};

/// Handle for one series of values over time
class Series {
public:
  Series() = default;

  Series(Monitor *monitor, KindId kind);

  void record(double value) const;

  [[nodiscard]] KindId getKind() const;

private:
  Monitor *m_monitor = nullptr;
  KindId m_kind = 0;
};

/// Registers kinds, takes their records from any thread, and hands them back as a time-ordered snapshot. Each thread
/// writes into its own buffer under that buffer's lock
class Monitor {
public:
  /// How many records of each type one thread holds between two collects
  static constexpr size_t BUFFER_CAPACITY = 8192;

  static constexpr int MAX_KINDS = 256;

  Monitor();

  ~Monitor();

  Monitor(const Monitor &) = delete;

  Monitor &operator=(const Monitor &) = delete;

  static Monitor &instance();

  /// @return The current time on the clock every record uses, in nanoseconds
  static int64_t now();

  /// Registers a span kind, or returns the existing one with the same name
  Span span(std::string_view name, std::string_view summary);

  /// Registers a marker kind, or returns the existing one with the same name
  Marker marker(std::string_view name, std::string_view summary);

  /// Registers a series kind, or returns the existing one with the same name
  Series series(std::string_view name, std::string_view summary);

  void setRecording(bool recording);

  [[nodiscard]] bool isRecording() const;

  /// Replaces the contents of out with every record written since the previous collect(), oldest first
  void collect(Snapshot &out);

  /// @return The duration of the most recently ended span of this kind, on any thread, or 0
  [[nodiscard]] int64_t getLastDurationNs(Span span) const;

  /// @return Every registered kind, in registration order
  [[nodiscard]] std::vector<KindInfo> getKinds() const;

  /// @return How many threads have a buffer, counting exited ones whose records haven't been collected yet
  [[nodiscard]] size_t getThreadCount() const;

private:
  friend class Span;
  friend class Marker;
  friend class Series;

  /// Adds a kind under the registry lock, or finds the one already using the name
  KindId registerKind(std::string_view name, std::string_view summary, KindType type);

  /// @return The calling thread's buffer, set up on its first use
  ThreadBuffer &getThreadBuffer();

  void writeSpan(ThreadBuffer &buffer, KindId kind, int64_t startNs, int64_t endNs, uint8_t depth);

  void writeSample(ThreadBuffer &buffer, KindId kind, double value);

  uint64_t m_id = 0;

  mutable std::mutex m_mutex;
  std::vector<KindInfo> m_kinds;
  std::vector<std::shared_ptr<ThreadBuffer>> m_buffers;
  uint16_t m_nextThreadId = 0;

  std::mutex m_collectMutex;
  std::atomic<bool> m_recording{false};
  std::array<std::atomic<int64_t>, MAX_KINDS> m_lastDurationNs{};
  std::atomic<uint64_t> m_droppedRecords{0};
};

} // namespace firelight::monitoring
