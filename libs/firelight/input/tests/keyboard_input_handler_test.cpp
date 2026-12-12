#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_key_event.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/key_table.hpp>
#include <firelight/input/keyboard_input_handler.hpp>

#include <QCoreApplication>
#include <QKeyEvent>
#include <algorithm>
#include <gtest/gtest.h>
#include <vector>

namespace firelight::input {

namespace {
class Recorder {
public:
  Recorder() {
    m_connection = EventDispatcher::instance().subscribe<KeyboardKeyEvent>(
        [this](const KeyboardKeyEvent &event) { m_events.push_back(event); });
  }

  [[nodiscard]] const std::vector<KeyboardKeyEvent> &getEvents() const { return m_events; }

private:
  ScopedConnection m_connection;
  std::vector<KeyboardKeyEvent> m_events;
};

void deliver(KeyboardInputHandler &handler, QEvent &event) {
  QObject target;
  target.installEventFilter(&handler);
  QCoreApplication::sendEvent(&target, &event);
}

/// A key event as this platform's Qt would send it for a physical key
QKeyEvent typed(const QEvent::Type type, const Key key, const int qtKey, const bool autoRepeat = false) {
  const auto table = keyTable();
  const auto row = std::ranges::find(table, key, &KeyRow::key);
#if defined(_WIN32)
  const quint32 scanCode = row->windowsScanCode, virtualKey = 0;
#elif defined(__APPLE__)
  const quint32 scanCode = 1, virtualKey = row->macVirtualKey;
#else
  const quint32 scanCode = row->linuxEvdev + 8, virtualKey = 0;
#endif
  return {type, qtKey, Qt::NoModifier, scanCode, virtualKey, 0, QString(), autoRepeat};
}

void deliver(KeyboardInputHandler &handler, QEvent &&event) { deliver(handler, event); }
} // namespace

TEST(GamepadKeyEventTest, TellsItselfApartFromATypedKey) {
  const GamepadKeyEvent synthesized(QEvent::KeyPress, Qt::Key_Return, false);
  const QKeyEvent typed(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);

  EXPECT_TRUE(GamepadKeyEvent::isFromGamepad(&synthesized));
  EXPECT_FALSE(GamepadKeyEvent::isFromGamepad(&typed));
}

TEST(GamepadKeyEventTest, HoldsNoModifiers) {
  const GamepadKeyEvent synthesized(QEvent::KeyPress, Qt::Key_Return, false);

  EXPECT_EQ(synthesized.modifiers(), Qt::NoModifier);
}

TEST(KeyboardInputHandlerTest, IgnoresAKeySynthesizedFromAController) {
  KeyboardInputHandler handler;
  const Recorder recorder;

  GamepadKeyEvent press(QEvent::KeyPress, Qt::Key_Return, false);
  GamepadKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, false);
  deliver(handler, press);
  deliver(handler, release);

  EXPECT_TRUE(recorder.getEvents().empty());
}

TEST(KeyboardInputHandlerTest, PublishesATypedKey) {
  KeyboardInputHandler handler;
  const Recorder recorder;

  deliver(handler, typed(QEvent::KeyPress, Key::Return, Qt::Key_Return));
  deliver(handler, typed(QEvent::KeyRelease, Key::Return, Qt::Key_Return));

  ASSERT_EQ(recorder.getEvents().size(), 2);
  EXPECT_EQ(recorder.getEvents().at(0).key, Key::Return);
  EXPECT_TRUE(recorder.getEvents().at(0).pressed);
  EXPECT_EQ(recorder.getEvents().at(1).key, Key::Return);
  EXPECT_FALSE(recorder.getEvents().at(1).pressed);
}

TEST(KeyboardInputHandlerTest, AReleaseMatchesItsPressWhenShiftChangesTheCharacter) {
  KeyboardInputHandler handler;
  const Recorder recorder;

  deliver(handler, typed(QEvent::KeyPress, Key::Digit1, Qt::Key_1));
  deliver(handler, typed(QEvent::KeyRelease, Key::Digit1, Qt::Key_Exclam));

  ASSERT_EQ(recorder.getEvents().size(), 2);
  EXPECT_EQ(recorder.getEvents().at(1).key, Key::Digit1);
  EXPECT_FALSE(recorder.getEvents().at(1).pressed);
}

TEST(KeyboardInputHandlerTest, AutoRepeatIsNotANewPress) {
  KeyboardInputHandler handler;
  const Recorder recorder;

  deliver(handler, typed(QEvent::KeyPress, Key::Z, Qt::Key_Z));
  deliver(handler, typed(QEvent::KeyPress, Key::Z, Qt::Key_Z, true));

  EXPECT_EQ(recorder.getEvents().size(), 1u);
}

TEST(KeyboardInputHandlerTest, LosingTheWindowReleasesHeldKeys) {
  KeyboardInputHandler handler;
  const Recorder recorder;
  deliver(handler, typed(QEvent::KeyPress, Key::Z, Qt::Key_Z));
  deliver(handler, typed(QEvent::KeyPress, Key::X, Qt::Key_X));

  deliver(handler, QEvent(QEvent::WindowDeactivate));

  ASSERT_EQ(recorder.getEvents().size(), 4u);
  EXPECT_FALSE(recorder.getEvents().at(2).pressed);
  EXPECT_FALSE(recorder.getEvents().at(3).pressed);
}

TEST(KeyboardInputHandlerTest, AKeyWithNoNativeCodeIsIgnored) {
#if defined(__APPLE__)
  GTEST_SKIP() << "macOS key code 0 is the A key";
#endif
  KeyboardInputHandler handler;
  const Recorder recorder;

  QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
  deliver(handler, press);

  EXPECT_TRUE(recorder.getEvents().empty());
}

}
