#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <gtest/gtest.h>

namespace firelight::gui {

namespace {
class KeySpy : public QObject {
public:
  KeySpy(QString name, QStringList *log, const bool consume = false)
      : m_name(std::move(name)), m_log(log), m_consume(consume) {}

protected:
  bool eventFilter(QObject *watched, QEvent *event) override {
    if (event->type() == QEvent::KeyPress) {
      m_log->append(m_name);

      if (m_consume) {
        event->accept();
        return true;
      }
    }

    return QObject::eventFilter(watched, event);
  }

private:
  QString m_name;
  QStringList *m_log;
  bool m_consume;
};

QQuickItem *item(QQuickItem *parent, const Qt::FocusPolicy policy = Qt::NoFocus) {
  auto *created = new QQuickItem(parent);
  created->setSize(QSizeF(40.0, 40.0));
  created->setFocusPolicy(policy);

  return created;
}

void press(QQuickWindow *window, const int key) {
  QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
  QCoreApplication::sendEvent(window, &event);
}
} // namespace

TEST(RootKeyFilterTest, FocusReachesAnItemInAWindowThatWasNeverShown) {
  QQuickWindow window;
  auto *leaf = item(window.contentItem(), Qt::StrongFocus);
  leaf->forceActiveFocus();

  EXPECT_EQ(window.activeFocusItem(), leaf);
}

TEST(RootKeyFilterTest, AKeyTheFocusedItemDeclinedReachesTheRootItem) {
  QQuickWindow window;
  auto *branch = item(window.contentItem());
  auto *leaf = item(branch, Qt::StrongFocus);
  leaf->forceActiveFocus();

  QStringList log;
  KeySpy rootSpy("root", &log);
  KeySpy branchSpy("branch", &log);
  KeySpy leafSpy("leaf", &log);

  window.contentItem()->installEventFilter(&rootSpy);
  branch->installEventFilter(&branchSpy);
  leaf->installEventFilter(&leafSpy);

  press(&window, Qt::Key_Down);

  EXPECT_EQ(log, QStringList({"leaf", "branch", "root"}));
}

TEST(RootKeyFilterTest, AKeyFromASeparateBranchAlsoReachesTheRootItem) {
  QQuickWindow window;
  item(window.contentItem());
  auto *overlay = item(window.contentItem());
  auto *inside = item(overlay, Qt::StrongFocus);
  inside->forceActiveFocus();

  QStringList log;
  KeySpy rootSpy("root", &log);
  window.contentItem()->installEventFilter(&rootSpy);

  press(&window, Qt::Key_Down);

  EXPECT_EQ(log, QStringList({"root"}));
}

TEST(RootKeyFilterTest, SomethingBelowThatTakesTheKeyKeepsItFromTheRootItem) {
  QQuickWindow window;
  auto *branch = item(window.contentItem());
  auto *leaf = item(branch, Qt::StrongFocus);
  leaf->forceActiveFocus();

  QStringList log;
  KeySpy rootSpy("root", &log);
  KeySpy branchSpy("branch", &log, true);

  window.contentItem()->installEventFilter(&rootSpy);
  branch->installEventFilter(&branchSpy);

  press(&window, Qt::Key_Down);

  EXPECT_EQ(log, QStringList({"branch"}));
}

} // namespace firelight::gui
