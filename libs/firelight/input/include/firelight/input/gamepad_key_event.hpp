#pragma once

#include <QEvent>
#include <QKeyEvent>

namespace firelight::input {

class GamepadKeyEvent : public QKeyEvent {
public:
  GamepadKeyEvent(const Type type, const int key, const bool isAutoRepeat)
      : QKeyEvent(type, key, Qt::NoModifier, QString(), isAutoRepeat) {}

  static bool isFromGamepad(const QEvent *event) { return dynamic_cast<const GamepadKeyEvent *>(event) != nullptr; }
};

} // namespace firelight::input
