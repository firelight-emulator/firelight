#pragma once

#include <QRectF>
#include <vector>

namespace firelight::gui {

enum class Direction { Up, Down, Left, Right };

class SpatialResolver {
public:
  static constexpr int NONE = -1;


  /// Returns the index of the first reachable rect in candidates from origin in direction
  static int pick(const QRectF &origin, Direction direction, const std::vector<QRectF> &candidates);

  /// For entering a scrollable container, picks the closest item since one might not be directly there
  static int pickNearestLane(const QRectF &origin, Direction direction, const std::vector<QRectF> &candidates);
};

} // namespace firelight::gui
