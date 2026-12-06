#include <firelight/monitoring/monitor.hpp>

#include <algorithm>
#include <chrono>

namespace firelight::monitoring {

// The writing thread fills spans and samples under mutex. collect() swaps spans and samples
// with the spares under mutex, then reads the spares outside it
struct ThreadBuffer {
  std::mutex mutex;
  std::vector<SpanRecord> spans;
  std::vector<SampleRecord> samples;
  std::vector<SpanRecord> spareSpans;
  std::vector<SampleRecord> spareSamples;
  bool isFinished = false;
  int depth = 0;
  uint16_t threadId = 0;
};

namespace {

// Gives every monitor its own id, never reused
std::atomic<uint64_t> g_nextMonitorId{1};

// The buffers the calling thread writes into, one per monitor
struct ThreadBuffers {
  struct Entry {
    uint64_t monitorId = 0;
    std::shared_ptr<ThreadBuffer> buffer;
  };

  std::vector<Entry> entries;

  // Marks each buffer finished, so collect() forgets it once it's emptied
  ~ThreadBuffers() {
    for (const auto &entry : entries) {
      std::lock_guard lock(entry.buffer->mutex);
      entry.buffer->isFinished = true;
    }
  }
};

thread_local ThreadBuffers g_threadBuffers;

} // namespace

//****************
// Span
//****************

Span::Span(Monitor *monitor, const KindId kind) : m_monitor(monitor), m_kind(kind) {}

int64_t Span::begin() const {
  if (m_kind == 0 || !m_monitor || !m_monitor->isRecording()) {
    return 0;
  }

  m_monitor->getThreadBuffer().depth++;
  return Monitor::now();
}

void Span::end(const int64_t startNs) const {
  if (startNs == 0) {
    return;
  }

  auto &buffer = m_monitor->getThreadBuffer();
  const auto depth = --buffer.depth;

  if (!m_monitor->isRecording()) {
    return;
  }

  m_monitor->writeSpan(buffer, m_kind, startNs, Monitor::now(), static_cast<uint8_t>(std::max(depth, 0)));
}

KindId Span::getKind() const { return m_kind; }

//****************
// ScopedSpan
//****************

ScopedSpan::ScopedSpan(const Span span) : m_span(span), m_startNs(span.begin()) {}

ScopedSpan::~ScopedSpan() { m_span.end(m_startNs); }

//****************
// Marker
//****************

Marker::Marker(Monitor *monitor, const KindId kind) : m_monitor(monitor), m_kind(kind) {}

void Marker::mark() const {
  if (m_kind == 0 || !m_monitor || !m_monitor->isRecording()) {
    return;
  }

  const auto nowNs = Monitor::now();
  m_monitor->writeSpan(m_monitor->getThreadBuffer(), m_kind, nowNs, nowNs, 0);
}

KindId Marker::getKind() const { return m_kind; }

//****************
// Series
//****************

Series::Series(Monitor *monitor, const KindId kind) : m_monitor(monitor), m_kind(kind) {}

void Series::record(const double value) const {
  if (m_kind == 0 || !m_monitor || !m_monitor->isRecording()) {
    return;
  }

  m_monitor->writeSample(m_monitor->getThreadBuffer(), m_kind, value);
}

KindId Series::getKind() const { return m_kind; }

//****************
// Monitor
//****************

Monitor::Monitor() : m_id(g_nextMonitorId.fetch_add(1, std::memory_order_relaxed)) {}

Monitor::~Monitor() = default;

Monitor &Monitor::instance() {
  static Monitor monitor;
  return monitor;
}

int64_t Monitor::now() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

Span Monitor::span(const std::string_view name, const std::string_view summary) {
  return {this, registerKind(name, summary, KindType::Span)};
}

Marker Monitor::marker(const std::string_view name, const std::string_view summary) {
  return {this, registerKind(name, summary, KindType::Marker)};
}

Series Monitor::series(const std::string_view name, const std::string_view summary) {
  return {this, registerKind(name, summary, KindType::Series)};
}

void Monitor::setRecording(const bool recording) { m_recording.store(recording, std::memory_order_relaxed); }

bool Monitor::isRecording() const { return m_recording.load(std::memory_order_relaxed); }

void Monitor::collect(Snapshot &out) {
  std::lock_guard collectLock(m_collectMutex);
  out.spans.clear();
  out.samples.clear();

  std::vector<std::shared_ptr<ThreadBuffer>> buffers;

  {
    std::lock_guard lock(m_mutex);
    buffers = m_buffers;
  }

  for (const auto &buffer : buffers) {
    auto isFinished = false;

    {
      std::lock_guard lock(buffer->mutex);
      buffer->spans.swap(buffer->spareSpans);
      buffer->samples.swap(buffer->spareSamples);
      isFinished = buffer->isFinished;
    }

    out.spans.insert(out.spans.end(), buffer->spareSpans.begin(), buffer->spareSpans.end());
    out.samples.insert(out.samples.end(), buffer->spareSamples.begin(), buffer->spareSamples.end());
    buffer->spareSpans.clear();
    buffer->spareSamples.clear();

    if (isFinished) {
      std::lock_guard lock(m_mutex);
      std::erase(m_buffers, buffer);
    }
  }

  out.droppedRecords = m_droppedRecords.load(std::memory_order_relaxed);
  std::stable_sort(out.spans.begin(), out.spans.end(),
                   [](const SpanRecord &a, const SpanRecord &b) { return a.startNs < b.startNs; });
  std::stable_sort(out.samples.begin(), out.samples.end(),
                   [](const SampleRecord &a, const SampleRecord &b) { return a.atNs < b.atNs; });
}

int64_t Monitor::getLastDurationNs(const Span span) const {
  const auto kind = span.getKind();

  if (kind == 0 || kind >= MAX_KINDS) {
    return 0;
  }

  return m_lastDurationNs[kind].load(std::memory_order_relaxed);
}

std::vector<KindInfo> Monitor::getKinds() const {
  std::lock_guard lock(m_mutex);
  return m_kinds;
}

size_t Monitor::getThreadCount() const {
  std::lock_guard lock(m_mutex);
  return m_buffers.size();
}

KindId Monitor::registerKind(const std::string_view name, const std::string_view summary, const KindType type) {
  std::lock_guard lock(m_mutex);

  for (const auto &kind : m_kinds) {
    if (kind.name == name) {
      return kind.id;
    }
  }

  if (m_kinds.size() >= static_cast<size_t>(MAX_KINDS - 1)) {
    return 0;
  }

  const auto id = static_cast<KindId>(m_kinds.size() + 1);
  m_kinds.push_back({id, type, std::string(name), std::string(summary)});
  return id;
}

ThreadBuffer &Monitor::getThreadBuffer() {
  auto &entries = g_threadBuffers.entries;

  for (const auto &entry : entries) {
    if (entry.monitorId == m_id) {
      return *entry.buffer;
    }
  }

  // Drops the buffers of monitors that no longer exist
  std::erase_if(entries, [](const ThreadBuffers::Entry &entry) { return entry.buffer.use_count() == 1; });

  auto buffer = std::make_shared<ThreadBuffer>();
  buffer->spans.reserve(BUFFER_CAPACITY);
  buffer->samples.reserve(BUFFER_CAPACITY);
  buffer->spareSpans.reserve(BUFFER_CAPACITY);
  buffer->spareSamples.reserve(BUFFER_CAPACITY);

  {
    std::lock_guard lock(m_mutex);
    buffer->threadId = m_nextThreadId++;
    m_buffers.push_back(buffer);
  }

  entries.push_back({m_id, buffer});
  return *buffer;
}

void Monitor::writeSpan(ThreadBuffer &buffer, const KindId kind, const int64_t startNs, const int64_t endNs,
                        const uint8_t depth) {
  if (kind < MAX_KINDS) {
    m_lastDurationNs[kind].store(endNs - startNs, std::memory_order_relaxed);
  }

  std::lock_guard lock(buffer.mutex);

  if (buffer.spans.size() >= BUFFER_CAPACITY) {
    m_droppedRecords.fetch_add(1, std::memory_order_relaxed);
    return;
  }

  buffer.spans.push_back({startNs, endNs, kind, depth, buffer.threadId});
}

void Monitor::writeSample(ThreadBuffer &buffer, const KindId kind, const double value) {
  const auto atNs = now();
  std::lock_guard lock(buffer.mutex);

  if (buffer.samples.size() >= BUFFER_CAPACITY) {
    m_droppedRecords.fetch_add(1, std::memory_order_relaxed);
    return;
  }

  buffer.samples.push_back({atNs, value, kind, buffer.threadId});
}

} // namespace firelight::monitoring
