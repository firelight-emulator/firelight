import QtQuick
import QtQuick.Controls
import Firelight 1.0

// Main3's play path, which the new window hosts until the new gameplay page replaces it: the old emulator page, the
// black fade on launch and the old quick menu over the paused game. The quick menu and the suspend point cards reach
// emulatorLoader by id, and EmulatorLoader's states read mainContentStack, so all of it lives in this one file
FocusScope {
    id: root

    // TODO
    // Kept clear above the quick menu for the window's title bar
    property real topInset: 0

    // Set when the drawer takes the user to a route while the game is suspended. The game stays paused under the quick
    // menu, out of sight, until the drawer's Now Playing clears it
    property bool away: false

    property bool _launching: false

    readonly property bool shown: (root._launching || EmulationService.isGameRunning) && !root.away
    readonly property bool playing: root.shown && mainContentStack.currentItem === emulatorLoader

    // Home in the quick menu, which the window answers with its drawer
    signal menuRequested
    signal stopped

    visible: root.shown

    FLFocus.surface: true
    FLFocus.layer: 10
    FLFocus.surfaceActive: root.shown
    FLFocus.entry: mainContentStack.currentItem

    function startGame(entryId) {
        if (EmulationService.isGameRunning) {
            closeGameDialog.openAndDoOnAccepted(function () {
                EmulationService.stopEmulation();
                emulatorLoader.setSource("");
                startGameAnimation.entryId = entryId;
                startGameAnimation.start();
            });
        } else {
            startGameAnimation.entryId = entryId;
            startGameAnimation.start();
        }
    }

    function resume() {
        if (mainContentStack.depth > 1) {
            mainContentStack.popCurrentItem();
        }
    }

    Connections {
        target: LegacyPlay

        function onStartRequested(entryId) {
            root.startGame(entryId);
        }
    }

    Connections {
        target: EmulationService

        function onGameRunningChanged(isGameRunning) {
            if (isGameRunning) {
                root._launching = false;
            }
        }

        function onGameLoaded() {
            blackout.opacity = 0;
            emulatorLoader.startGame();
        }

        function onEmulationStopped() {
            mainContentStack.pop(null, StackView.Immediate);
            emulatorLoader.source = "";
            root._launching = false;
            root.away = false;
            root.stopped();
        }
    }

    StackView {
        id: mainContentStack

        anchors.fill: parent
        focus: true

        initialItem: emulatorLoader

        Keys.onPressed: function (event) {
            if (!EmulationService.isGameRunning || mainContentStack.depth <= 1) {
                return;
            }

            if (event.key === Qt.Key_Home) {
                root.menuRequested();
                event.accepted = true;
            } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                mainContentStack.popCurrentItem();
                event.accepted = true;
            }
        }

        pushEnter: Transition {
            ParallelAnimation {
                PropertyAnimation {
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: 250
                    easing.type: Easing.InOutQuad
                }
                PropertyAnimation {
                    property: "scale"
                    from: 1.02
                    to: 1
                    duration: 250
                    easing.type: Easing.InOutQuad
                }
            }
        }
        pushExit: Transition {}
        popEnter: Transition {}
        popExit: Transition {
            ParallelAnimation {
                PropertyAnimation {
                    property: "opacity"
                    from: 1
                    to: 0
                    duration: 250
                    easing.type: Easing.InOutQuad
                }
                PropertyAnimation {
                    property: "scale"
                    from: 1
                    to: 1.02
                    duration: 250
                    easing.type: Easing.InOutQuad
                }
            }
        }
        replaceEnter: Transition {}
        replaceExit: Transition {}
    }

    EmulatorLoader {
        id: emulatorLoader

        onSuspended: mainContentStack.push(quickMenuComponent, {}, StackView.PushTransition)
    }

    FirelightDialog {
        id: closeGameDialog
        text: "You're currently playing:\n\n" + EmulationService.currentGameName + "\n\nDo you want to close it?"
    }

    Rectangle {
        id: blackout

        parent: Overlay.overlay
        anchors.fill: parent
        z: 2000000
        color: "black"
        opacity: 0
    }

    SequentialAnimation {
        id: startGameAnimation

        property var entryId: -1

        NumberAnimation {
            target: blackout
            property: "opacity"
            from: 0
            to: 1
            duration: 400
            easing.type: Easing.InOutQuad
        }

        ScriptAction {
            script: {
                mainContentStack.pop(null, StackView.Immediate);
                root.away = false;
                root._launching = true;
                emulatorLoader.setSource("NewEmulatorPage.qml", {
                    stackView: mainContentStack
                });
                emulatorLoader.blurAmount = 0;
                EmulationService.loadEntry(startGameAnimation.entryId);
            }
        }
    }

    Component {
        id: quickMenuComponent

        FocusScope {
            QuickMenu {
                anchors.fill: parent
                anchors.topMargin: root.topInset
                focus: true

                onResumeGame: mainContentStack.popCurrentItem()

                onResetGame: {
                    EmulationService.resetGame();
                    mainContentStack.popCurrentItem();
                    emulatorLoader.forceActiveFocus();
                }

                onCloseGame: EmulationService.stopEmulation()

                onRewindPressed: emulatorLoader.item.createRewindPoints()
            }
        }
    }
}
