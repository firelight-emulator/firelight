import QtQuick
import QtQuick.Controls
import Firelight 1.0

import "slider_slide.js" as Slide

Slider {
    id: control

    readonly property bool _focusRing: activeFocus && !InputMethodManager.usingMouse

    readonly property int _handle: Math.max(AppStyle.minTarget / 2, Math.round(26 * AppStyle.scale))

    implicitWidth: AppStyle.inputWidth
    implicitHeight: Math.max(AppStyle.minTarget, AppStyle.controlHeight)
    opacity: control.enabled ? 1 : 0.4

    FLFocus.proxy: theHandle
    FLFocus.showCursor: true

    property int _direction: 0
    property bool _sliding: false

    property bool _leftHeld: false
    property bool _rightHeld: false
    property int _lastPressed: 0

    // Whether this arrival at an end has already shown itself, so holding against one bumps once
    property bool _bumped: false

    readonly property bool _inMotion: control._direction !== 0 || control.pressed

    on_InMotionChanged: {
        if (control._inMotion) {
            SoundEffects.startSliderMove.play();
            return;
        }

        SoundEffects.stopSliderMove.play();
    }

    function bumpAtEnd(direction: int) {
        if (Slide.shouldBump(control._bumped, control.value, control.from, control.to, direction)) {
            control._bumped = true;
            FocusCursor.bump(direction < 0 ? Qt.Key_Left : Qt.Key_Right);
            return;
        }

        control._bumped = Slide.atEnd(control.value, control.from, control.to, direction);
    }

    // Puts the handle at `target` without reporting it, for a value that came from elsewhere
    function seat(target: real) {
        control.value = Math.max(control.from, Math.min(control.to, target));
    }

    function nudge(direction: int) {
        control.value = Slide.nudged(control.value, control.from, control.to, control.stepSize, direction);
        control.moved();
    }

    function advance(seconds: real) {
        const delta = Slide.delta(control._direction, control.from, control.to, seconds, AppStyle.sliderTraverse);

        control.value = Math.max(control.from, Math.min(control.to, control.value + delta));
        control.moved();
        control.bumpAtEnd(control._direction);
    }

    // Stops the arrows reaching the slider's own key handling, which moves by a step per press
    Keys.priority: Keys.BeforeItem

    // Functions rather than handlers, because the row this sits in is what holds the focus, so the keys arrive there
    function pressKey(key: int, isAutoRepeat: bool): bool {
        if (key !== Qt.Key_Left && key !== Qt.Key_Right) {
            return false;
        }

        // TODO
        // A held key repeats; the slide runs off the frame clock, so the repeats are dropped
        if (isAutoRepeat) {
            return true;
        }

        const pressed = key === Qt.Key_Left ? -1 : 1;

        if (pressed === -1) {
            control._leftHeld = true;
        } else {
            control._rightHeld = true;
        }

        control._lastPressed = pressed;
        control._direction = pressed;
        control.nudge(pressed);
        control.bumpAtEnd(pressed);
        holdTimer.restart();
        return true;
    }

    function releaseKey(key: int, isAutoRepeat: bool): bool {
        if (key !== Qt.Key_Left && key !== Qt.Key_Right) {
            return false;
        }

        if (isAutoRepeat) {
            return true;
        }

        if (key === Qt.Key_Left) {
            control._leftHeld = false;
        } else {
            control._rightHeld = false;
        }

        const remaining = Slide.heldDirection(control._leftHeld, control._rightHeld, control._lastPressed);

        // The other arrow is still down, so the slide carries on its way rather than ending
        if (remaining !== 0) {
            control._direction = remaining;
            return true;
        }

        control.rest();
        return true;
    }

    Keys.onPressed: event => {
        event.accepted = control.pressKey(event.key, event.isAutoRepeat);
    }

    Keys.onReleased: event => {
        event.accepted = control.releaseKey(event.key, event.isAutoRepeat);
    }

    // Emitted when the handle stops moving, whether it was held, tapped or dragged
    signal settled

    function rest() {
        holdTimer.stop();
        control._leftHeld = false;
        control._rightHeld = false;
        control._lastPressed = 0;
        control._bumped = false;
        control._sliding = false;
        control._direction = 0;
        control.settled();
    }

    onActiveFocusChanged: {
        if (!control.activeFocus) {
            control.rest();
        }
    }

    Timer {
        id: holdTimer
        interval: AppStyle.sliderHoldDelay
        onTriggered: control._sliding = true
    }

    FrameAnimation {
        running: control._sliding && control._direction !== 0
        onTriggered: control.advance(frameTime)
    }

    HoverHandler {
        id: sliderHover
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: Math.round(6 * AppStyle.scale)
        radius: height / 2
        color: Theme.backgroundInset

        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            color: Theme.switch2Color
        }
    }

    handle: Rectangle {
        id: theHandle
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control._handle
        height: width
        radius: width / 2
        color: Theme.textPrimary
        border.width: 1
        border.color: control._focusRing || control.pressed || sliderHover.hovered ? "transparent" : Theme.textMuted

        FLFocus.spacing: 1
        FLFocus.fill: "black"

        Rectangle {
            width: parent.width + 6
            height: parent.height + 6
            radius: width / 2
            anchors.centerIn: parent
            z: theHandle.z - 1
            color: "black"
            visible: control._focusRing
        }

        Behavior on width {
            NumberAnimation {
                duration: 80
            }
        }
    }
}
