import QtQuick
import QtQuick.Controls
import Firelight 1.0
import QMLFirelightOld as Old

FocusScope {
    id: root

    objectName: "emulatorPage"

    Connections {
        target: InputService

        function onShortcutToggled(player, shortcut) {
            if (root.paused) {
                return;
            }

            if (shortcut === 0 && !AchievementService.inHardcoreMode) {
                root.createRewindPoints();
            } else if (shortcut === 3) {
                emulator.incrementPlaybackMultiplier();
            } else if (shortcut === 4) {
                emulator.decrementPlaybackMultiplier();
            }
        }
    }

    property alias audioBufferLevel: emulator.audioBufferLevel
    property alias emulatorItem: emulator

    property bool suspended: false
    property bool paused: root.suspended || overlayStack.depth > 0

    function closeOverlay() {
        if (overlayStack.depth === 0) {
            return;
        }

        overlayStack.popCurrentItem(StackView.Immediate);
    }

    signal closing
    signal aboutToRunFrame

    focus: true

    Keys.onDigit9Pressed: {
        emulator.incrementPlaybackMultiplier();
    }

    Keys.onDigit8Pressed: {
        emulator.decrementPlaybackMultiplier();
    }

    property bool windowResizing
    Connections {
        target: window_resize_handler

        function onWindowResizeStarted() {
            root.windowResizing = true;
        }
        function onWindowResizeFinished() {
            root.windowResizing = false;
        }
    }

    property alias videoAspectRatio: emulator.videoAspectRatio
    property alias contentHash: emulator.contentHash
    property alias gameName: emulator.gameName
    property alias platformId: emulator.platformId
    property alias saveSlotNumber: emulator.saveSlotNumber
    property alias canUndoLoadSuspendPoint: emulator.canUndoLoadSuspendPoint

    function startGame() {
        emulator.startGame();
    }

    signal rewindPointsReady(var points)

    signal gameReady

    function createRewindPoints() {
        if (!EmulationService.rewindEnabled) {
            return;
        }
        emulator.createRewindPoints();
    }

    function loadRewindPoint(index) {
        emulator.loadRewindPoint(index);
    }

    function loadSuspendPoint(index) {
        emulator.loadSuspendPoint(index);
    }

    function writeSuspendPoint(index) {
        emulator.writeSuspendPoint(index);
    }

    function undoLoadSuspendPoint() {
        emulator.undoLastLoadSuspendPoint();
    }

    Rectangle {
        id: background
        color: "black"
        anchors.fill: root
    }

    EmulatorItem {
        id: emulator
        focus: true
        anchors.centerIn: root

        paused: root.paused || root.windowResizing
        muted: paused || playbackMultiplier !== 1

        layer.enabled: true

        property real aspectRatio: {
            let mode = EmulationService.aspectRatioMode;
            if (mode === "emulator-corrected") {
                return emulator.videoAspectRatio;
            } else {
                return emulator.trueAspectRatio;
            }
        }

        property real fitScale: {
            if (!emulator.videoWidth || !emulator.videoHeight) {
                return 1.0; // Avoid division by zero
            }

            const containerRatio = root.width / root.height;

            // If the container is wider than the target aspect ratio, fit to height
            // Otherwise, fit to width
            if (containerRatio > aspectRatio) {
                return root.height / (emulator.videoWidth / aspectRatio);
            } else {
                return root.width / emulator.videoWidth;
            }
        }

        property real sourceHeight: emulator.videoHeight
        property real sourceWidth: sourceHeight * aspectRatio

        property int integerScale: {
            if (!sourceWidth || !sourceHeight) {
                return 1; // Avoid division by zero
            }

            // Find how many times our correct shape fits into the container
            const widthScale = root.width / sourceWidth;
            const heightScale = root.height / sourceHeight;

            let intScale = EmulationService.integerScale;
            if (intScale === 0) {
                intScale = Math.max(widthScale, heightScale); // If integer scale is 0, treat it as "unlimited"
            }

            // Take the smaller of the two, and floor it to get the largest whole number scale
            return Math.floor(Math.min(intScale, Math.min(widthScale, heightScale)));
        }

        width: {
            if (EmulationService.pictureMode === "stretch") {
                return root.width;
            } else if (EmulationService.pictureMode === "aspect-ratio-fill") {
                return emulator.videoWidth * fitScale;
            } else if (EmulationService.pictureMode === "integer-scale") {
                return sourceWidth * integerScale;
            }

            return emulator.videoWidth;
        }
        height: {
            if (EmulationService.pictureMode === "stretch") {
                return root.height;
            } else if (EmulationService.pictureMode === "aspect-ratio-fill") {
                return (emulator.videoWidth * fitScale) / aspectRatio;
            } else if (EmulationService.pictureMode === "integer-scale") {
                return sourceHeight * integerScale;
            }

            return emulator.videoHeight;
        }

        rewindEnabled: EmulationService.rewindEnabled

        smooth: false

        onAboutToRunFrame: {
            root.aboutToRunFrame();
        }

        onRewindPointsReady: function (points) {
            overlayStack.pushItem(rewindPage, {
                model: points,
                aspectRatio: emulator.aspectRatio
            }, StackView.Immediate);
        }

        onPlaybackMultiplierChanged: function () {
            if (emulator.playbackMultiplier === 1) {
                timer.running = true;
            } else {
                speedIndicator.opacity = 1;
            }
        }
    }

    Pane {
        id: speedIndicator
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        width: 100
        height: 40
        padding: 12

        opacity: 0

        Behavior on opacity {
            NumberAnimation {
                easing.type: Easing.InOutQuad
                duration: AppStyle.durationBase
            }
        }

        Timer {
            id: timer
            interval: 1200
            running: false
            repeat: false
            onTriggered: {
                speedIndicator.opacity = 0;
            }
        }

        background: Rectangle {
            color: Theme.surface
        }

        contentItem: Text {
            text: emulator.playbackMultiplier + "x"
            color: "white"
            font.pixelSize: AppStyle.fontSizeLarge
            font.family: AppStyle.fontFamily
            anchors.centerIn: parent
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
        }
    }

    Old.GameLaunchPopup {
        id: gameLaunchPopup
        objectName: "Game Launch Popup"

        Connections {
            target: AchievementService

            function onGameLoadSucceeded(imageUrl, title, numEarned, numTotal) {
                gameLaunchPopup.openWith(imageUrl, title, numEarned, numTotal, AchievementService.defaultToHardcore);
            }
        }
    }

    Item {
        id: achievementPopupQueue

        property var popups: []
        property bool isPopupVisible: false

        function add(popup) {
            popups.push(popup);
            if (!isPopupVisible) {
                displayNext();
            }
        }

        function displayNext() {
            if (isPopupVisible || popups.length === 0) {
                return;
            }
            isPopupVisible = true;
            const popup = popups[0];
            popup.onClosed.connect(onPopupClosed);
            popup.open();
        }

        function onPopupClosed() {
            const closedPopup = popups.shift();
            if (closedPopup) {
                closedPopup.onClosed.disconnect(onPopupClosed);
                closedPopup.destroy();
            }
            isPopupVisible = false;
            if (popups.length > 0) {
                displayNext();
            }
        }

        Connections {
            target: AchievementService

            function onAchievementUnlocked(imageUrl, name, description) {
                if (!AchievementService.unlockNotificationsEnabled) {
                    return;
                }

                const popup = achievementUnlockIndicatorComponent.createObject(root, {
                    url: imageUrl,
                    title: name,
                    description: description
                });

                achievementPopupQueue.add(popup);
            }

            function onGameBeaten(imageUrl, name, description) {
                if (!AchievementService.unlockNotificationsEnabled) {
                    return;
                }

                const popup = achievementUnlockIndicatorComponent.createObject(root, {
                    url: imageUrl,
                    title: name,
                    description: description,
                    splashText: "All achievements unlocked!"
                });

                achievementPopupQueue.add(popup);
            }

            function onGameMastered(imageUrl, name, description) {
                if (!AchievementService.unlockNotificationsEnabled) {
                    return;
                }

                const popup = achievementUnlockIndicatorComponent.createObject(root, {
                    url: imageUrl,
                    title: name,
                    description: description,
                    splashText: "Game mastered!"
                });

                achievementPopupQueue.add(popup);
            }
        }
    }

    Component {
        id: achievementUnlockIndicatorComponent
        Old.AchievementUnlockIndicator {}
    }

    Old.AchievementProgressIndicator {
        id: achievementProgressIndicator

        Connections {
            target: AchievementService

            function onAchievementProgressUpdated(imageUrl, id, name, description, current, desired) {
                if (AchievementService.progressNotificationsEnabled) {
                    achievementProgressIndicator.openWith(imageUrl, name, description, current, desired);
                }
            }
        }
    }

    Old.ChallengeIndicatorList {
        id: challengeIndicators
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 12
        anchors.rightMargin: 12
    }

    // Transient in-game overlays (e.g. the rewind menu) live here, so the page is
    // self-contained and needs no external stack. Empty (depth 0) while playing
    StackView {
        id: overlayStack
        anchors.fill: parent
        visible: depth > 0

        FLFocus.surface: true
        FLFocus.layer: 20
        FLFocus.surfaceActive: overlayStack.depth > 0
        FLFocus.entry: overlayStack.currentItem
    }

    Component {
        id: rewindPage
        RewindMenu {
            onRewindPointSelected: function (index) {
                emulator.loadRewindPoint(index);
                root.closeOverlay();
            }

            onClosed: root.closeOverlay()
        }
    }
}
