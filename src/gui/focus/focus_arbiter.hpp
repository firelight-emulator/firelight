#pragma once

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <functional>

namespace firelight::gui {

class FocusInfo;

class FocusSurfaces : public QObject {
  Q_OBJECT

public:
  static FocusSurfaces &instance();

  void add(FocusInfo *info);

  void remove(FocusInfo *info);

  [[nodiscard]] const QList<FocusInfo *> &getAll() const { return m_surfaces; }

signals:
  void changed();

private:
  QList<FocusInfo *> m_surfaces;
};


/// Keeps a window's focus inside the surface that owns it
class FocusArbiter : public QObject {
  Q_OBJECT

public:
  using Landing = std::function<void(QQuickItem *)>;

  explicit FocusArbiter(QObject *parent = nullptr);

  ~FocusArbiter() override;

  void setLander(Landing lander);

  /// How a cursor that has come to rest on something it cannot sit on is settled
  void setParker(Landing parker);

  [[nodiscard]] FocusInfo *getOwnerInfo(const QQuickWindow *window) const;

  [[nodiscard]] QQuickItem *getOwner(QQuickWindow *window) const;

  /// Asks for one pass over window once the current event has finished. Repeated asks before then collapse
  /// into that one pass
  void request(QQuickWindow *window);

  /// Records that surface's entry moved, so the next pass over its window lands on that entry if the
  /// surface owns focus and focus is not already inside it, and asks for that pass
  void requestForEntry(FocusInfo *surface);

  /// public for tests
  void enforceNow(QQuickWindow *window);

  /// Whether focus on item satisfies owner without a landing: inside the entry, or a real target inside the
  /// owner and outside its exclusive regions
  static bool isAllowed(const FocusInfo *owner, QQuickItem *item);

  /// The surface's entry, or the surface item itself when it has none
  static QQuickItem *getEntryOf(const FocusInfo *surface);

  static QQuickItem *getItemOf(const FocusInfo *surface);

signals:
  void ownerChanged(QQuickWindow *window);

private:
  struct Watch {
    QPointer<QQuickItem> lastOwner;
    QPointer<QQuickItem> owner;
    QPointer<QQuickItem> entry;
    QPointer<QQuickItem> focused;
    QList<QMetaObject::Connection> connections;
  };

  void adoptSurfaces();

  void observeSurface(FocusInfo *info);

  /// Re-points what one window watches, and listens to the visibility of each
  void follow(QQuickWindow *window, Watch &watch, QQuickItem *owner, QQuickItem *entry, QQuickItem *focused);

  static QQuickWindow *getWindowOf(const FocusInfo *surface);

  Landing m_lander;
  Landing m_parker;
  QHash<FocusInfo *, quint64> m_activation;
  QSet<FocusInfo *> m_observed;
  quint64 m_activationCounter = 0;
  QSet<QQuickWindow *> m_pending;
  QHash<QQuickWindow *, QSet<FocusInfo *>> m_entryMoved;
  QHash<QQuickWindow *, Watch> m_watches;
  bool m_isEnforcing = false;
};

} // namespace firelight::gui
