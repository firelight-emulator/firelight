import QtQuick
import Firelight 1.0

FocusScope {
    id: root

    FLFocus.actions: [
        FLAction {
            keys: [Qt.Key_Back, Qt.Key_Escape]
            label: qsTr("Resume")
            onTriggered: EmulationService.resume()
        }
    ]

    function rebuildMenu() {
        menuLoader.active = false;
        menuLoader.active = true;
    }

    Component.onCompleted: {
        if (EmulationService.suspended) {
            root.rebuildMenu();
        }
    }

    Connections {
        target: EmulationService

        function onSuspendedChanged() {
            if (EmulationService.suspended) {
                root.rebuildMenu();
            }
        }
    }

    Loader {
        id: menuLoader

        anchors.fill: parent
        focus: true
        active: false

        sourceComponent: QuickMenu {
            focus: true

            onResumeGame: EmulationService.resume()

            onResetGame: {
                EmulationService.resetGame();
                EmulationService.resume();
            }

            onCloseGame: EmulationService.stopEmulation()

            onRewindPressed: {
                EmulationService.resume();
                EmulationService.openRewindMenu();
            }
        }
    }
}
