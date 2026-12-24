import QtQuick

Item {
    id: root
    anchors.fill: parent

    property int blackMs: 320
    property int revealMs: 240

    signal blackFull

    readonly property bool active: launchAnim.running || black.visible

    function launch() {
        black.opacity = 0;
        black.visible = true;

        revealAnim.stop();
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
        opacity: 0
        visible: false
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
