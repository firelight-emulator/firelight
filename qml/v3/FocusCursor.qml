pragma Singleton
import QtQuick

QtObject {
    id: root

    readonly property Item highlight: _highlight
    property Item _highlight: null

    readonly property bool blinking: _highlight !== null && _highlight.blinking

    function isOn(item: Item): bool {
        return item !== null && item.activeFocus && !InputMethodManager.usingMouse && !root.blinking;
    }

    function register(instance: Item) {
        root._highlight = instance;
    }

    function bump(key: int): bool {
        if (root._highlight === null) {
            return false;
        }

        if (key === Qt.Key_Up) {
            return root._highlight.bumpUp();
        } else if (key === Qt.Key_Down) {
            return root._highlight.bumpDown();
        } else if (key === Qt.Key_Left) {
            return root._highlight.bumpLeft();
        } else if (key === Qt.Key_Right) {
            return root._highlight.bumpRight();
        }

        return false;
    }

    function alignNextToTop(itemTop: real) {
        if (root._highlight !== null) {
            root._highlight.alignNextToTop(itemTop);
        }
    }

    function startBlink() {
        if (root._highlight !== null) {
            root._highlight.startBlink();
        }
    }

    function endBlink() {
        if (root._highlight !== null) {
            root._highlight.endBlink();
        }
    }
}
