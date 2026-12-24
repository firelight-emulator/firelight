import QtQuick
import QtQuick.Controls
import Firelight 1.0

// TODO
// Old popups declare no focus surface, so the focus arbiter would take focus back out of them as soon as they open,
// and its parker would move focus off a menu onto its first item. While focus is in an old popup, the overlay becomes
// a surface above the window's content and the gameplay page, and a focus target, so the parker leaves focus where the
// popup put it. New popups are surfaces of their own and keep their rules
Item {
    id: root

    readonly property Item overlay: Overlay.overlay

    readonly property bool _isFocusInOldPopup: {
        for (let item = root.Window.activeFocusItem; item; item = item.parent) {
            if (item === root.overlay) {
                return true;
            }

            const info = root.FLFocus.find(item);

            if (info && info.surface) {
                return false;
            }
        }

        return false;
    }

    function _declare() {
        if (!root.overlay) {
            return;
        }

        root.overlay.focusPolicy = Qt.binding(() => root._isFocusInOldPopup ? Qt.TabFocus : Qt.NoFocus);
        root.overlay.FLFocus.layer = 20;
        root.overlay.FLFocus.surfaceActive = Qt.binding(() => root._isFocusInOldPopup);
        root.overlay.FLFocus.surface = true;
    }

    onOverlayChanged: root._declare()
    Component.onCompleted: root._declare()
}
