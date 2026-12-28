import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Firelight 1.0

Button {
    id: control

    objectName: "FLSegmentedControl|" + currentValue

    // A list of {label, value, icon}, where icon is optional
    property var segments: []
    property string currentValue: ""
    property bool compact: true
    signal activated(string value)

    FLFocus.showCursor: true

    background: Rectangle {
        radius: AppStyle.radiusLg
        color: Theme.backgroundInset
        border.width: 1
        border.color: Theme.border
    }

    padding: 0
    hoverEnabled: false

    Keys.onPressed: function (event) {
        if (event.key === Qt.Key_Left) {
            const newIndex = Math.max(0, _selectedIndex - 1);
            if (newIndex !== _selectedIndex) {
                control.activated(control.segments[newIndex].value);
                event.accepted = true;
            }
        } else if (event.key === Qt.Key_Right) {
            const newIndex = Math.min(control.segments.length - 1, _selectedIndex + 1);
            if (newIndex !== _selectedIndex) {
                control.activated(control.segments[newIndex].value);
                event.accepted = true;
            }
        } else if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Select) {
            let next = _selectedIndex + 1;
            if (next === control.segments.length) {
                next = 0;
            }

            if (next !== _selectedIndex) {
                control.activated(control.segments[next].value);
                event.accepted = true;
            }
        }
    }

    onSegmentsChanged: segRow.maxImplicitWidth = 0

    readonly property int _pad: 4
    property bool _ready: false

    readonly property int _selectedIndex: {
        for (let i = 0; i < control.segments.length; ++i) {
            if (control.segments[i].value === control.currentValue) {
                return i;
            }
        }
        return -1;
    }

    implicitHeight: segRow.implicitHeight + control._pad * 2
    implicitWidth: segRow.implicitWidth + control._pad * 2

    Component.onCompleted: control._ready = true

    Rectangle {
        readonly property real segWidth: {
            const numSegments = control.segments.length;
            if (numSegments <= 0) {
                return 0;
            }

            return (segRow.width - segRow.spacing * (numSegments - 1)) / numSegments;
        }

        color: Theme.surfaceHover
        radius: AppStyle.radiusMd
        visible: control._selectedIndex >= 0
        y: segRow.y
        height: segRow.height
        width: segWidth
        x: segRow.x + control._selectedIndex * (segWidth + segRow.spacing)

        Behavior on x {
            enabled: control._ready
            NumberAnimation {
                duration: 60
                easing.type: Easing.OutCubic
            }
        }
    }

    RowLayout {
        id: segRow
        anchors.fill: parent
        anchors.margins: control._pad
        spacing: 2

        property int maxImplicitWidth: 0

        Repeater {
            id: segRepeater
            model: control.segments
            delegate: FLButton {
                required property var modelData

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: segRow.maxImplicitWidth
                focusPolicy: Qt.NoFocus

                text: modelData.label
                iconName: modelData.icon ?? ""
                variant: "flat"
                checkable: false
                checked: modelData.value === control.currentValue
                checkedColor: Theme.onAccent
                compact: control.compact
                onClicked: control.activated(modelData.value)

                onImplicitWidthChanged: segRow.maxImplicitWidth = Math.max(segRow.maxImplicitWidth, implicitWidth)
            }

            onItemAdded: function (index, item) {
                segRow.maxImplicitWidth = Math.max(item.implicitWidth, segRow.maxImplicitWidth);
            }
        }
    }
}
