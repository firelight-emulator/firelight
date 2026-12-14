import QtQuick
import Firelight 1.0

FLButtonBase {
    id: control

    objectName: "FLIconButton|" + iconName

    property string iconName: ""
    property color iconColor: control._fg
    property alias filled: content.filled
    rounded: true

    FLFocus.focusSound: SoundEffects.iconButtonFocus

    variant: "subtle"
    implicitHeight: AppStyle.buttonHeightJumbo
    implicitWidth: implicitHeight

    contentItem: Icon {
        id: content
        anchors.centerIn: parent
        name: control.iconName
        size: AppStyle.iconSizeButton
        color: control.iconColor
    }
}
