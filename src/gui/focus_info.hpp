// TODO: NEEDS REVIEW
#pragma once

#include "focus/focus_arbiter.hpp"
#include "focus/spatial_resolver.hpp"
#include "focus_action.hpp"

#include <QColor>
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QQmlListProperty>
#include <QQuickItem>
#include <QVariant>
#include <QtNumeric>
#include <qqmlintegration.h>

namespace firelight::gui {

/**
 * Focus metadata attached to anything the global cursor can land on.
 *
 * It is an attached property rather than a base class because the things that need it share no
 * common ancestor below QObject: controls, plain items, focus scopes and popups all carry it the
 * same way.
 */
class FocusInfo : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool showCursor READ showsCursor WRITE setShowCursor NOTIFY showCursorChanged)
  Q_PROPERTY(bool showWhenUsingMouse READ showsWhenUsingMouse WRITE setShowWhenUsingMouse NOTIFY showWhenUsingMouseChanged)
  Q_PROPERTY(QQuickItem *proxy READ getProxy WRITE setProxy NOTIFY proxyChanged)
  Q_PROPERTY(qreal spacing READ getSpacing WRITE setSpacing NOTIFY spacingChanged)
  Q_PROPERTY(qreal repeatInterval READ getRepeatInterval WRITE setRepeatInterval NOTIFY repeatIntervalChanged)
  Q_PROPERTY(qreal radius READ getRadius WRITE setRadius NOTIFY radiusChanged)
  Q_PROPERTY(qreal topLeftRadius READ getTopLeftRadius WRITE setTopLeftRadius NOTIFY topLeftRadiusChanged)
  Q_PROPERTY(qreal topRightRadius READ getTopRightRadius WRITE setTopRightRadius NOTIFY topRightRadiusChanged)
  Q_PROPERTY(qreal bottomLeftRadius READ getBottomLeftRadius WRITE setBottomLeftRadius NOTIFY bottomLeftRadiusChanged)
  Q_PROPERTY(
      qreal bottomRightRadius READ getBottomRightRadius WRITE setBottomRightRadius NOTIFY bottomRightRadiusChanged)
  Q_PROPERTY(QColor fill READ getFill WRITE setFill NOTIFY fillChanged)
  Q_PROPERTY(QObject *focusSound READ getFocusSound WRITE setFocusSound NOTIFY focusSoundChanged)
  Q_PROPERTY(QQmlListProperty<firelight::gui::FocusAction> actions READ getActions)
  Q_PROPERTY(Mode mode READ getMode WRITE setMode NOTIFY modeChanged)
  Q_PROPERTY(bool barrier READ isBarrier WRITE setBarrier NOTIFY barrierChanged)
  Q_PROPERTY(bool container READ isContainer WRITE setContainer NOTIFY containerChanged)
  Q_PROPERTY(Edges holdEdges READ getHoldEdges WRITE setHoldEdges NOTIFY holdEdgesChanged)
  Q_PROPERTY(bool surface READ isSurface WRITE setSurface NOTIFY surfaceChanged)
  Q_PROPERTY(bool surfaceActive READ isSurfaceActive WRITE setSurfaceActive NOTIFY surfaceActiveChanged)
  Q_PROPERTY(QQuickItem *entry READ getEntry WRITE setEntry NOTIFY entryChanged)
  Q_PROPERTY(QQuickItem *enterFromBelow READ getEnterFromBelow WRITE setEnterFromBelow NOTIFY enterFromBelowChanged)
  Q_PROPERTY(QQuickItem *enterFromAbove READ getEnterFromAbove WRITE setEnterFromAbove NOTIFY enterFromAboveChanged)
  Q_PROPERTY(QQuickItem *enterFromLeft READ getEnterFromLeft WRITE setEnterFromLeft NOTIFY enterFromLeftChanged)
  Q_PROPERTY(QQuickItem *enterFromRight READ getEnterFromRight WRITE setEnterFromRight NOTIFY enterFromRightChanged)
  Q_PROPERTY(QQmlListProperty<QQuickItem> exclusive READ getExclusive)
  Q_PROPERTY(int layer READ getLayer WRITE setLayer NOTIFY layerChanged)
  QML_ELEMENT
  QML_ATTACHED(FocusInfo)

public:
  /**
   * How directional navigation treats the attached item
   */
  enum Mode {
    /** An ordinary focus stop */
    Normal,
    /** Not a target, and nothing inside it is either */
    Skip,
    /** Not a target itself; offer what is inside it instead */
    Group,
    // TODO
    /** One target; once it is a focus scope holding the cursor, offer what is inside it instead */
    Stop
  };
  Q_ENUM(Mode)

  /**
   * Directions in which a held press will not leave the attached item
   */
  enum Edge {
    NoEdges = 0x0,
    Up = 0x1,
    Down = 0x2,
    Left = 0x4,
    Right = 0x8,
    Vertical = Up | Down,
    Horizontal = Left | Right,
    AllEdges = Vertical | Horizontal
  };
  Q_DECLARE_FLAGS(Edges, Edge)
  Q_FLAG(Edges)

  /**
   * Creates the metadata for one object, owned by that object
   */
  static FocusInfo *qmlAttachedProperties(QObject *object) { return new FocusInfo(object); }

  explicit FocusInfo(QObject *parent = nullptr) : QObject(parent) {}

  ~FocusInfo() override {
    if (m_surface) {
      FocusSurfaces::instance().remove(this);
    }
  }

  /**
   * The metadata an object already carries, without creating any. Null means the object never
   * declared any, which is how a half-migrated tree stays distinguishable
   */
  Q_INVOKABLE static FocusInfo *find(QObject *object) {
    if (object == nullptr) {
      return nullptr;
    }

    return qobject_cast<FocusInfo *>(qmlAttachedPropertiesObject<FocusInfo>(object, false));
  }

  /**
   * Every action a press on item could reach: its own first, then each ancestor's, stopping at a
   * barrier because navigation cannot leave one.
   *
   * A key appears once per set of modifiers, so a key and the same key under Shift are both listed.
   * The nearest declaration wins, which is the one a press would actually run. A disabled action is
   * listed only where nothing enabled answers the same press, so it reads as the press being off
   * rather than the press being absent
   */
  Q_INVOKABLE static QList<FocusAction *> collectActions(QQuickItem *item) {
    QList<FocusAction *> actions;
    QList<QPair<int, int>> claimedKeys;
    QList<QPair<int, int>> answeredKeys;

    for (auto *current = item; current != nullptr; current = current->parentItem()) {
      auto *info = find(current);

      if (info == nullptr) {
        continue;
      }

      for (const auto *action : info->m_actions) {
        if (action == nullptr || !action->isEnabled()) {
          continue;
        }

        for (const auto key : action->getKeys()) {
          answeredKeys.append({key, action->getModifiers()});
        }
      }

      if (info->boundsNavigation()) {
        break;
      }
    }

    for (auto *current = item; current != nullptr; current = current->parentItem()) {
      auto *info = find(current);

      if (info == nullptr) {
        continue;
      }

      for (auto *action : info->m_actions) {
        if (action == nullptr) {
          continue;
        }

        const auto keys = action->getKeys();
        const auto modifiers = action->getModifiers();
        auto isClaimed = false;

        for (const auto key : keys) {
          if (claimedKeys.contains({key, modifiers})) {
            isClaimed = true;
            break;
          }
        }

        if (isClaimed) {
          continue;
        }

        if (!action->isEnabled()) {
          auto isAnswered = false;

          for (const auto key : keys) {
            if (answeredKeys.contains({key, modifiers})) {
              isAnswered = true;
              break;
            }
          }

          if (isAnswered) {
            continue;
          }
        }

        for (const auto key : keys) {
          claimedKeys.append({key, modifiers});
        }

        actions.append(action);
      }

      if (info->boundsNavigation()) {
        break;
      }
    }

    return actions;
  }

  /**
   * The same actions folded so one label appears once however many ways it is bound, in the order
   * the labels were first reached.
   *
   * @return Entries shaped {label, bindings: [{key, modifiers, text}]}, where text is the binding
   * written the way the platform writes it
   */
  Q_INVOKABLE static QVariantList collectActionGroups(QQuickItem *item) {
    QVariantList groups;
    QHash<QString, int> indexByLabel;

    for (const auto *action : collectActions(item)) {
      const auto label = action->getLabel();

      if (label.isEmpty()) {
        continue;
      }

      if (!indexByLabel.contains(label)) {
        indexByLabel.insert(label, static_cast<int>(groups.size()));
        groups.append(QVariantMap{{"label", label}, {"bindings", QVariantList{}}, {"enabled", false}});
      }

      const auto at = indexByLabel.value(label);
      auto group = groups.at(at).toMap();
      auto bindings = group.value("bindings").toList();
      const auto modifiers = action->getModifiers();

      if (action->isEnabled()) {
        group["enabled"] = true;
      }

      if (action->isHidden()) {
        group["hidden"] = true;
      }

      for (const auto key : action->getKeys()) {
        const QKeyCombination combination(static_cast<Qt::KeyboardModifiers>(modifiers), static_cast<Qt::Key>(key));
        bindings.append(QVariantMap{{"key", key},
                                    {"modifiers", modifiers},
                                    {"text", QKeySequence(combination).toString(QKeySequence::NativeText)},
                                    {"enabled", action->isEnabled()},
                                    {"hidden", action->isHidden()}});
      }

      group["bindings"] = bindings;
      groups[at] = group;
    }

    return groups;
  }

  /**
   * @return Whether the global cursor draws on the attached item
   */
  [[nodiscard]] bool showsCursor() const { return m_showCursor; }

  /**
   * @return Whether the global cursor draws on the attached item even when a mouse is in use
   */
  [[nodiscard]] bool showsWhenUsingMouse() const { return m_showWhenUsingMouse; }

  /**
   * @return The item whose shape the cursor should take instead, or null to use the attached item
   */
  [[nodiscard]] QQuickItem *getProxy() const { return m_proxy; }

  /**
   * @return The gap between the item and the cursor, or NaN when unset
   */
  [[nodiscard]] qreal getSpacing() const { return m_spacing; }

  /**
   * @return How long a held direction waits between moves inside this item, or NaN when unset
   */
  [[nodiscard]] qreal getRepeatInterval() const { return m_repeatInterval; }

  /**
   * @return The corner radius the cursor should take, or NaN when unset
   */
  [[nodiscard]] qreal getRadius() const { return m_radius; }

  /**
   * @return The radius that corner of the cursor should take, or NaN to follow `radius`
   */
  [[nodiscard]] qreal getTopLeftRadius() const { return m_topLeftRadius; }

  /**
   * @return The radius that corner of the cursor should take, or NaN to follow `radius`
   */
  [[nodiscard]] qreal getTopRightRadius() const { return m_topRightRadius; }

  /**
   * @return The radius that corner of the cursor should take, or NaN to follow `radius`
   */
  [[nodiscard]] qreal getBottomLeftRadius() const { return m_bottomLeftRadius; }

  /**
   * @return The radius that corner of the cursor should take, or NaN to follow `radius`
   */
  [[nodiscard]] qreal getBottomRightRadius() const { return m_bottomRightRadius; }

  /**
   * @return What to paint between the item and the cursor, or transparent for nothing
   */
  [[nodiscard]] QColor getFill() const { return m_fill; }

  /**
   * @return The sound to play when the cursor arrives, or null for none
   */
  [[nodiscard]] QObject *getFocusSound() const { return m_focusSound; }

  [[nodiscard]] Mode getMode() const { return m_mode; }

  /**
   * @return Whether navigation may not cross out of the attached item
   */
  [[nodiscard]] bool isBarrier() const { return m_barrier; }

  // TODO
  /**
   * @return Whether navigation and action lookup stop at the attached item: a declared barrier, or
   *         a surface, which bounds what is inside it by being one
   */
  [[nodiscard]] bool boundsNavigation() const { return m_barrier || m_surface; }

  /**
   * @return Whether the attached item answers for its children when a press asks what it can reach
   */
  [[nodiscard]] bool isContainer() const { return m_container; }

  [[nodiscard]] Edges getHoldEdges() const { return m_holdEdges; }

  /**
   * @return Whether the attached item's subtree is a surface the arbiter may give focus to
   */
  [[nodiscard]] bool isSurface() const { return m_surface; }

  /**
   * @return Whether the surface may own focus right now
   */
  [[nodiscard]] bool isSurfaceActive() const { return m_surfaceActive; }

  /**
   * @return Where focus lands when the surface takes ownership, or null for the attached item itself
   */
  [[nodiscard]] QQuickItem *getEntry() const { return m_entry; }

  // TODO
  /**
   * @return Where a press coming up from below the attached item lands, or null for the plain entry
   */
  [[nodiscard]] QQuickItem *getEnterFromBelow() const { return m_enterFromBelow; }

  // TODO
  /**
   * @return Where a press coming down from above the attached item lands, or null for the plain entry
   */
  [[nodiscard]] QQuickItem *getEnterFromAbove() const { return m_enterFromAbove; }

  // TODO
  /**
   * @return Where a press coming in from the left of the attached item lands, or null for the plain entry
   */
  [[nodiscard]] QQuickItem *getEnterFromLeft() const { return m_enterFromLeft; }

  // TODO
  /**
   * @return Where a press coming in from the right of the attached item lands, or null for the plain entry
   */
  [[nodiscard]] QQuickItem *getEnterFromRight() const { return m_enterFromRight; }

  // TODO
  /**
   * @return Where a press moving in `direction` lands when it enters the attached item: the entry
   *         declared for the side it comes from, else the plain entry, else null
   */
  [[nodiscard]] QQuickItem *getEntryFor(const Direction direction) const {
    QQuickItem *declared = nullptr;

    switch (direction) {
    case Direction::Up:
      declared = m_enterFromBelow;
      break;
    case Direction::Down:
      declared = m_enterFromAbove;
      break;
    case Direction::Left:
      declared = m_enterFromRight;
      break;
    case Direction::Right:
      declared = m_enterFromLeft;
      break;
    }

    return declared != nullptr ? declared : m_entry.data();
  }

  /**
   * @return Which surface wins over another that is active at the same time
   */
  [[nodiscard]] int getLayer() const { return m_layer; }

  /**
   * The regions of the surface in which only the entry may hold focus
   */
  [[nodiscard]] QQmlListProperty<QQuickItem> getExclusive() {
    return {this,
            this,
            &FocusInfo::appendExclusive,
            &FocusInfo::countExclusive,
            &FocusInfo::exclusiveAt,
            &FocusInfo::clearExclusive};
  }

  /**
   * @return The same regions, for callers on this side
   */
  [[nodiscard]] QList<QQuickItem *> getExclusiveItems() const {
    QList<QQuickItem *> items;

    for (const auto &region : m_exclusive) {
      if (!region.isNull()) {
        items.append(region);
      }
    }

    return items;
  }

  /**
   * The actions the attached item offers, in the order they were declared
   */
  [[nodiscard]] QQmlListProperty<FocusAction> getActions() {
    return {
        this, this, &FocusInfo::appendAction, &FocusInfo::countActions, &FocusInfo::actionAt, &FocusInfo::clearActions};
  }

  /**
   * @return The first enabled action answering to key pressed with modifiers held, or null when none does
   */
  Q_INVOKABLE FocusAction *getActionFor(const int key, const int modifiers = Qt::NoModifier) const {
    for (auto *action : m_actions) {
      if (action != nullptr && action->handles(key, modifiers)) {
        return action;
      }
    }

    return nullptr;
  }

  /**
   * The action a press on item would run: the nearest declaration answering to key with modifiers,
   * looking outward from item and stopping at a barrier the way collectActions does
   *
   * @return The action, or null when nothing on the way out answers
   */
  Q_INVOKABLE static FocusAction *findActionFor(QQuickItem *item, const int key, const int modifiers = Qt::NoModifier) {
    for (auto *current = item; current != nullptr; current = current->parentItem()) {
      auto *info = find(current);

      if (info == nullptr) {
        continue;
      }

      if (auto *action = info->getActionFor(key, modifiers); action != nullptr) {
        return action;
      }

      if (info->boundsNavigation()) {
        return nullptr;
      }
    }

    return nullptr;
  }

  /**
   * Runs whatever answers a press on focused, looking outward from it and then at the attached
   * item's own actions, and falls back to pressing the focused item.
   *
   * @return Whether anything answered, so the caller knows whether to accept the event
   */
  Q_INVOKABLE bool dispatch(QQuickItem *focused, const int key, const int modifiers = Qt::NoModifier,
                            const bool isAutoRepeat = false) const {
    if (focused == nullptr) {
      return false;
    }

    if (runAction(findActionFor(focused, key, modifiers), isAutoRepeat)) {
      return true;
    }

    // TODO
    // The attached item's own actions, which is what a container declaring Back answers with
    if (runAction(getActionFor(key, modifiers), isAutoRepeat)) {
      return true;
    }

    // TODO
    // Nothing presses the focused item on a held key: only an action opts into repeating
    if (isAutoRepeat) {
      return false;
    }

    // TODO
    // An item offering actions of its own has already had its say, so nothing presses it by default
    if (const auto *info = find(focused); info != nullptr && info->getActionCount() > 0) {
      return false;
    }

    // TODO
    // Modifiers are ignored here on purpose: a modified press nothing declared still presses the
    // thing, the way a modified click does
    if (key != Qt::Key_Select && key != Qt::Key_Return && key != Qt::Key_Enter) {
      return false;
    }

    return QMetaObject::invokeMethod(focused, "click");
  }

  /**
   * @return How many actions the attached item offers
   */
  [[nodiscard]] Q_INVOKABLE int getActionCount() const { return static_cast<int>(m_actions.size()); }

  /**
   * @return The action at index, or null when out of range
   */
  [[nodiscard]] Q_INVOKABLE FocusAction *getAction(const int index) const {
    if (index < 0 || index >= m_actions.size()) {
      return nullptr;
    }

    return m_actions.at(index);
  }

  void setShowCursor(const bool showCursor) {
    if (m_showCursor != showCursor) {
      m_showCursor = showCursor;
      emit showCursorChanged();
    }
  }

  void setShowWhenUsingMouse(const bool show) {
    if (m_showWhenUsingMouse != show) {
      m_showWhenUsingMouse = show;
      emit showWhenUsingMouseChanged();
    }
  }

  void setProxy(QQuickItem *proxy) {
    if (m_proxy != proxy) {
      m_proxy = proxy;
      emit proxyChanged();
    }
  }

  void setSpacing(const qreal spacing) {
    if (!qFuzzyCompare(m_spacing, spacing)) {
      m_spacing = spacing;
      emit spacingChanged();
    }
  }

  void setRepeatInterval(const qreal repeatInterval) {
    if (!qFuzzyCompare(m_repeatInterval, repeatInterval)) {
      m_repeatInterval = repeatInterval;
      emit repeatIntervalChanged();
    }
  }

  void setRadius(const qreal radius) {
    if (!qFuzzyCompare(m_radius, radius)) {
      m_radius = radius;
      emit radiusChanged();
    }
  }

  void setTopLeftRadius(const qreal radius) {
    if (!qFuzzyCompare(m_topLeftRadius, radius)) {
      m_topLeftRadius = radius;
      emit topLeftRadiusChanged();
    }
  }

  void setTopRightRadius(const qreal radius) {
    if (!qFuzzyCompare(m_topRightRadius, radius)) {
      m_topRightRadius = radius;
      emit topRightRadiusChanged();
    }
  }

  void setBottomLeftRadius(const qreal radius) {
    if (!qFuzzyCompare(m_bottomLeftRadius, radius)) {
      m_bottomLeftRadius = radius;
      emit bottomLeftRadiusChanged();
    }
  }

  void setBottomRightRadius(const qreal radius) {
    if (!qFuzzyCompare(m_bottomRightRadius, radius)) {
      m_bottomRightRadius = radius;
      emit bottomRightRadiusChanged();
    }
  }

  void setFill(const QColor &fill) {
    if (m_fill != fill) {
      m_fill = fill;
      emit fillChanged();
    }
  }

  void setFocusSound(QObject *focusSound) {
    if (m_focusSound != focusSound) {
      m_focusSound = focusSound;
      emit focusSoundChanged();
    }
  }

  void setMode(const Mode mode) {
    if (m_mode != mode) {
      m_mode = mode;
      emit modeChanged();
    }
  }

  void setBarrier(const bool barrier) {
    if (m_barrier != barrier) {
      m_barrier = barrier;
      emit barrierChanged();
    }
  }

  void setContainer(const bool container) {
    if (m_container != container) {
      m_container = container;
      emit containerChanged();
    }
  }

  void setHoldEdges(const Edges holdEdges) {
    if (m_holdEdges != holdEdges) {
      m_holdEdges = holdEdges;
      emit holdEdgesChanged();
    }
  }

  void setSurface(const bool surface) {
    if (m_surface == surface) {
      return;
    }

    m_surface = surface;

    if (surface) {
      FocusSurfaces::instance().add(this);
    } else {
      FocusSurfaces::instance().remove(this);
    }

    emit surfaceChanged();
  }

  void setSurfaceActive(const bool surfaceActive) {
    if (m_surfaceActive != surfaceActive) {
      m_surfaceActive = surfaceActive;
      emit surfaceActiveChanged();
    }
  }

  void setEntry(QQuickItem *entry) {
    if (m_entry != entry) {
      m_entry = entry;
      emit entryChanged();
    }
  }

  void setEnterFromBelow(QQuickItem *entry) {
    if (m_enterFromBelow != entry) {
      m_enterFromBelow = entry;
      emit enterFromBelowChanged();
    }
  }

  void setEnterFromAbove(QQuickItem *entry) {
    if (m_enterFromAbove != entry) {
      m_enterFromAbove = entry;
      emit enterFromAboveChanged();
    }
  }

  void setEnterFromLeft(QQuickItem *entry) {
    if (m_enterFromLeft != entry) {
      m_enterFromLeft = entry;
      emit enterFromLeftChanged();
    }
  }

  void setEnterFromRight(QQuickItem *entry) {
    if (m_enterFromRight != entry) {
      m_enterFromRight = entry;
      emit enterFromRightChanged();
    }
  }

  void setLayer(const int layer) {
    if (m_layer != layer) {
      m_layer = layer;
      emit layerChanged();
    }
  }

signals:
  void showCursorChanged();

  void showWhenUsingMouseChanged();

  void proxyChanged();

  void spacingChanged();

  void repeatIntervalChanged();

  void radiusChanged();

  void topLeftRadiusChanged();

  void topRightRadiusChanged();

  void bottomLeftRadiusChanged();

  void bottomRightRadiusChanged();

  void fillChanged();

  void focusSoundChanged();

  void modeChanged();

  void barrierChanged();

  void containerChanged();

  void holdEdgesChanged();

  void surfaceChanged();

  void surfaceActiveChanged();

  void entryChanged();

  void enterFromBelowChanged();

  void enterFromAboveChanged();

  void enterFromLeftChanged();

  void enterFromRightChanged();

  void exclusiveChanged();

  void layerChanged();

private:
  // TODO
  // Sounds an action and fires it, reporting that it ran so each lookup above reads as one line
  /**
   * @return Whether an action answered the press, which is not whether it ran: a held key an action
   *         did not opt into repeating still counts as answered, so nothing further acts on it
   */
  static bool runAction(FocusAction *action, const bool isAutoRepeat) {
    if (action == nullptr) {
      return false;
    }

    action->triggerForPress(isAutoRepeat);
    return true;
  }

  static void appendAction(QQmlListProperty<FocusAction> *list, FocusAction *action) {
    static_cast<FocusInfo *>(list->data)->m_actions.append(action);
  }

  static qsizetype countActions(QQmlListProperty<FocusAction> *list) {
    return static_cast<FocusInfo *>(list->data)->m_actions.size();
  }

  static FocusAction *actionAt(QQmlListProperty<FocusAction> *list, const qsizetype index) {
    return static_cast<FocusInfo *>(list->data)->m_actions.at(index);
  }

  static void clearActions(QQmlListProperty<FocusAction> *list) {
    static_cast<FocusInfo *>(list->data)->m_actions.clear();
  }

  static void appendExclusive(QQmlListProperty<QQuickItem> *list, QQuickItem *region) {
    auto *info = static_cast<FocusInfo *>(list->data);
    info->m_exclusive.append(region);
    emit info->exclusiveChanged();
  }

  static qsizetype countExclusive(QQmlListProperty<QQuickItem> *list) {
    return static_cast<FocusInfo *>(list->data)->m_exclusive.size();
  }

  static QQuickItem *exclusiveAt(QQmlListProperty<QQuickItem> *list, const qsizetype index) {
    return static_cast<FocusInfo *>(list->data)->m_exclusive.at(index);
  }

  static void clearExclusive(QQmlListProperty<QQuickItem> *list) {
    auto *info = static_cast<FocusInfo *>(list->data);
    info->m_exclusive.clear();
    emit info->exclusiveChanged();
  }

  bool m_showCursor = false;
  bool m_showWhenUsingMouse = false;
  QQuickItem *m_proxy = nullptr;
  qreal m_spacing = qQNaN();
  qreal m_repeatInterval = qQNaN();
  qreal m_radius = qQNaN();
  qreal m_topLeftRadius = qQNaN();
  qreal m_topRightRadius = qQNaN();
  qreal m_bottomLeftRadius = qQNaN();
  qreal m_bottomRightRadius = qQNaN();
  QColor m_fill = Qt::transparent;
  QObject *m_focusSound = nullptr;
  QList<FocusAction *> m_actions;
  Mode m_mode = Normal;
  bool m_barrier = false;
  bool m_container = false;
  Edges m_holdEdges = NoEdges;
  bool m_surface = false;
  bool m_surfaceActive = true;
  QPointer<QQuickItem> m_entry;
  QPointer<QQuickItem> m_enterFromBelow;
  QPointer<QQuickItem> m_enterFromAbove;
  QPointer<QQuickItem> m_enterFromLeft;
  QPointer<QQuickItem> m_enterFromRight;
  QList<QPointer<QQuickItem>> m_exclusive;
  int m_layer = 0;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(FocusInfo::Edges)

} // namespace firelight::gui
