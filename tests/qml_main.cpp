// src_qmltest_qquicktest.cpp
#include "gui/focus/focus_navigator.hpp"
#include "gui/focus_info.hpp"

#include <QApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QtQuickTest>

class Setup : public QObject {
  Q_OBJECT

public:
  Setup() {}

public slots:

  void applicationAvailable() { QQuickStyle::setStyle("Basic"); }

  void qmlEngineAvailable(QQmlEngine *engine) {
    qmlRegisterType<firelight::gui::FocusAction>("Firelight", 1, 0, "FLAction");
    qmlRegisterType<firelight::gui::FocusInfo>("Firelight", 1, 0, "FLFocus");
    qmlRegisterSingletonInstance("Firelight", 1, 0, "FocusNavigator", new firelight::gui::FocusNavigator(engine));
  }

  void cleanupTestCase() {}
};

QUICK_TEST_MAIN_WITH_SETUP(Firelight, Setup)

#include "qml_main.moc"
