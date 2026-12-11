#include <firelight/event_dispatcher.hpp>
#include <firelight/input/gamepad_key_event.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/keyboard_input_handler.hpp>

#include <QCoreApplication>
#include <QKeyEvent>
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
}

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

  QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
  QKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
  deliver(handler, press);
  deliver(handler, release);

  ASSERT_EQ(recorder.getEvents().size(), 2);
  EXPECT_EQ(recorder.getEvents().at(0).key, Qt::Key_Return);
  EXPECT_TRUE(recorder.getEvents().at(0).pressed);
  EXPECT_FALSE(recorder.getEvents().at(1).pressed);
}

}
