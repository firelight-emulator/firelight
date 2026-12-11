import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import Firelight 1.0

Pane {
    id: root

    // property alias controllerProfileId: gamepadProfile.profileId
    required property var playerNumber
    required property var profileId

    padding: 16
    background: Item {}
    contentItem: FocusScope {

        GamepadStatus {
            id: gamepadStatus
            playerNumber: root.playerNumber
        }

        GamepadProfile {
            id: profile
            profileId: root.profileId
        }

        ButtonGroup {
            id: menuButtonGroup
            exclusive: true
        }

        Pane {
            id: menuPane
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 300

            // background: Rectangle {
            //     color: ColorPalette.neutral800
            // }
            background: Item {}

            contentItem: ColumnLayout {
                ListView {
                     id: platformList
                     spacing: 0
                     Layout.fillHeight: true
                     Layout.fillWidth: true
                     // Layout.maximumWidth: 300
                     // Layout.preferredWidth: 300
                     // Layout.minimumWidth: 200
                     // Layout.fillHeight: true
                     // Layout.alignment: Qt.AlignRight
                     focus: true
                     clip: true

                     KeyNavigation.right: theStack

                     Keys.onBackPressed: {
                         root.StackView.view.popCurrentItem(StackView.PopTransition)
                     }

                     Keys.onEscapePressed: {
                         root.StackView.view.popCurrentItem(StackView.PopTransition)
                     }

                     currentIndex: 0

                     // onCurrentItemChanged: {
                     //     gamepadProfile.currentPlatformId = platformList.currentItem.model.platform_id
                     // }

                     model: platform_model
                     delegate: FirelightMenuItem {
                         required property var model
                         required property var index
                         // focus: true

                        ButtonGroup.group: menuButtonGroup

                         labelText: model.display_name
                         labelIcon: model.icon_name
                         property bool showGlobalCursor: true
                         // labelIcon: "\ue40a"
                         height: 54
                         width: ListView.view.width

                         // checked: ListView.isCurrentItem

                         onToggled: {
                             if (checked) {
                                 ListView.view.currentIndex = index
                                 theStack.replaceCurrentItem(mappingView, {platformId: model.platform_id, profileId: gamepadStatus.profileId, platformMetadataModel: model, gamepad: gamepadStatus, isKeyboard: profile.isKeyboardProfile}, StackView.Immediate)
                             }
                         }
                     }
                 }
             }
        }

        Rectangle {
            id: verticalBar
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            // anchors.leftMargin: 8
            width: 1
            anchors.left: menuPane.right
            color: ColorPalette.neutral600
        }

        StackView {
            id: theStack

            anchors.left: verticalBar.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.leftMargin: 16

            initialItem: mappingView
        }

        Component {
            id: mappingView

            ControllerInputMappingView {
            }
        }


    }
}