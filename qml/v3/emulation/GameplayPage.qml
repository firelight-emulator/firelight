import QtQuick
import QtQuick.Controls
import Firelight 1.0

FocusScope {
    id: root

    objectName: "GameplayPage"

    property bool launching: false

    readonly property bool playing: !root.launching && !EmulationService.suspended && EmulationService.isGameRunning

    readonly property bool shown: root.launching || root.playing || (EmulationService.isGameRunning && Router.isActive("/quick-menu"))

    property bool _isBlackFull: false
    property bool _isGameReady: false

    signal readyToReveal

    opacity: root.shown ? 1 : 0
    visible: root.opacity > 0
    enabled: root.shown

    FLFocus.surface: true
    FLFocus.layer: 10
    FLFocus.surfaceActive: root.playing || root.launching
    FLFocus.entry: emulatorLoader.item ? emulatorLoader.item.emulatorItem : emulatorLoader

    Behavior on opacity {
        enabled: !root.launching

        NumberAnimation {
            duration: AppStyle.durationBase
            easing.type: AppStyle.easingStandard
        }
    }

    Keys.onPressed: event => {
        if (root.playing && (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab)) {
            event.accepted = true;
        }
    }

    function openQuickMenu() {
        if (root.playing) {
            emulatorLoader.item.closeOverlay();
            EmulationService.suspend();
        }
    }

    function markBlackFull() {
        if (!root.launching) {
            return;
        }

        if (!Router.isActive("/quick-menu")) {
            Router.navigate("/quick-menu");
        }

        root._isBlackFull = true;
        root._maybeReveal();
    }

    function _maybeReveal() {
        if (!root._isBlackFull || !root._isGameReady) {
            return;
        }

        if (emulatorLoader.status !== Loader.Ready) {
            emulatorLoader.setSource("NewEmulatorPage.qml", {});
        }

        emulatorLoader.startGame();

        root._isBlackFull = false;
        root._isGameReady = false;

        EmulationService.resume();

        root.launching = false;
        root.readyToReveal();
    }

    function _leaveQuickMenu() {
        if (Router.isActive("/quick-menu") && !Router.back()) {
            Router.navigate("/library");
        }

        Router.forget("/quick-menu");
    }

    EmulatorLoader {
        id: emulatorLoader
        anchors.fill: parent
        blurAmount: EmulationService.suspended ? 1 : 0
        onSuspended: root.openQuickMenu()
    }

    Binding {
        target: emulatorLoader.item
        property: "suspended"
        value: EmulationService.suspended || emulatorLoader.blurAmount > 0
        when: emulatorLoader.status === Loader.Ready
    }

    Connections {
        target: ShortcutDispatcher

        function onOpenQuickMenuRequested() {
            root.openQuickMenu();
        }
    }

    Connections {
        target: EmulationService

        function onGameLoadStarted() {
            root._isBlackFull = false;
            root._isGameReady = false;

            emulatorLoader.source = "";
            root.launching = true;
        }

        function onGameLoaded() {
            root._isGameReady = true;
            root._maybeReveal();
        }

        function onGameLoadFailed(reason) {
            root.launching = false;
            root._isBlackFull = false;
            root._isGameReady = false;

            if (EmulationService.isGameRunning) {
                EmulationService.stopEmulation();
                return;
            }

            root._leaveQuickMenu();
        }

        function onEmulationStopped(gameStarted) {
            emulatorLoader.source = "";

            if (root.launching) {
                return;
            }

            if (gameStarted && StartupOptions.exitOnClose) {
                Qt.quit();
                return;
            }

            root._leaveQuickMenu();
        }
    }
}
