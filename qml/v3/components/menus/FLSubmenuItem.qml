import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Firelight 1.0

FLMenuItem {
    id: control

    required property var model
    property string textRole: "text"
    property string valueRole: "value"

    property var currentValues: []
    checked: currentValues.length > 0

    property bool selectionIsExternal: false

    property bool showClearButton: true

    signal optionToggled(var value, bool selected)

    signal cleared

    property int hoverDelay: 500

    property bool registered: false

    function registerIn(menu) {
        if (control.registered) {
            return;
        }

        control.registered = true;
        menu.addMenu(submenu);

        const generated = menu.itemAt(menu.count - 1);

        if (generated !== null) {
            generated.focusPolicy = Qt.NoFocus;
        }
    }

    function openSubmenu() {
        if (!submenu.opened) {
            submenu.popup(control, -80, -80);
        }
    }

    function closeSubmenu() {
        hoverTimer.stop();

        if (submenu.opened) {
            submenu.close();
        }
    }

    hoverEnabled: true

    onHoveredChanged: hovered ? hoverTimer.restart() : hoverTimer.stop()
    onClicked: control.openSubmenu()

    Keys.onPressed: function (event) {
        if (event.key !== Qt.Key_Right) {
            event.accepted = false;
            return;
        }

        event.accepted = true;
        control.openSubmenu();
    }

    Text {
        id: numSelectedText
        text: control.currentValues.length > 0 ? control.currentValues.length + " selected" : "None selected"
        color: Theme.textMuted
        font.family: AppStyle.fontFamily
        font.pixelSize: AppStyle.fontSizeSmall
        horizontalAlignment: Text.AlignRight
    }

    Timer {
        id: hoverTimer
        interval: control.hoverDelay
        onTriggered: control.openSubmenu()
    }

    FLMenu {
        id: submenu

        openSound: SoundEffects.openPopup

        onOpened: {}

        FLButton {
            id: clearButton
            text: "Clear selections"
            Layout.fillWidth: true
            Layout.leftMargin: AppStyle.spacingSm
            Layout.rightMargin: AppStyle.spacingSm
            Layout.topMargin: AppStyle.spacingSm
            Layout.bottomMargin: AppStyle.spacingSm
            canInteract: control.currentValues.length > 0
            visible: control.showClearButton

            FLFocus.focusSound: SoundEffects.menuNavigate

            Keys.onPressed: function (event) {
                if (event.key !== Qt.Key_Left) {
                    event.accepted = false;
                    return;
                }

                event.accepted = true;
                control.closeSubmenu();
            }

            onClicked: function (event) {
                control.cleared();

                if (control.selectionIsExternal) {
                    return;
                }

                control.currentValues = [];
            }
        }

        Repeater {
            model: control.model

            delegate: FLCheckboxMenuItem {
                id: option

                required property var modelData
                required property int index

                Keys.onPressed: function (event) {
                    if (event.key !== Qt.Key_Left) {
                        event.accepted = false;
                        return;
                    }

                    event.accepted = true;
                    control.closeSubmenu();
                }

                label: modelData[control.textRole]

                checked: control.currentValues.indexOf(modelData[control.valueRole]) !== -1

                onSelected: function (selected) {
                    const value = modelData[control.valueRole];
                    control.optionToggled(value, selected);

                    if (control.selectionIsExternal) {
                        return;
                    }

                    if (selected) {
                        control.currentValues.push(value);
                        control.currentValuesChanged();
                    } else {
                        control.currentValues.splice(control.currentValues.indexOf(value), 1);
                        control.currentValuesChanged();
                    }
                }
            }
        }
    }
}
