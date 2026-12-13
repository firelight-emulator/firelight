#include <firelight/event_dispatcher.hpp>

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <optional>
#include <thread>

namespace {

struct FooEvent {
  int value;
};

struct BarEvent {};

TEST(EventDispatcherTest, DeliversToSubscriber) {
  EventDispatcher bus;
  int received = 0;
  auto conn = bus.subscribe<FooEvent>([&](const FooEvent &e) { received += e.value; });

  bus.publish(FooEvent{.value = 5});
  bus.publish(FooEvent{.value = 3});

  EXPECT_EQ(received, 8);
}

TEST(EventDispatcherTest, ScopedConnectionUnsubscribes) {
  EventDispatcher bus;
  int received = 0;
  {
    auto conn = bus.subscribe<BarEvent>([&](const BarEvent &) { received++; });
    bus.publish(BarEvent{});
    EXPECT_EQ(received, 1);
  }

  bus.publish(BarEvent{});
  EXPECT_EQ(received, 1);
}

TEST(EventDispatcherTest, InstancesAreIndependent) {
  EventDispatcher a;
  EventDispatcher b;
  int aCount = 0;
  auto conn = a.subscribe<FooEvent>([&](const FooEvent &) { aCount++; });

  b.publish(FooEvent{.value = 1});
  EXPECT_EQ(aCount, 0);

  a.publish(FooEvent{.value = 1});
  EXPECT_EQ(aCount, 1);
}
TEST(EventDispatcherTest, UnsubscribingWaitsForACallbackRunningOnAnotherThread) {
  EventDispatcher bus;
  std::atomic_bool started = false;
  std::atomic_bool finished = false;
  auto conn = std::make_optional(bus.subscribe<BarEvent>([&](const BarEvent &) {
    started = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    finished = true;
  }));

  std::thread publisher([&] { bus.publish(BarEvent{}); });
  while (!started) {
    std::this_thread::yield();
  }

  conn.reset();
  EXPECT_TRUE(finished);
  publisher.join();
}

TEST(EventDispatcherTest, ASubscriberRemovedMidPublishIsNotCalled) {
  EventDispatcher bus;
  int secondCalls = 0;
  std::optional<ScopedConnection> second;
  auto first = bus.subscribe<BarEvent>([&](const BarEvent &) { second.reset(); });
  second = bus.subscribe<BarEvent>([&](const BarEvent &) { secondCalls++; });

  bus.publish(BarEvent{});

  EXPECT_EQ(secondCalls, 0);
}

TEST(EventDispatcherTest, ACallbackCanUnsubscribeItself) {
  EventDispatcher bus;
  int calls = 0;
  std::optional<ScopedConnection> conn;
  conn = bus.subscribe<BarEvent>([&](const BarEvent &) {
    calls++;
    conn.reset();
  });

  bus.publish(BarEvent{});
  bus.publish(BarEvent{});

  EXPECT_EQ(calls, 1);
}

TEST(EventDispatcherTest, ACallbackCanPublishTheSameEvent) {
  EventDispatcher bus;
  int calls = 0;
  auto conn = bus.subscribe<FooEvent>([&](const FooEvent &e) {
    calls++;
    if (e.value > 0) {
      bus.publish(FooEvent{.value = e.value - 1});
    }
  });

  bus.publish(FooEvent{.value = 2});

  EXPECT_EQ(calls, 3);
}
} // namespace
