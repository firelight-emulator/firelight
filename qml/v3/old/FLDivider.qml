import QtQuick
import QtQuick.Layouts

Rectangle {
    property bool vertical: false

    implicitWidth: vertical ? Math.max(1, Math.round(AppStyle.scale)) : 0
    implicitHeight: vertical ? 0 : Math.max(1, Math.round(AppStyle.scale))
    Layout.fillWidth: !vertical
    Layout.fillHeight: vertical
    color: Theme.border
    opacity: 0.5
}
