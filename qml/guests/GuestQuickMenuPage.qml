import QtQuick
import Firelight 1.0
import QMLFirelight as New

FocusScope {
    id: root

    readonly property list<string> tabs: ["Quick Menu", "Achievements", "Settings"]
    readonly property int currentTab: menuLoader.item?.currentTab ?? 0

    readonly property list<FLAction> menuActions: [
        FLAction {
            keys: [Qt.Key_Back, Qt.Key_Escape]
            label: qsTr("Resume")
            onTriggered: EmulationService.resume()
        },
        FLAction {
            label: "Previous tab"
            keys: [Qt.Key_Minus]
            hidden: true
            enabled: root.currentTab > 0
            onTriggered: root.stepTab(-1)
            sound: New.SoundEffects.tabBarShoulderButtonNav
        },
        FLAction {
            label: "Next tab"
            keys: [Qt.Key_Equal]
            hidden: true
            enabled: root.currentTab < root.tabs.length - 1
            onTriggered: root.stepTab(1)
            sound: New.SoundEffects.tabBarShoulderButtonNav
        }
    ]

    FLFocus.actions: root.menuActions

    property Component headerCenter: Component {
        New.NavigationTabBar {
            tabs: root.tabs
            tabWidth: 120

            currentIndex: root.currentTab

            FLFocus.actions: root.menuActions

            clickAction: function () {
                root.enterFocus();
            }

            Keys.onPressed: event => {
                if (event.key !== Qt.Key_Down) {
                    return;
                }

                root.enterFocus();
                event.accepted = true;
            }

            onTabSelected: index => root.showTab(index)
        }
    }

    function showTab(index) {
        menuLoader.item?.showTab(index);
    }

    function stepTab(by) {
        root.showTab(root.currentTab + by);
        root.enterFocus();
    }

    function enterFocus() {
        menuLoader.item?.enterFocus();
    }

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
