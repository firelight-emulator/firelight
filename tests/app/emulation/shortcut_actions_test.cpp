#include "emulation/shortcut_actions.hpp"

#include <firelight/input/shortcut_registry.hpp>
#include <firelight/saves/suspend_point.hpp>

#include <gtest/gtest.h>
#include <set>

namespace firelight::emulation {

namespace {
class FakeController final : public IEmulatorController {
public:
  float multiplier = 1.0f;
  bool isPaused = false;
  int framesAdvanced = 0;
  std::vector<int> written;
  std::vector<int> loaded;
  int exits = 0;
  std::set<audio::MicrophoneSound> heldSounds;

  [[nodiscard]] float playbackMultiplier() const override { return multiplier; }

  void setPlaybackMultiplier(const float m) override { multiplier = m; }

  [[nodiscard]] bool paused() const override { return isPaused; }

  void setPaused(const bool p) override { isPaused = p; }

  void advanceOneFrame() override { ++framesAdvanced; }

  void writeSuspendPoint(const int index) override { written.push_back(index); }

  void loadSuspendPoint(const int index) override { loaded.push_back(index); }

  void setMicrophoneSoundHeld(const audio::MicrophoneSound sound, const bool held) override {
    if (held) {
      heldSounds.insert(sound);
    } else {
      heldSounds.erase(sound);
    }
  }

  void exitGame() override { ++exits; }
};
} // namespace

class ShortcutActionsTest : public testing::Test {
protected:
  void SetUp() override {
    m_actions.setController(&m_controller);
    m_actions.setIntents({
        .openQuickMenu = [this] { ++m_quickMenus; },
        .openRewindMenu = [this] { ++m_rewindMenus; },
        .toggleFullscreen = [this] { ++m_fullscreens; },
        .resetGame = [this] { ++m_resets; },
        .notify = [this](const std::string &message) { m_messages.push_back(message); },
    });
  }

  void TearDown() override { input::ShortcutRegistry::instance().clear(); }

  void press(const std::string &id) { m_actions.handle(id, input::ShortcutPhase::Started); }

  void release(const std::string &id) { m_actions.handle(id, input::ShortcutPhase::Ended); }

  FakeController m_controller;
  bool m_hardcore = false;
  int m_quickMenus = 0;
  int m_rewindMenus = 0;
  int m_fullscreens = 0;
  int m_resets = 0;
  std::vector<std::string> m_messages;

  ShortcutActions m_actions{[this] { return m_hardcore; }, ShortcutActions::Intents{}};
};

TEST_F(ShortcutActionsTest, SavingAndLoadingNameTheSlot) {
  press("save_state");
  EXPECT_EQ(m_messages.back(), "Created suspend point in slot 1");

  press("state_slot_next");
  EXPECT_EQ(m_messages.back(), "Suspend point slot 2");

  press("load_state");
  EXPECT_EQ(m_messages.back(), "Loaded suspend point from slot 2");
}

TEST_F(ShortcutActionsTest, SpeedMessagesReadAsMultipliers) {
  press("speed_up");
  EXPECT_EQ(m_messages.back(), "Speed 2x");

  press("slow_down");
  press("slow_down");
  EXPECT_EQ(m_messages.back(), "Speed 0.5x");
}

TEST_F(ShortcutActionsTest, ReleasingAHoldReportsTheRestoredSpeed) {
  m_controller.multiplier = 2.0f;
  press("fast_forward");
  ASSERT_EQ(m_messages.back(), "Speed 4x");

  release("fast_forward");
  EXPECT_EQ(m_messages.back(), "Speed 2x");
}

TEST_F(ShortcutActionsTest, FrameAdvanceSaysNothing) {
  press("frame_advance");
  EXPECT_TRUE(m_messages.empty());
}

TEST_F(ShortcutActionsTest, HoldFastForwardRestoresThePreviousSpeed) {
  m_controller.multiplier = 2.0f;

  press("fast_forward");
  EXPECT_GT(m_controller.multiplier, 2.0f);

  release("fast_forward");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 2.0f);
}

TEST_F(ShortcutActionsTest, ASecondHoldDoesNotClobberTheRestorePoint) {
  press("fast_forward");
  const auto fastForwarding = m_controller.multiplier;

  press("slow_motion");
  EXPECT_FLOAT_EQ(m_controller.multiplier, fastForwarding);

  release("fast_forward");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);
}

TEST_F(ShortcutActionsTest, SpeedStepsDoubleAndHalveWithinBounds) {
  press("speed_up");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 2.0f);
  press("speed_up");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 4.0f);

  for (int i = 0; i < 10; ++i) {
    press("slow_down");
  }
  EXPECT_GE(m_controller.multiplier, 0.25f) << "slowing down has a floor";

  for (int i = 0; i < 20; ++i) {
    press("speed_up");
  }
  EXPECT_LE(m_controller.multiplier, 16.0f) << "speeding up has a ceiling";
}

TEST_F(ShortcutActionsTest, ToggleFastForwardFlipsBetweenSpeedAndNormal) {
  press("toggle_fast_forward");
  EXPECT_GT(m_controller.multiplier, 1.0f);
  press("toggle_fast_forward");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);
}

TEST_F(ShortcutActionsTest, SaveAndLoadUseTheSlotCursor) {
  EXPECT_EQ(m_actions.suspendPointSlot(), 1);

  press("save_state");
  press("state_slot_next");
  press("save_state");
  press("load_state");

  ASSERT_EQ(m_controller.written.size(), 2u);
  EXPECT_EQ(m_controller.written[0], 1);
  EXPECT_EQ(m_controller.written[1], 2);
  ASSERT_EQ(m_controller.loaded.size(), 1u);
  EXPECT_EQ(m_controller.loaded[0], 2);
}

TEST_F(ShortcutActionsTest, SlotCursorWrapsRatherThanSticking) {
  press("state_slot_prev");
  EXPECT_EQ(m_actions.suspendPointSlot(), saves::MAX_NUM_SUSPEND_POINTS) << "stepping below the first slot wraps";

  press("state_slot_next");
  EXPECT_EQ(m_actions.suspendPointSlot(), 1) << "and stepping past the last wraps back";
}

TEST_F(ShortcutActionsTest, PauseFlipsWhicheverDevicePressedIt) {
  press("pause");
  EXPECT_TRUE(m_controller.isPaused);
  press("pause");
  EXPECT_FALSE(m_controller.isPaused);
}

TEST_F(ShortcutActionsTest, HardcoreModeBlocksTheActionsThatCheat) {
  m_hardcore = true;

  press("load_state");
  press("open_rewind_menu");
  press("frame_advance");
  press("slow_motion");

  EXPECT_TRUE(m_controller.loaded.empty());
  EXPECT_EQ(m_rewindMenus, 0);
  EXPECT_EQ(m_controller.framesAdvanced, 0);
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);

  press("save_state");
  press("speed_up");
  EXPECT_EQ(m_controller.written.size(), 1u);
  EXPECT_GT(m_controller.multiplier, 1.0f);
}

TEST_F(ShortcutActionsTest, HardcoreModeOnlySlowsBackDownToNormalSpeed) {
  m_hardcore = true;

  press("speed_up");
  press("slow_down");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);

  press("slow_down");
  EXPECT_FLOAT_EQ(m_controller.multiplier, 1.0f);
}

TEST_F(ShortcutActionsTest, ExitGameNeedsARunningGame) {
  press("exit_game");
  EXPECT_EQ(m_controller.exits, 1);

  m_actions.setController(nullptr);
  press("exit_game");
  EXPECT_EQ(m_controller.exits, 1);
}

TEST_F(ShortcutActionsTest, MicrophoneSoundsLastAsLongAsTheirShortcutsAreHeld) {
  press("microphone_blow");
  press("microphone_noise");
  EXPECT_EQ(m_controller.heldSounds, (std::set{audio::MicrophoneSound::Blow, audio::MicrophoneSound::Noise}));

  release("microphone_blow");
  EXPECT_EQ(m_controller.heldSounds, std::set{audio::MicrophoneSound::Noise});

  release("microphone_noise");
  EXPECT_TRUE(m_controller.heldSounds.empty());
}

TEST_F(ShortcutActionsTest, FrameAdvanceGoesToTheEmulator) {
  press("frame_advance");
  EXPECT_EQ(m_controller.framesAdvanced, 1);
}

TEST_F(ShortcutActionsTest, ReleaseIsIgnoredByEverythingButHolds) {
  release("save_state");
  release("pause");

  EXPECT_TRUE(m_controller.written.empty());
  EXPECT_FALSE(m_controller.isPaused);
}

TEST_F(ShortcutActionsTest, EveryShippedActionActuallyDoesSomething) {
  auto &registry = input::ShortcutRegistry::instance();
  ASSERT_TRUE(registry.loadFromFile(FL_SHORTCUTS_FILE));
  ASSERT_FALSE(registry.listActions().empty());

  for (const auto &action : registry.listActions()) {
    if (action.disabled || action.id == input::TOGGLE_HOTKEYS_ID) {
      continue;
    }

    FakeController controller;
    m_actions.setController(nullptr);
    m_actions.setController(&controller);
    const auto quickMenus = m_quickMenus;
    const auto rewindMenus = m_rewindMenus;
    const auto fullscreens = m_fullscreens;

    press(action.id);

    const bool touchedEmulator = controller.multiplier != 1.0f || controller.isPaused ||
                                 controller.framesAdvanced > 0 || !controller.written.empty() ||
                                 !controller.loaded.empty() || controller.exits > 0 || !controller.heldSounds.empty();
    const bool touchedUi = m_quickMenus != quickMenus || m_rewindMenus != rewindMenus || m_fullscreens != fullscreens;
    const bool touchedLifecycle = m_resets > 0;
    const bool movedSlotCursor = action.id == "state_slot_next" || action.id == "state_slot_prev";
    m_resets = 0;

    EXPECT_TRUE(touchedEmulator || touchedUi || touchedLifecycle || movedSlotCursor)
        << "data/shortcuts.json declares '" << action.id
        << "' but ShortcutActions does nothing with it, so binding it would "
           "silently do nothing";
  }
}

} // namespace firelight::emulation
