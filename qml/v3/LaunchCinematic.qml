import QtQuick

Item {
    id: root
    anchors.fill: parent

    property int blackMs: 320
    property int revealMs: 240
    property bool startsBlack: false

    signal blackFull

    readonly property bool active: launchAnim.running || black.visible

    function launch() {
        revealAnim.stop();

        if (black.visible && black.opacity === 1) {
            // Everything else reacting to the launch has to have seen it start first
            Qt.callLater(root.blackFull);
            return;
        }

        black.opacity = 0;
        black.visible = true;

        launchAnim.restart();
    }

    function reveal() {
        launchAnim.stop();

        if (black.visible) {
            revealAnim.restart();
        }
    }

    Rectangle {
        id: black
        anchors.fill: parent
        color: "black"
        opacity: root.startsBlack ? 1 : 0
        visible: root.startsBlack
    }

    SequentialAnimation {
        id: launchAnim

        NumberAnimation {
            target: black
            property: "opacity"
            to: 1
            duration: root.blackMs
            easing.type: Easing.InOutQuad
        }

        ScriptAction {
            script: root.blackFull()
        }
    }

    NumberAnimation {
        id: revealAnim
        target: black
        property: "opacity"
        to: 0
        duration: root.revealMs
        easing.type: Easing.InOutQuad
        onFinished: black.visible = false
    }
}
