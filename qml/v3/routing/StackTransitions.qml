import QtQuick
import QtQuick.Controls
import Firelight 1.0

QtObject {
    id: root

    required property StackView view

    property bool blinksCursor: true

    // Built once per preset and kept: a StackView reads its transition properties when an operation
    // starts, so the object has to outlive the animation it is running
    property var _enter: ({})
    property var _exit: ({})
    property bool _blinked: false

    function apply(name: string, item: Item): int {
        if (item !== null) {
            item.x = 0;
            item.y = 0;
            item.scale = 1;
            item.opacity = 1;
        }

        if (!PageTransitions.has(name)) {
            return StackView.Immediate;
        }

        if (root._enter[name] === undefined) {
            root._enter[name] = PageTransitions.createEnter(name, root.view);
            root._exit[name] = PageTransitions.createExit(name, root.view);
        }

        root.view.replaceEnter = root._enter[name];
        root.view.replaceExit = root._exit[name];

        return StackView.ReplaceTransition;
    }

    property Connections _busy: Connections {
        target: root.view

        function onBusyChanged() {
            if (root.view.busy) {
                root._blinked = root.blinksCursor;

                if (root._blinked) {
                    FocusCursor.startBlink();
                }

                return;
            }

            if (root._blinked) {
                root._blinked = false;
                FocusCursor.endBlink();
            }
        }
    }
}
