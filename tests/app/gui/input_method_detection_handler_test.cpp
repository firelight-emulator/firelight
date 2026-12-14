#include "gui/eventhandlers/input_method_detection_handler.hpp"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QObject>
#include <gtest/gtest.h>

namespace firelight::gui {

namespace {
void sendKey(QObject &target, const QEvent::Type type, const bool autoRepeat) {
  QKeyEvent event(type, Qt::Key_Down, Qt::NoModifier, QString(), autoRepeat);
  QCoreApplication::sendEvent(&target, &event);
}

void sendMouseMove(QObject &target) {
  QMouseEvent event(QEvent::MouseMove, QPointF(), QPointF(), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&target, &event);
}

struct RecordingObject : QObject {
  int keyPresses = 0;

  bool event(QEvent *incoming) override {
    if (incoming->type() == QEvent::KeyPress) {
      keyPresses++;
    }

    return QObject::event(incoming);
  }
};

struct Filtered {
  RecordingObject window;
  InputMethodDetectionHandler handler;

  Filtered() { window.installEventFilter(&handler); }
};
} // namespace

TEST(InputMethodDetectionHandlerTest, StartsNotRepeating) {
  const Filtered filtered;
  EXPECT_FALSE(filtered.handler.isKeyRepeating());
}

TEST(InputMethodDetectionHandlerTest, AFreshPressIsNotRepeating) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, false);

  EXPECT_FALSE(filtered.handler.isKeyRepeating());
}

TEST(InputMethodDetectionHandlerTest, ARepeatedPressIsRepeating) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, false);
  sendKey(filtered.window, QEvent::KeyPress, true);

  EXPECT_TRUE(filtered.handler.isKeyRepeating());
}

TEST(InputMethodDetectionHandlerTest, ReleasingTheHoldStopsRepeating) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, true);
  ASSERT_TRUE(filtered.handler.isKeyRepeating());

  sendKey(filtered.window, QEvent::KeyRelease, false);

  EXPECT_FALSE(filtered.handler.isKeyRepeating());
}

// TODO
// A held key delivers its own releases between repeats; those are not the end
TEST(InputMethodDetectionHandlerTest, ARepeatedReleaseDoesNotEndTheHold) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, true);
  sendKey(filtered.window, QEvent::KeyRelease, true);

  EXPECT_TRUE(filtered.handler.isKeyRepeating());
}

TEST(InputMethodDetectionHandlerTest, AFreshPressAfterAHoldIsNotRepeating) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, true);
  sendKey(filtered.window, QEvent::KeyPress, false);

  EXPECT_FALSE(filtered.handler.isKeyRepeating());
}

TEST(InputMethodDetectionHandlerTest, RepeatingChangesAreAnnouncedOnce) {
  Filtered filtered;
  auto changes = 0;
  QObject::connect(&filtered.handler, &InputMethodDetectionHandler::keyRepeatingChanged, [&changes] { changes++; });

  sendKey(filtered.window, QEvent::KeyPress, true);
  sendKey(filtered.window, QEvent::KeyPress, true);

  EXPECT_EQ(changes, 1);
}

TEST(InputMethodDetectionHandlerTest, KeyInputStillClearsUsingMouse) {
  Filtered filtered;
  sendMouseMove(filtered.window);
  ASSERT_TRUE(filtered.handler.usingMouse());

  sendKey(filtered.window, QEvent::KeyPress, true);

  EXPECT_FALSE(filtered.handler.usingMouse());
}

TEST(InputMethodDetectionHandlerTest, KeysStillReachTheirTarget) {
  Filtered filtered;
  sendKey(filtered.window, QEvent::KeyPress, false);
  sendKey(filtered.window, QEvent::KeyPress, true);

  EXPECT_EQ(filtered.window.keyPresses, 2);
}

} // namespace firelight::gui
