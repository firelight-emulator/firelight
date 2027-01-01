import QtQuick
import QtQuick.Controls
import Firelight 1.0
import QMLFirelight as New

import "qrc:/qt/qml/QMLFirelight/slider_slide.js" as Slide

BaseSettingItem {
    id: root

    required property real value
    required property real minValue
    required property real maxValue
    required property real stepValue

    signal valueChosen(real chosen)

    function commit() {
        if (slider.shownValue !== root.value) {
            root.valueChosen(slider.shownValue);
        }
    }

    onClicked: function () {
        if (slider.activeFocus) {
            root.focusRow();
        } else {
            slider.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    onValueChanged: {
        if (Slide.shouldReseat(root.value, slider.shownValue, root.stepValue)) {
            slider.seat(root.value);
        }
    }

    control: Row {
        spacing: 12

        Text {
            width: 40
            anchors.verticalCenter: parent.verticalCenter
            text: slider.shownValue
            color: ColorPalette.neutral100
            font.pixelSize: 16
            font.family: Constants.regularFontFamily
            horizontalAlignment: Text.AlignRight
        }

        New.FLSlider {
            id: slider

            readonly property real shownValue: Slide.stepped(slider.value, slider.from, slider.to, slider.stepSize)

            width: 200
            anchors.verticalCenter: parent.verticalCenter
            focusPolicy: Qt.NoFocus
            from: root.minValue
            to: root.maxValue
            stepSize: root.stepValue
            snapMode: Slider.SnapOnRelease

            Component.onCompleted: slider.seat(root.value)

            onSettled: root.commit()

            onPressedChanged: {
                if (!slider.pressed) {
                    root.commit();
                }
            }

            Keys.onBackPressed: root.focusRow()
        }
    }

    onActiveFocusChanged: {
        if (!root.activeFocus) {
            root.focusRow();
        }
    }
}
