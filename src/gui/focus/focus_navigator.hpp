#pragma once

#include "candidate_collector.hpp"
#include "focus_arbiter.hpp"
#include "spatial_resolver.hpp"

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <utility>

namespace firelight::gui {

class RepeatGovernor {
public:
  static constexpr qint64 INTERVAL_MS = 60;

  bool allows(Direction direction, bool isAutoRepeat, qint64 nowMs, qint64 intervalMs = INTERVAL_MS);

  void reset();

private:
  Direction m_lastDirection = Direction::Down;
  qint64 m_lastMoveMs = 0;
  bool m_hasMoved = false;
};

/// Answers directional presses that no container claimed, by looking at what is on screen
class FocusNavigator : public QObject {
  Q_OBJECT

public:
  enum MoveResult {
    NoTarget,
    Moved,
    Deferred /// Reserved for a move that scrolls before it lands
  };
  Q_ENUM(MoveResult)

  explicit FocusNavigator(QObject *parent = nullptr);

  /// Public for tests
  [[nodiscard]] FocusArbiter &getArbiter() { return m_arbiter; }

  /// Returns a MoveResult. A key that isn't a direction does nothing
  Q_INVOKABLE int move(QQuickItem *origin, int key, bool isAutoRepeat);

  static std::pair<Direction, bool> directionFor(int key);

  /// Whether a held direction is not allowed to leave the container it started in
  static bool isHeldBack(const QQuickItem *from, QQuickItem *to, Direction direction, bool isAutoRepeat);

  /// public for tests
  bool settleFor(QQuickItem *item) { return settle(item); }

  void forgetWayBack();

  /// Watches the window item sits in: every focus change that is not a landing of our own drops the way
  /// back, and every one asks the arbiter for a pass, which is what lands a cursor parked somewhere it
  /// cannot sit
  Q_INVOKABLE void watch(const QQuickItem *item);

private:
  static int enterContainer(const QRectF &origin, Direction direction, QQuickItem *leaving,
                            const std::vector<FocusCandidate> &candidates);

  /// `admitStraddling` widens the search to what a clipping ancestor only partly shows, which is what a press
  /// with nowhere else to go falls back on
  [[nodiscard]] QQuickItem *resolveTarget(QQuickItem *from, Direction direction, bool isAutoRepeat,
                                          bool admitStraddling) const;

  /// Where the reverse of the last move would return to, or null when this press is not that reverse.
  /// Geometry alone can't answer "back where I came from": a small button entering a tall tile leaves from
  /// the tile's middle, and the button nearest that middle is not the one it started on
  [[nodiscard]] QQuickItem *wayBack(QQuickItem *origin, Direction direction, bool isAutoRepeat) const;

  /// Also records the step, so the opposite press can undo it
  void land(QQuickItem *from, QQuickItem *to, Direction direction);

  /// Moves the cursor to the first thing inside item when item can't hold it, and returns whether it moved.
  /// Opening a popup or loading a page leaves focus on a scope or a layout, where no cursor is drawn and a
  /// press has nowhere to go from
  bool settle(QQuickItem *item);

  /// Set while settle() is landing, so the focus change it causes is not taken for another parked cursor to
  /// correct
  bool m_settling = false;

  RepeatGovernor m_governor;
  QPointer<QQuickItem> m_steppedFrom;
  QPointer<QQuickItem> m_steppedTo;
  Direction m_steppedDirection = Direction::Down;
  QPointer<QQuickWindow> m_window;

  int m_landingDepth = 0;
  FocusArbiter m_arbiter;
};

} // namespace firelight::gui
