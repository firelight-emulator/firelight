#include <firelight/monitoring/monitor.hpp>

#include <algorithm>
#include <atomic>
#include <gtest/gtest.h>
#include <latch>
#include <map>
#include <thread>
#include <vector>

namespace firelight::monitoring {

namespace {
Snapshot collectAll(Monitor &monitor) {
  Snapshot snapshot;
  monitor.collect(snapshot);
  return snapshot;
}

bool isSortedByStart(const std::vector<SpanRecord> &spans) {
  return std::ranges::is_sorted(spans,
                        [](const SpanRecord &a, const SpanRecord &b) { return a.startNs < b.startNs; });
}
} // namespace

TEST(Monitor, RecordsNothingWhileOff) {
  Monitor monitor;
  const auto span = monitor.span("work", "some work");
  const auto marker = monitor.marker("tick", "a tick");
  const auto series = monitor.series("level", "a level");

  const auto start = span.begin();
  span.end(start);
  marker.mark();
  series.record(1.0);

  EXPECT_EQ(start, 0);
  const auto snapshot = collectAll(monitor);
  EXPECT_TRUE(snapshot.spans.empty());
  EXPECT_TRUE(snapshot.samples.empty());
  EXPECT_FALSE(monitor.isRecording());
  EXPECT_EQ(monitor.getThreadCount(), 0u);
}

TEST(Monitor, SpanSurvivesARoundTrip) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto span = monitor.span("work", "some work");

  const auto start = span.begin();
  span.end(start);

  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.spans.size(), 1u);
  EXPECT_EQ(snapshot.spans[0].kind, span.getKind());
  EXPECT_EQ(snapshot.spans[0].startNs, start);
  EXPECT_GE(snapshot.spans[0].endNs, start);
  EXPECT_EQ(snapshot.spans[0].depth, 0);
}

TEST(Monitor, NestedScopedSpansStampTheirDepth) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto outer = monitor.span("outer", "");
  const auto inner = monitor.span("inner", "");
  const auto innermost = monitor.span("innermost", "");

  {
    ScopedSpan a(outer);
    {
      ScopedSpan b(inner);
      {
        ScopedSpan c(innermost);
      }
    }
    {
      ScopedSpan d(inner);
    }
  }

  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.spans.size(), 4u);

  for (const auto &record : snapshot.spans) {
    if (record.kind == outer.getKind()) {
      EXPECT_EQ(record.depth, 0);
    } else if (record.kind == inner.getKind()) {
      EXPECT_EQ(record.depth, 1);
    } else {
      EXPECT_EQ(record.depth, 2);
    }
  }
}

TEST(Monitor, MarkerIsZeroLength) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto marker = monitor.marker("present", "");

  marker.mark();

  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.spans.size(), 1u);
  EXPECT_EQ(snapshot.spans[0].startNs, snapshot.spans[0].endNs);
  EXPECT_EQ(snapshot.spans[0].kind, marker.getKind());
}

TEST(Monitor, SeriesSampleSurvivesARoundTrip) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto series = monitor.series("audio_buffer", "");

  series.record(0.75);

  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.samples.size(), 1u);
  EXPECT_DOUBLE_EQ(snapshot.samples[0].value, 0.75);
  EXPECT_EQ(snapshot.samples[0].kind, series.getKind());
  EXPECT_GT(snapshot.samples[0].atNs, 0);
}

TEST(Monitor, SameNameReturnsTheSameKind) {
  Monitor monitor;

  const auto first = monitor.span("run_frame", "first");
  const auto second = monitor.span("run_frame", "second");
  const auto other = monitor.span("retro_run", "");

  EXPECT_EQ(first.getKind(), second.getKind());
  EXPECT_NE(first.getKind(), other.getKind());
  const auto kinds = monitor.getKinds();
  ASSERT_EQ(kinds.size(), 2u);
  EXPECT_EQ(kinds[0].name, "run_frame");
  EXPECT_EQ(kinds[0].summary, "first");
  EXPECT_EQ(kinds[1].name, "retro_run");
  EXPECT_EQ(kinds[1].type, KindType::Span);
}

TEST(Monitor, ACollectReturnsOnlyWhatCameSinceTheLastOne) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto marker = monitor.marker("tick", "");
  const auto series = monitor.series("level", "");
  Snapshot snapshot;

  marker.mark();
  marker.mark();
  series.record(1.0);
  monitor.collect(snapshot);
  ASSERT_EQ(snapshot.spans.size(), 2u);
  ASSERT_EQ(snapshot.samples.size(), 1u);

  marker.mark();
  series.record(2.0);
  monitor.collect(snapshot);
  ASSERT_EQ(snapshot.spans.size(), 1u);
  ASSERT_EQ(snapshot.samples.size(), 1u);
  EXPECT_DOUBLE_EQ(snapshot.samples[0].value, 2.0);

  monitor.collect(snapshot);
  EXPECT_TRUE(snapshot.spans.empty());
  EXPECT_TRUE(snapshot.samples.empty());
}

TEST(Monitor, AFullBufferDropsAndCountsTheRest) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto marker = monitor.marker("tick", "");

  for (size_t count = 0; count < Monitor::BUFFER_CAPACITY + 10; ++count) {
    marker.mark();
  }

  auto snapshot = collectAll(monitor);
  EXPECT_EQ(snapshot.spans.size(), Monitor::BUFFER_CAPACITY);
  EXPECT_EQ(snapshot.droppedRecords, 10u);

  marker.mark();
  snapshot = collectAll(monitor);
  EXPECT_EQ(snapshot.spans.size(), 1u) << "a collect empties the buffer";
  EXPECT_EQ(snapshot.droppedRecords, 10u) << "the count is a running total";
}

TEST(Monitor, LastDurationFollowsTheLatestEnd) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto span = monitor.span("work", "");

  EXPECT_EQ(monitor.getLastDurationNs(span), 0);

  const auto start = span.begin();
  span.end(start);

  EXPECT_GE(monitor.getLastDurationNs(span), 0);
  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.spans.size(), 1u);
  EXPECT_EQ(monitor.getLastDurationNs(span), snapshot.spans[0].endNs - snapshot.spans[0].startNs);
}

TEST(Monitor, TogglingOffBetweenBeginAndEndWritesNothingAndKeepsDepthBalanced) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto span = monitor.span("work", "");

  const auto start = span.begin();
  monitor.setRecording(false);
  span.end(start);
  EXPECT_TRUE(collectAll(monitor).spans.empty());

  monitor.setRecording(true);
  const auto again = span.begin();
  span.end(again);

  const auto snapshot = collectAll(monitor);
  ASSERT_EQ(snapshot.spans.size(), 1u);
  EXPECT_EQ(snapshot.spans[0].depth, 0);
}

TEST(Monitor, ConcurrentWritersLoseNothingBelowCapacity) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto span = monitor.span("work", "");
  constexpr int THREADS = 4;
  constexpr int PER_THREAD = 1000;

  std::vector<std::thread> threads;

  for (auto index = 0; index < THREADS; ++index) {
    threads.emplace_back([&] {
      for (auto count = 0; count < PER_THREAD; ++count) {
        ScopedSpan scoped(span);
      }
    });
  }

  for (auto &thread : threads) {
    thread.join();
  }

  const auto snapshot = collectAll(monitor);
  EXPECT_EQ(snapshot.spans.size(), static_cast<size_t>(THREADS * PER_THREAD));
  EXPECT_EQ(snapshot.droppedRecords, 0u);
  EXPECT_TRUE(isSortedByStart(snapshot.spans));

  std::map<uint16_t, int> perThread;

  for (const auto &record : snapshot.spans) {
    perThread[record.threadId]++;
  }

  ASSERT_EQ(perThread.size(), static_cast<size_t>(THREADS));

  for (const auto &[threadId, count] : perThread) {
    EXPECT_EQ(count, PER_THREAD) << "thread " << threadId;
  }
}

TEST(Monitor, ManyThreadsCanRecordAtOnce) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto marker = monitor.marker("tick", "");
  constexpr int THREADS = 16;
  std::latch allMarked(THREADS);
  std::atomic<bool> release{false};
  std::vector<std::thread> holders;

  for (auto index = 0; index < THREADS; ++index) {
    holders.emplace_back([&] {
      marker.mark();
      allMarked.count_down();

      while (!release.load()) {
        std::this_thread::yield();
      }
    });
  }

  allMarked.wait();
  const auto snapshot = collectAll(monitor);
  EXPECT_EQ(snapshot.spans.size(), static_cast<size_t>(THREADS));
  EXPECT_EQ(snapshot.droppedRecords, 0u);
  EXPECT_EQ(monitor.getThreadCount(), static_cast<size_t>(THREADS));

  release.store(true);

  for (auto &thread : holders) {
    thread.join();
  }
}

TEST(Monitor, AnExitedThreadIsCollectedOnceAndThenForgotten) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto marker = monitor.marker("tick", "");
  constexpr int ROUNDS = 16;

  for (auto round = 0; round < ROUNDS; ++round) {
    std::thread([&] { marker.mark(); }).join();
  }

  EXPECT_EQ(monitor.getThreadCount(), static_cast<size_t>(ROUNDS));
  auto snapshot = collectAll(monitor);
  EXPECT_EQ(snapshot.spans.size(), static_cast<size_t>(ROUNDS));
  EXPECT_EQ(monitor.getThreadCount(), 0u);

  snapshot = collectAll(monitor);
  EXPECT_TRUE(snapshot.spans.empty());
}

TEST(Monitor, AMonitorMadeWhereAnotherWasStartsEmpty) {
  {
    Monitor first;
    first.setRecording(true);
    first.marker("tick", "").mark();
  }

  Monitor second;
  second.setRecording(true);
  const auto marker = second.marker("tick", "");
  marker.mark();

  const auto snapshot = collectAll(second);
  EXPECT_EQ(snapshot.spans.size(), 1u);
}

TEST(Monitor, CollectingWhileAThreadWritesLosesAndRepeatsNothing) {
  Monitor monitor;
  monitor.setRecording(true);
  const auto series = monitor.series("sequence", "");
  constexpr int TOTAL = 200000;
  std::atomic done{false};

  std::thread writer([&] {
    for (auto value = 0; value < TOTAL; ++value) {
      series.record(value);
    }

    done.store(true);
  });

  Snapshot snapshot;
  auto collected = 0;
  auto lastValue = -1.0;

  auto drain = [&] {
    monitor.collect(snapshot);

    for (const auto &sample : snapshot.samples) {
      ASSERT_GT(sample.value, lastValue);
      lastValue = sample.value;
      ++collected;
    }
  };

  while (!done.load()) {
    drain();
  }

  writer.join();
  drain();

  EXPECT_EQ(static_cast<uint64_t>(collected) + snapshot.droppedRecords, static_cast<uint64_t>(TOTAL));
}

TEST(Monitor, InstanceIsTheSameObjectEveryTime) { EXPECT_EQ(&Monitor::instance(), &Monitor::instance()); }

} // namespace firelight::monitoring
