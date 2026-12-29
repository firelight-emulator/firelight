import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Firelight 1.0

FirelightDialog {
    id: root

    required property GamepadStatus gamepad
    required property var shortcut
    required property string shortcutName
    required property bool isKeyboard
    required property ShortcutsModel shortcutsModel

    showButtons: false
    closePolicy: Popup.NoAutoClose

    signal mappingAdded(var shortcut, var modifiers, var input)

    property var heldInputs: []

    function inputChanged(input, activated) {
        if (activated) {
            timer.stop()
            if (!root.heldInputs.includes(input)) {
                root.heldInputs = root.heldInputs.concat([input])
            }
            return
        }

        // The combo is read on release, since a held button could still be a modifier for the next one
        if (!root.heldInputs.includes(input)) {
            return
        }

        const candidates = root.shortcutsModel.modifierCandidates()
        const trigger = root.heldInputs[root.heldInputs.length - 1]
        const modifiers = root.heldInputs.slice(0, -1).filter(held => candidates.includes(held))

        root.heldInputs = []
        root.mappingAdded(root.shortcut, modifiers, trigger)
        root.accept()
    }

    onAboutToShow: {
        InputService.setShortcutsSuspended(true)
        frameAnimation.reset()
        heldInputs = []
    }

    onOpened: function () {
        timer.start()
    }

    onClosed: function () {
        timer.stop()
        InputService.setShortcutsSuspended(false)
    }

    Component.onDestruction: InputService.setShortcutsSuspended(false)

    Connections {
        target: gamepad
        enabled: root.visible && !root.isKeyboard
        function onInputChanged(input, activated) {
            root.inputChanged(input, activated)
        }
        function onIsConnectedChanged() {
            if (!gamepad.connected) {
                root.reject()
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 12

        focus: true

        function handleKey(event, pressed) {
            if (event.key === Qt.Key_Escape) {
                event.accepted = true
                if (pressed) {
                    root.reject()
                }

                return
            }

            if (!root.visible || !root.isKeyboard) {
                return
            }

            event.accepted = true
            if (event.isAutoRepeat) {
                return
            }

            const key = root.shortcutsModel.keyFromNative(event.nativeScanCode, event.nativeVirtualKey)
            if (key !== -1) {
                root.inputChanged(key, pressed)
            }
        }

        Keys.onPressed: event => handleKey(event, true)
        Keys.onReleased: event => handleKey(event, false)

        Text {
            text: {
                if (!root.isKeyboard) {
                    return "Press a button, or hold others first to make a combo like Select + X. Let go to assign it to:"
                } else {
                    return "Press a key while holding Shift, Control, or Alt (optional). Let go to assign it to:"
                }
            }
            wrapMode: Text.WordWrap
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: parent.width * 5 / 6

            color: "white"
            font.family: Constants.regularFontFamily
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 18
        }

        Text {
            text: root.shortcutName
            wrapMode: Text.WordWrap
            Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
            color: ColorPalette.neutral200
            font.pixelSize: 20
            font.weight: Font.Bold
            font.family: Constants.regularFontFamily
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        Timer {
            id: timer
            interval: 4000
            running: false
            repeat: false
            onTriggered: {
                root.reject()
            }
        }

        FrameAnimation {
            id: frameAnimation
            running: timer.running
        }

        Rectangle {
            id: theBar
            property var widthThing: parent.width * ((timer.interval - frameAnimation.elapsedTime * 1000) / timer.interval)
            Layout.preferredWidth: widthThing
            Layout.topMargin: 8
            Layout.preferredHeight: 10
            color: "green"
        }
    }
}
