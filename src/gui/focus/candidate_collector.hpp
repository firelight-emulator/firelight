#pragma once

#include <QQuickItem>
#include <QRectF>
#include <vector>

namespace firelight::gui {

struct FocusCandidate {
  QQuickItem *item = nullptr;
  QRectF rect;
  QQuickItem *container = nullptr;
};

class CandidateCollector {
public:
  static std::vector<FocusCandidate> collect(QQuickItem *root, bool admitStraddling = false);

  /// The nearest ancestor that declares itself a barrier, or fallback when none does
  static QQuickItem *scopeFor(QQuickItem *origin, QQuickItem *fallback);

  static QRectF rectFor(QQuickItem *item);

  static QQuickItem *containerFor(QQuickItem *item);

  static QQuickItem *candidateFor(QQuickItem *item);
};

} // namespace firelight::gui
