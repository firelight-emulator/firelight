#pragma once

#include <QEvent>
#include <QTimer>

namespace firelight::gui {

class WindowResizeHandler final : public QObject {
  Q_OBJECT

  QTimer *resizeTimer;

signals:
  void windowResizeStarted();
  void windowResizeFinished();

public:
  WindowResizeHandler();

protected:
  bool eventFilter(QObject *obj, QEvent *event) override;
};

} // namespace firelight::gui
