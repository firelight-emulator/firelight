import QtQuick
import QtQuick.Controls
import Firelight 1.0

FocusScope {
    id: root

    FLFocus.actions: [
        FLAction {
            keys: [Qt.Key_Back, Qt.Key_Escape]
            label: qsTr("Back")
            enabled: stack.depth > 1
            hidden: true
            onTriggered: stack.popCurrentItem(StackView.PopTransition)
        }
    ]

    StackView {
        id: stack

        anchors.fill: parent
        focus: true

        initialItem: ControllersPage {}

        pushEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 200
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                property: "scale"
                from: 1.03
                to: 1
                duration: 200
                easing.type: Easing.InOutQuad
            }
        }
        pushExit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 200
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: 0.97
                duration: 200
                easing.type: Easing.InOutQuad
            }
        }
        popEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 200
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                property: "scale"
                from: 0.97
                to: 1
                duration: 200
                easing.type: Easing.InOutQuad
            }
        }
        popExit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 200
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: 1.03
                duration: 200
                easing.type: Easing.InOutQuad
            }
        }
    }
}
