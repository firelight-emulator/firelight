#include "focus_navigator.hpp"

#include "candidate_collector.hpp"
#include "gui/focus_info.hpp"

#include <QDateTime>
#include <QQuickWindow>
#include <algorithm>
#include <spdlog/spdlog.h>

namespace firelight::gui {

namespace {
qint64 repeatIntervalFor(const QQuickItem *item) {
  for (const auto *at = item; at != nullptr; at = at->parentItem()) {
    if (const auto *info = FocusInfo::find(at); info != nullptr && !qIsNaN(info->getRepeatInterval())) {
      return static_cast<qint64>(info->getRepeatInterval());
    }
  }

  return RepeatGovernor::INTERVAL_MS;
}

FocusInfo::Edge edgeFor(const Direction direction) {
  switch (direction) {
  case Direction::Up:
    return FocusInfo::Up;
  case Direction::Down:
    return FocusInfo::Down;
  case Direction::Left:
    return FocusInfo::Left;
  case Direction::Right:
    return FocusInfo::Right;
  }

  return FocusInfo::NoEdges;
}

Direction opposite(const Direction direction) {
  switch (direction) {
  case Direction::Up:
    return Direction::Down;
  case Direction::Down:
    return Direction::Up;
  case Direction::Left:
    return Direction::Right;
  case Direction::Right:
    return Direction::Left;
  }

  return direction;
}

bool holds(const QQuickItem *outer, const QQuickItem *inner) { return outer == inner || outer->isAncestorOf(inner); }

QQuickItem *declaredEntry(const FocusCandidate &target, QQuickItem *from, const Direction direction) {
  const auto *container = target.container;

  if (container == nullptr) {
    for (const auto *at = target.item; at != nullptr; at = at->parentItem()) {
      if (const auto *info = FocusInfo::find(at);
          info != nullptr && info->getMode() == FocusInfo::Stop && info->getEntryFor(direction) != nullptr) {
        container = at;
        break;
      }
    }
  }

  if (container == nullptr || holds(container, from)) {
    return nullptr;
  }

  const auto *info = FocusInfo::find(container);
  auto *entry = info != nullptr ? info->getEntryFor(direction) : nullptr;

  if (entry == nullptr || !entry->isVisible() || !entry->isEnabled()) {
    return nullptr;
  }

  return entry;
}

QQuickItem *rootOf(QQuickItem *item) {
  if (item->window() != nullptr) {
    return item->window()->contentItem();
  }

  auto *top = item;

  while (top->parentItem() != nullptr) {
    top = top->parentItem();
  }

  return top;
}
} // namespace

bool RepeatGovernor::allows(const Direction direction, const bool isAutoRepeat, const qint64 nowMs,
                            const qint64 intervalMs) {
  const auto isSustained = isAutoRepeat && m_hasMoved && direction == m_lastDirection;

  if (isSustained && nowMs - m_lastMoveMs < intervalMs) {
    return false;
  }

  m_lastDirection = direction;
  m_lastMoveMs = nowMs;
  m_hasMoved = true;

  return true;
}

void RepeatGovernor::reset() { m_hasMoved = false; }

FocusNavigator::FocusNavigator(QObject *parent) : QObject(parent) {
  m_arbiter.setLander([this](QQuickItem *to) { land(nullptr, to, Direction::Down); });
  m_arbiter.setParker([this](QQuickItem *at) { settle(at); });
}

std::pair<Direction, bool> FocusNavigator::directionFor(const int key) {
  switch (key) {
  case Qt::Key_Up:
    return {Direction::Up, true};
  case Qt::Key_Down:
    return {Direction::Down, true};
  case Qt::Key_Left:
    return {Direction::Left, true};
  case Qt::Key_Right:
    return {Direction::Right, true};
  default:
    return {Direction::Down, false};
  }
}

bool FocusNavigator::isHeldBack(const QQuickItem *from, QQuickItem *to, const Direction direction, const bool isAutoRepeat) {
  if (!isAutoRepeat || from == nullptr || to == nullptr) {
    return false;
  }

  const auto edge = edgeFor(direction);

  for (const auto *item = from; item != nullptr; item = item->parentItem()) {
    if (const auto *info = FocusInfo::find(item);
        info != nullptr && (info->getHoldEdges() & edge) && !holds(item, to)) {
      return true;
    }
  }

  return false;
}

int FocusNavigator::enterContainer(const QRectF &origin, const Direction direction, QQuickItem *leaving,
                                   const std::vector<FocusCandidate> &candidates) {
  std::vector<QQuickItem *> containers;
  std::vector<QRectF> bounds;

  for (const auto &candidate : candidates) {
    if (candidate.container == nullptr || candidate.container == leaving ||
        std::find(containers.begin(), containers.end(), candidate.container) != containers.end()) {
      continue;
    }

    containers.push_back(candidate.container);
    bounds.push_back(CandidateCollector::rectFor(candidate.container));
  }

  const auto entered = SpatialResolver::pick(origin, direction, bounds);

  if (entered == SpatialResolver::NONE) {
    return SpatialResolver::NONE;
  }

  std::vector<QRectF> inside;
  std::vector<int> indexes;

  for (size_t i = 0; i < candidates.size(); ++i) {
    if (candidates[i].container == containers[entered]) {
      inside.push_back(candidates[i].rect);
      indexes.push_back(static_cast<int>(i));
    }
  }

  const auto row = SpatialResolver::pickNearestLane(origin, direction, inside);

  return row == SpatialResolver::NONE ? SpatialResolver::NONE : indexes[row];
}

bool FocusNavigator::settle(QQuickItem *item) {
  if (m_settling || item == nullptr) {
    return false;
  }

  if (const auto *window = item->window(); window == nullptr || item == window->contentItem()) {
    return false;
  }

  if (CandidateCollector::candidateFor(item) != nullptr) {
    return false;
  }

  const auto candidates = CandidateCollector::collect(item);

  if (candidates.empty()) {
    return false;
  }

  spdlog::debug("[focus] settle: {}({}) -> {}({})", item->metaObject()->className(), item->objectName().toStdString(),
                candidates.front().item->metaObject()->className(),
                candidates.front().item->objectName().toStdString());

  m_settling = true;
  land(nullptr, candidates.front().item, Direction::Down);
  m_settling = false;

  return true;
}

void FocusNavigator::forgetWayBack() {
  m_steppedFrom = nullptr;
  m_steppedTo = nullptr;
}

QQuickItem *FocusNavigator::wayBack(QQuickItem *origin, const Direction direction, const bool isAutoRepeat) const {
  if (isAutoRepeat || m_steppedFrom.isNull() || m_steppedTo != origin || direction != opposite(m_steppedDirection)) {
    return nullptr;
  }

  if (!m_steppedFrom->isVisible() || !m_steppedFrom->isEnabled()) {
    return nullptr;
  }

  return m_steppedFrom;
}

void FocusNavigator::land(QQuickItem *from, QQuickItem *to, const Direction direction) {
  ++m_landingDepth;
  to->forceActiveFocus(Qt::OtherFocusReason);
  --m_landingDepth;

  const auto *window = to->window();

  if (window != nullptr) {
    settle(window->activeFocusItem());
  }

  auto *landed = window != nullptr ? CandidateCollector::candidateFor(window->activeFocusItem()) : nullptr;

  m_steppedFrom = from;
  m_steppedTo = landed != nullptr ? landed : to;
  m_steppedDirection = direction;
}

void FocusNavigator::watch(const QQuickItem *item) {
  auto *window = item->window();

  if (window == nullptr || window == m_window) {
    return;
  }

  if (!m_window.isNull()) {
    disconnect(m_window, &QQuickWindow::activeFocusItemChanged, this, nullptr);
  }

  m_window = window;

  connect(window, &QQuickWindow::activeFocusItemChanged, this, [this] {
    if (m_landingDepth == 0) {
      forgetWayBack();
    }

    m_arbiter.request(m_window);
  });
}

int FocusNavigator::move(QQuickItem *origin, const int key, const bool isAutoRepeat) {
  const auto [direction, isDirectional] = directionFor(key);

  if (!isDirectional || origin == nullptr) {
    return NoTarget;
  }

  auto *from = CandidateCollector::candidateFor(origin);

  if (from == nullptr) {
    return settle(origin) ? Moved : NoTarget;
  }

  watch(from);

  if (!m_governor.allows(direction, isAutoRepeat, QDateTime::currentMSecsSinceEpoch(), repeatIntervalFor(from))) {
    return Moved;
  }

  if (auto *back = wayBack(from, direction, isAutoRepeat); back != nullptr) {
    land(from, back, direction);
    return Moved;
  }

  auto *to = resolveTarget(from, direction, isAutoRepeat, false);

  if (to == nullptr) {
    // Nothing wholly on display lies that way so pick a partially visible one
    to = resolveTarget(from, direction, isAutoRepeat, true);
  }

  if (to == nullptr) {
    return NoTarget;
  }

  land(from, to, direction);

  return Moved;
}

QQuickItem *FocusNavigator::resolveTarget(QQuickItem *from, const Direction direction, const bool isAutoRepeat,
                                          const bool admitStraddling) const {
  const auto candidates =
      CandidateCollector::collect(CandidateCollector::scopeFor(from, rootOf(from)), admitStraddling);

  std::vector<QRectF> rects;
  rects.reserve(candidates.size());

  for (const auto &candidate : candidates) {
    rects.push_back(candidate.rect);
  }

  const auto fromRect = CandidateCollector::rectFor(from);
  auto picked = SpatialResolver::pick(fromRect, direction, rects);

  if (picked == SpatialResolver::NONE) {
    picked = enterContainer(fromRect, direction, CandidateCollector::containerFor(from), candidates);
  }

  if (picked == SpatialResolver::NONE) {
    return nullptr;
  }

  auto *to = candidates[picked].item;

  if (auto *entry = declaredEntry(candidates[picked], from, direction); entry != nullptr) {
    to = entry;
  }

  return isHeldBack(from, to, direction, isAutoRepeat) ? nullptr : to;
}

} // namespace firelight::gui
