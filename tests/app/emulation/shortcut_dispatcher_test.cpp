#include "emulation/shortcut_dispatcher.hpp"

#include "emulation/emulator_instance.hpp"

#include <firelight/event_dispatcher.hpp>

#include <QCoreApplication>
#include <QSignalSpy>
#include <gtest/gtest.h>

namespace firelight::emulation {

namespace {
class RecordingController final : public IEmulatorController {
public:
  std::vector<int> written;
  float multiplier = 1.0f;

  [[nodiscard]] float playbackMultiplier() const override { return multiplier; }

  void setPlaybackMultiplier(const float m) override { multiplier = m; }

  [[nodiscard]] bool paused() const override { return false; }

  void setPaused(bool) override {}

  void advanceOneFrame() override {}

  void writeSuspendPoint(const int index) override { written.push_back(index); }

  void loadSuspendPoint(int) override {}

  void setMicrophoneSoundHeld(audio::MicrophoneSound, bool) override {}
  void exitGame() override {}
};
} // namespace

class ShortcutDispatcherTest : public testing::Test {
protected:
  RecordingController m_controller;

  ShortcutActions m_actions{[] { return false; }, ShortcutActions::Intents{}};

  std::unique_ptr<ShortcutDispatcher> m_dispatcher;

  void SetUp() override {
    m_actions.setController(&m_controller);
    m_dispatcher = std::make_unique<ShortcutDispatcher>(m_actions);
  }

  void fire(const int playerIndex, const std::string &id,
            const input::ShortcutPhase phase = input::ShortcutPhase::Started) {
    EventDispatcher::instance().publish(
        input::ShortcutEvent{.playerIndex = playerIndex, .id = id, .phase = phase});
    QCoreApplication::processEvents();
  }
};

TEST_F(ShortcutDispatcherTest, EveryPlayerFiresShortcutsByDefault) {
  fire(0, "save_state");
  fire(1, "save_state");

  EXPECT_EQ(m_controller.written.size(), 2u);
}

TEST_F(ShortcutDispatcherTest, OnlyThePlayerWhoStartedAHoldEndsIt) {
  fire(0, "fast_forward");
  const auto fastForwarding = m_controller.multiplier;
  ASSERT_GT(fastForwarding, 1.0f);

  fire(1, "fast_forward");
  fire(1, "fast_forward", input::ShortcutPhase::Ended);
  EXPECT_FLOAT_EQ(m_controller.multiplier, fastForwarding);

  fire(0, "fast_forward", input::ShortcutPhase::Ended);
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);
}

TEST_F(ShortcutDispatcherTest, TriggerRunsTheActionImmediately) {
  m_dispatcher->trigger("save_state");

  EXPECT_EQ(m_controller.written.size(), 1u);
}

TEST_F(ShortcutDispatcherTest, HotkeysToggledBecomesAMessageNamingThePlayer) {
  QSignalSpy spy(m_dispatcher.get(), &ShortcutDispatcher::notified);

  EventDispatcher::instance().publish(input::HotkeysToggledEvent{.playerIndex = 1, .enabled = false});
  QCoreApplication::processEvents();

  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).toString(), QString("Hotkeys off — Player 2"));
}

TEST_F(ShortcutDispatcherTest, TogglingTheMicrophoneSaysSo) {
  QSignalSpy spy(m_dispatcher.get(), &ShortcutDispatcher::notified);

  EventDispatcher::instance().publish(MicrophoneToggledEvent{.on = true});
  EventDispatcher::instance().publish(MicrophoneToggledEvent{.on = false});
  QCoreApplication::processEvents();

  ASSERT_EQ(spy.count(), 2);
  EXPECT_EQ(spy.at(0).at(0).toString(), QString("Microphone on"));
  EXPECT_EQ(spy.at(1).at(0).toString(), QString("Microphone off"));
}

TEST_F(ShortcutDispatcherTest, TurningHotkeysBackOnSaysSo) {
  QSignalSpy spy(m_dispatcher.get(), &ShortcutDispatcher::notified);

  EventDispatcher::instance().publish(input::HotkeysToggledEvent{.playerIndex = 0, .enabled = true});
  QCoreApplication::processEvents();

  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).toString(), QString("Hotkeys on — Player 1"));
}

} // namespace firelight::emulation
