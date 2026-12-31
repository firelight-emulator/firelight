import QtQuick
import QtQuick.Controls
import QtQuick.Layouts 1.0
import QtQuick.Window
import Firelight 1.0
import QMLFirelightOld as Old

MainWindow {
    id: window

    background: Rectangle {
        color: "#1A1A1C"
    }

    Component.onCompleted: {
        if (StartupOptions.romPath !== "") {
            EmulationService.loadFile(StartupOptions.romPath, StartupOptions.launchOptions);
        }
    }

    Shortcut {
        sequence: "F9"
        context: Qt.ApplicationShortcut
        enabled: contentContainer.enabled
        onActivated: navigationPopup.visible ? navigationPopup.close() : navigationPopup.open()
    }

    // The old shop still links through the C++ router. It ignores a route that matches the last one it was given, so
    // it hears about every move, or after Back the same link would do nothing
    Connections {
        target: OldRouter

        function onRouteChanged(route) {
            if (route !== Router.path) {
                Router.navigate(route);
            }
        }
    }

    Connections {
        target: Router

        function onPathChanged() {
            OldRouter.navigateTo(Router.path);
        }
    }

    Old.LegacyPopupFocus {}

    Old.FLFocusHighlight {
        target: window.activeFocusItem
        usingMouse: InputMethodManager.usingMouse
        z: 1000
    }

    GameplayPage {
        id: gameplayPage
        anchors.fill: parent
    }

    Item {
        id: contentContainer
        anchors.fill: parent

        FLFocus.surface: true
        FLFocus.entry: contentStack.moving ? contentStack.holder : contentStack.currentItem
        FLFocus.exclusive: [contentStack, contentStack.holder]

        // The chrome leaves the window to the game while it plays and comes back over it when suspended
        opacity: gameplayPage.playing ? 0 : 1
        visible: contentContainer.opacity > 0
        enabled: !gameplayPage.playing && !gameplayPage.launching

        Behavior on opacity {
            enabled: !launchCinematic.active

            NumberAnimation {
                duration: AppStyle.durationBase
                easing.type: AppStyle.easingStandard
            }
        }

        FLFocus.actions: [
            FLAction {
                keys: [Qt.Key_Home]
                label: qsTr("Menu")
                hidden: true
                onTriggered: navigationPopup.open()
            },
            FLAction {
                keys: [Qt.Key_Back, Qt.Key_Escape]
                label: qsTr("Back")
                enabled: Router.canGoBack
                hidden: !Router.canGoBack
                sound: SoundEffects.back
                onTriggered: event => {
                    if (!Router.back()) {
                        event.accepted = false;
                    }
                }
            }
        ]

        property bool deadHeld: false

        Keys.onPressed: event => {
            if (contentContainer.FLFocus.dispatch(window.activeFocusItem, event.key, event.modifiers, event.isAutoRepeat)) {
                event.accepted = true;
                return;
            }

            if (FocusNavigator.move(window.activeFocusItem, event.key, event.isAutoRepeat) !== FocusNavigator.NoTarget) {
                event.accepted = true;
                return;
            }

            if (contentContainer.deadHeld) {
                return;
            }

            contentContainer.deadHeld = FocusCursor.bump(event.key);
        }

        Keys.onReleased: event => {
            if (event.isAutoRepeat) {
                return;
            }

            if (event.key === Qt.Key_Up || event.key === Qt.Key_Down || event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
                contentContainer.deadHeld = false;
            }
        }

        Connections {
            target: focusHighlight
            function onCursorItemChanged() {
                contentContainer.deadHeld = false;
            }
        }

        RouteView {
            id: contentStack
            clip: true

            objectName: "RouteView"

            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: titleBar.bottom

            Component.onCompleted: Router.navigate(StartupOptions.startupRoute !== "" ? StartupOptions.startupRoute : "/library")
        }

        Item {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: AppStyle.windowPadding
            height:contentStack.height

            HoverHandler {
                id: menuHintHoverHandler
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: {
                    navigationPopup.open();
                }
            }

            Rectangle {
                width: menuHintHoverHandler.hovered ? 10 : 8
                height: menuHintHoverHandler.hovered ? 72 : 60
                anchors.centerIn: parent
                color: "white"
                opacity: menuHintHoverHandler.hovered ? 0.5 : 0.2

                Behavior on width {
                    NumberAnimation {
                        duration: AppStyle.durationBase
                        easing.type: Easing.InOutQuad
                    }
                }

                Behavior on height {
                    NumberAnimation {
                        duration: AppStyle.durationBase
                        easing.type: Easing.InOutQuad
                    }
                }

                Behavior on opacity {
                    NumberAnimation {
                        duration: AppStyle.durationBase
                        easing.type: Easing.InOutQuad
                    }
                }
            }
        }

        BusyIndicator {
            anchors.centerIn: contentStack
            implicitWidth: 48
            implicitHeight: 48
            running: contentStack.loading
            visible: running
            z: 10
        }

        FLPanel {
            id: navigationPopup

            height: parent.height
            width: 360

            background: Rectangle {
                color: Theme.surface
            }

            enter: Transition {
                ParallelAnimation {
                    NumberAnimation {
                        property: "x"
                        from: -navigationPopup.width * 1.2
                        to: 0
                        duration: 200
                        easing.type: Easing.InOutQuad
                    }
                    NumberAnimation {
                        target: contentStack
                        property: "scale"
                        from: 1
                        to: 0.975
                        duration: 200
                        easing.type: Easing.InOutQuad
                    }
                }
            }

            exit: Transition {
                ParallelAnimation {
                    NumberAnimation {
                        property: "x"
                        from: 0
                        to: -navigationPopup.width * 1.2
                        duration: 200
                        easing.type: Easing.InOutQuad
                    }

                    NumberAnimation {
                        target: contentStack
                        property: "scale"
                        to: 1
                        duration: 200
                        easing.type: Easing.InOutQuad
                    }
                }
            }

            contentItem: FocusScope {
                focus: true

                FLColumnLayout {
                    anchors.fill: parent

                    Pane {
                        Layout.fillWidth: true
                        visible: EmulationService.isGameRunning
                        bottomPadding: AppStyle.spacingSm
                        leftPadding: 0
                        background: Item {}

                        contentItem: Text {
                            text: "Now Playing:"
                            color: Theme.textPrimary
                            font.pixelSize: AppStyle.fontSizeMedium
                            font.family: AppStyle.fontFamily
                            font.weight: Font.Normal
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    NowPlayingButton {
                        Layout.fillWidth: true
                        // Layout.preferredHeight: 100 + verticalPadding * 2
                        visible: EmulationService.isGameRunning
                        checked: Router.isActive("/quick-menu")
                        focus: checked

                        onClicked: {
                            if (!checked) {
                                Router.navigate("/quick-menu");
                                navigationPopup.close();
                            }
                        }
                    }

                    FLDivider {
                        visible: EmulationService.isGameRunning
                        Layout.topMargin: AppStyle.spacingSm
                        Layout.bottomMargin: AppStyle.spacingSm
                        Layout.fillWidth: true
                    }

                    Repeater {
                        model: [
                            {
                                "label": "Library",
                                "route": "/library"
                            },
                            {
                                "label": "Controllers",
                                "route": "/controllers"
                            },
                            {
                                "label": "Activity",
                                "route": "/activity"
                            },
                            {
                                "label": "Settings",
                                "route": "/settings"
                            }
                        ]

                        delegate: MenuNavigationItem {
                            required property var modelData
                            label: modelData.label
                            checked: Router.isActive(modelData.route)
                            focus: checked

                            onClicked: {
                                if (!checked) {
                                    Router.navigate(modelData.route);
                                    navigationPopup.close();
                                }
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                    }

                    MenuNavigationItem {
                        label: "Power"
                        checkable: false
                        onClicked: quitDialog.open()
                    }
                }
            }
        }

        FLDialog {
            id: quitDialog

            showCancel: true
            acceptText: qsTr("Quit")

            onAccepted: Qt.quit()

            Text {
                Layout.fillWidth: true
                text: qsTr("Are you sure you want to quit Firelight?")
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.family: AppStyle.fontFamily
                font.pixelSize: AppStyle.fontSizeMedium
            }
        }

        FLDialog {
            id: loadFailedDialog

            property string reason

            onClosed: {
                if (StartupOptions.exitOnClose) {
                    Qt.quit();
                }
            }

            Text {
                Layout.fillWidth: true
                text: loadFailedDialog.reason
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.family: AppStyle.fontFamily
                font.pixelSize: AppStyle.fontSizeMedium
            }
        }

        Pane {
            id: titleBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: AppStyle.titleBarHeight
            padding: AppStyle.titleBarPadding

            background: Item {
                Rectangle {
                    color: Theme.border
                    height: 1
                    anchors.left: parent.left
                    anchors.leftMargin: AppStyle.windowPadding
                    anchors.right: parent.right
                    anchors.rightMargin: AppStyle.windowPadding
                    anchors.bottom: parent.bottom
                }
            }
            TitleBar {
                id: actualTitleBar
                anchors.fill: parent

                page: contentStack.currentItem

                onBackRequested: {
                    if (!contentContainer.FLFocus.dispatch(window.activeFocusItem, Qt.Key_Back, 0, false)) {
                        Router.back();
                    }
                }

                onMaximizeClicked: window.maximize()
                onMinimizeClicked: window.showMinimized()
                onCloseClicked: window.close()
            }
        }

        Item {
            id: dimmer

            parent: Overlay.overlay
            anchors.fill: parent

            z: -1

            Component.onCompleted: {
                FLDimmer.target = dimmer;
                FLDimmer.blurTarget = contentContainer;
            }
        }

        FLFocusHighlight {
            id: focusHighlight
            parent: Overlay.overlay
            z: 1000000
            target: window.activeFocusItem
            usingMouse: InputMethodManager.usingMouse

            Component.onCompleted: {
                FocusCursor.register(focusHighlight);
                FocusNavigator.watch(focusHighlight);
            }
        }
    }

    FLToast {
        id: shortcutToast
        z: 999
    }

    Connections {
        target: ShortcutDispatcher

        function onNotified(message) {
            shortcutToast.show(message);
        }

        function onToggleFullscreenRequested() {
            const fullscreen = !window._fullscreen;
            window._fullscreenOverride = -1;
            GeneralSettings.setFullscreen(fullscreen);
        }
    }

    LaunchCinematic {
        id: launchCinematic
        parent: Overlay.overlay
        z: 2000000
        startsBlack: StartupOptions.romPath !== ""
    }

    Connections {
        target: EmulationService

        function onGameLoadStarted() {
            launchCinematic.launch();
        }

        function onGameLoadFailed(reason) {
            launchCinematic.reveal();
            loadFailedDialog.reason = reason;
            loadFailedDialog.open();
        }
    }

    Connections {
        target: launchCinematic

        function onBlackFull() {
            gameplayPage.markBlackFull();
        }
    }

    Connections {
        target: gameplayPage

        function onReadyToReveal() {
            launchCinematic.reveal();
        }
    }
}
