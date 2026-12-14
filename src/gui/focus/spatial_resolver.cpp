#include "spatial_resolver.hpp"

#include <algorithm>
#include <cmath>

namespace firelight::gui {

namespace {
// Slack on the direction test, so pixel rounding never decides whether something counts as being ahead
constexpr qreal EDGE_EPSILON = 1.0;

// How much being poorly lined up costs, as a fraction of the narrower of the two, and how much the remaining
// centre offset costs on top
constexpr qreal MISALIGN_WEIGHT = 0.5;
constexpr qreal CENTER_WEIGHT = 0.25;

// Rewrites a rectangle so that "the pressed direction" is always downward, letting one comparison work for
// all four directions
QRectF orient(const QRectF &rect, const Direction direction) {
  switch (direction) {
  case Direction::Down:
    return rect;
  case Direction::Up:
    return {rect.x(), -rect.bottom(), rect.width(), rect.height()};
  case Direction::Right:
    return {rect.y(), rect.x(), rect.height(), rect.width()};
  case Direction::Left:
    return {rect.y(), -rect.right(), rect.height(), rect.width()};
  }

  return rect;
}

bool isAhead(const QRectF &origin, const QRectF &candidate) {
  return candidate.center().y() > origin.center().y() + EDGE_EPSILON &&
         (candidate.bottom() > origin.bottom() + EDGE_EPSILON || candidate.top() > origin.top() + EDGE_EPSILON);
}

} // namespace

int SpatialResolver::pick(const QRectF &origin, const Direction direction, const std::vector<QRectF> &candidates) {
  const auto from = orient(origin, direction);

  auto bestIndex = NONE;
  auto bestScore = 0.0;

  for (size_t i = 0; i < candidates.size(); ++i) {
    const auto to = orient(candidates[i], direction);

    if (to.isEmpty() || from.isEmpty()) {
      continue;
    }

    const auto shared = std::max(0.0, std::min(from.right(), to.right()) - std::max(from.left(), to.left()));
    const auto narrower = std::max(1.0, std::min(from.width(), to.width()));
    const auto alignment = std::min(1.0, shared / narrower);

    if (alignment <= 0.0 || !isAhead(from, to)) {
      continue;
    }

    const auto gap = std::max(0.0, to.top() - from.bottom());
    const auto score = gap + MISALIGN_WEIGHT * (1.0 - alignment) * narrower +
                       CENTER_WEIGHT * std::abs(to.center().x() - from.center().x());

    if (bestIndex == NONE || score < bestScore) {
      bestIndex = static_cast<int>(i);
      bestScore = score;
    }
  }

  return bestIndex;
}

int SpatialResolver::pickNearestLane(const QRectF &origin, const Direction direction,
                                     const std::vector<QRectF> &candidates) {
  const auto from = orient(origin, direction);

  auto bestIndex = NONE;
  auto bestLane = 0.0;
  auto bestGap = 0.0;

  for (size_t i = 0; i < candidates.size(); ++i) {
    const auto to = orient(candidates[i], direction);

    if (to.isEmpty() || from.isEmpty() || !isAhead(from, to)) {
      continue;
    }

    const auto lane = std::max(0.0, std::max(from.left(), to.left()) - std::min(from.right(), to.right()));
    const auto gap = std::max(0.0, to.top() - from.bottom());

    if (bestIndex == NONE || lane < bestLane - EDGE_EPSILON || (lane < bestLane + EDGE_EPSILON && gap < bestGap)) {
      bestIndex = static_cast<int>(i);
      bestLane = lane;
      bestGap = gap;
    }
  }

  return bestIndex;
}

} // namespace firelight::gui
