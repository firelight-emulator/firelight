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
                FirelightMenuItem {
                    labelText: "Shortcuts"
                    property bool showGlobalCursor: true
                    Layout.preferredHeight: 50
                    Layout.fillWidth: true
                    focus: true
                    checked: true

                    ButtonGroup.group: menuButtonGroup

                    onToggled: {
                        if (checked) {
                            theStack.replaceCurrentItem(shortcutsList, {}, StackView.Immediate)
                        }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ColorPalette.neutral600
                }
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

            initialItem: shortcutsList
        }

        Component {
            id: mappingView

            ControllerInputMappingView {
            }
        }

        Component {
            id: shortcutsList
            ListView {
                id: shortcutsListView

                function assign(shortcutId, name) {
                    shortcutDialog.shortcut = shortcutId
                    shortcutDialog.shortcutName = name
                    shortcutDialog.open()
                }

                ShortcutInputPromptDialog {
                    id: shortcutDialog
                    shortcutName: ""
                    shortcut: ""
                    gamepad: gamepadStatus
                    isKeyboard: profile.isKeyboardProfile
                    shortcutsModel: shortcutsListView.model

                    onMappingAdded: function(shortcut, modifiers, input) {
                        shortcutsListView.model.clearBindings(shortcut)
                        shortcutsListView.model.addBinding(shortcut, modifiers, input)
                    }
                }

                header: Text {
                    text: "Shortcuts"
                    color: "white"
                    font.pixelSize: 20
                    font.family: Constants.regularFontFamily
                    font.weight: Font.DemiBold
                    verticalAlignment: Text.AlignVCenter
                    padding: 16
                }

                clip: true
                model: ShortcutsModel {
                    profileId: root.profileId
                }

                delegate: Button {
                    id: myDelegate
                    required property var model
                    required property var index
                    property bool showGlobalCursor: true
                    height: 60
                    width: ListView.view.width
                    hoverEnabled: true
                    background: Rectangle {
                        color: ColorPalette.neutral300
                        radius: 8
                        border.color: ColorPalette.neutral500
                        opacity: parent.hovered || (!InputMethodManager.usingMouse && parent.activeFocus) ? 0.14 : 0

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 64
                                easing.type: Easing.InOutQuad
                            }
                        }
                    }

                    ContextMenu.menu: RightClickMenu {
                        RightClickMenuItem {
                            text: "Assign"
                            onTriggered: shortcutsListView.assign(myDelegate.model.shortcutId, myDelegate.model.name)
                        }

                        RightClickMenuItem {
                            text: "Reset to default"
                            enabled: myDelegate.model.isModified
                            onTriggered: shortcutsListView.model.resetToDefault(myDelegate.model.shortcutId)
                        }

                        RightClickMenuItem {
                            text: "Clear mapping"
                            enabled: myDelegate.model.hasBinding
                            onTriggered: shortcutsListView.model.clearBindings(myDelegate.model.shortcutId)
                        }
                    }

                    onClicked: function() {
                        ListView.view.currentIndex = index
                    }

                    onDoubleClicked: function() {
                        shortcutsListView.assign(model.shortcutId, model.name)
                    }

                    contentItem: RowLayout {
                        spacing: 12
                        Item {
                            Layout.fillHeight: true
                            Layout.preferredWidth: 16
                        }

                        Text {
                            Layout.preferredWidth: 240
                            Layout.maximumWidth: 240
                            Layout.alignment: Qt.AlignLeft
                            Layout.fillHeight: true
                            text: myDelegate.model.name
                            color: "white"
                            font.pixelSize: 15
                            font.family: Constants.regularFontFamily
                            font.weight: Font.DemiBold
                            verticalAlignment: Text.AlignVCenter
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignLeft
                            Layout.fillHeight: true
                            text: myDelegate.model.bindingsLabel
                            color: myDelegate.model.hasBinding ? "white" : ColorPalette.neutral400
                            font.pixelSize: 15
                            font.family: Constants.regularFontFamily
                            font.weight: myDelegate.model.hasBinding ? Font.DemiBold : Font.Medium
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }


    }
}