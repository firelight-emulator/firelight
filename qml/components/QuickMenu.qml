import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts 1.0
import Firelight 1.0

Pane {
    id: root

    signal resumeGame()
    signal resetGame()
    signal rewindPressed()
    signal closeGame()

    LibraryEntry {
        id: entry
        entryId: EmulationService.currentEntryId
    }

    horizontalPadding: 16
    verticalPadding: 0
    background: Item {}

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            id: navBanner
            Layout.fillWidth: true
            Layout.maximumHeight: Constants.standardTopBarHeight
            Layout.minimumHeight: Constants.standardTopBarHeight
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            TabBar {
                id: navTabBar
                Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
                Layout.preferredHeight: parent.height
                spacing: 18

                background: Item {}

                Repeater {
                    model: ["Quick Menu", "Achievements", "Settings"]
                    delegate: TabButton {
                          HoverHandler {
                              id: hoverHandler
                              cursorShape: Qt.PointingHandCursor
                          }
                          anchors.verticalCenter: parent.verticalCenter
                          padding: 10
                          contentItem: Text {
                              text: modelData
                              font.family: Constants.mainFontFamily
                              font.pixelSize: 16
                              font.weight: Font.Medium
                              color: ColorPalette.neutral100
                              verticalAlignment: Text.AlignVCenter
                              horizontalAlignment: Text.AlignHCenter
                          }
                          background: Rectangle {
                              color: ColorPalette.neutral100
                              opacity: parent.TabBar.index === navTabBar.currentIndex ? 0.16 : parent.pressed ? 0.04 : hoverHandler.hovered ? 0.08 : 0
                              radius: 6
                          }
                          width: 130
                      }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            Layout.alignment: Qt.AlignLeft | Qt.AlignTop
            opacity: 0.3
            color: "#dadada"
        }

        StackView {
            id: quickMenuStack
            Layout.fillHeight: true
            Layout.fillWidth: true
            focus: true

            property var lastIndex: 0
            property bool movingRight: true

            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_PageDown && navTabBar.currentIndex > 0) {
                    navTabBar.currentIndex -= 1
                    event.accept = true
                    return
                }

                if (event.key === Qt.Key_PageUp && navTabBar.currentIndex < navTabBar.count - 1) {
                    navTabBar.currentIndex += 1
                    event.accept = true
                    return
                }

                event.accept = false
            }

            Connections {
                target: navTabBar
                function onCurrentIndexChanged() {
                    quickMenuStack.movingRight = navTabBar.currentIndex > quickMenuStack.lastIndex;

                    quickMenuStack.lastIndex = navTabBar.currentIndex

                    if (navTabBar.currentIndex === 0) {
                        quickMenuStack.replaceCurrentItem(emulationView, {}, StackView.ReplaceTransition)
                    } else if (navTabBar.currentIndex === 1) {
                        quickMenuStack.replaceCurrentItem(achievementsView, {}, StackView.ReplaceTransition)
                    } else if (navTabBar.currentIndex === 2) {
                        quickMenuStack.replaceCurrentItem(gameSettingsView, {}, StackView.ReplaceTransition)
                    }

                    if (navTabBar.activeFocus) {
                        quickMenuStack.forceActiveFocus()
                    }
                }
            }

            initialItem: emulationView
            clip: true


            replaceEnter: Transition {
                NumberAnimation {
                    duration: 200
                    from: 0.0
                    property: "opacity"
                    to: 1.0
                }
                NumberAnimation {
                    duration: 200
                    easing.type: Easing.InOutQuad
                    from: 30 * (quickMenuStack.movingRight ? 1 : -1)
                    property: "x"
                    to: 0
                }
            }
            replaceExit: Transition {
                NumberAnimation {
                    duration: 20
                    from: 1.0
                    property: "opacity"
                    to: 0.0
                }
                NumberAnimation {
                    duration: 200
                    easing.type: Easing.InOutQuad
                    from: 0
                    property: "x"
                    to: 30 * (quickMenuStack.movingRight ? -1 : 1)
                }
            }


        }

    FirelightDialog {
        id: closeGameDialog
        property int numUnsynced: AchievementService.numCurrentSessionHardcoreUnlocks
        text: {
            if (numUnsynced > 0) {
                return "You have " + numUnsynced + " unsynced hardcore achievement unlock" + (numUnsynced > 1 ? "s" : "") + ". If you close the game, " + (numUnsynced > 1 ? "they" : "it") + " will be demoted to " + (numUnsynced > 1 ? "" : "a") + " non-hardcore unlock" + (numUnsynced > 1 ? "s" : "") + ".\n\nAre you sure you want to close the game?"
            }
            return "Are you sure you want to close the game?"
        }
        onAboutToShow: {
            numUnsynced = AchievementService.numCurrentSessionHardcoreUnlocks
        }
        onAccepted: {
            root.closeGame()
        }
    }

    FirelightDialog {
        id: resetGameDialog
        text: "Are you sure you want to reset the game?"
        onAccepted: {
            root.resetGame()
        }
    }

    Component {
        id: achievementsView
        FocusScope {
            RetroAchievementsGame {
                id: rcheevosGame
                contentHash: EmulationService.currentContentHash
                hardcore: AchievementService.inHardcoreSession
            }

            Text {
                visible: AchievementService.loggedIn && rcheevosGame.achievementSets.length === 0
                anchors.centerIn: parent
                text: "No achievements found for this game."
                color: ColorPalette.neutral100
                font.family: Constants.mainFontFamily
                font.pixelSize: 18
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            Text {
                visible: !AchievementService.loggedIn
                anchors.centerIn: parent
                text: "Not logged in to RetroAchievements. You can login from the Settings menu.\n\nAfter you log in, restart the game to load achievements."
                color: ColorPalette.neutral100
                font.family: Constants.mainFontFamily
                font.pixelSize: 18
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            Pane {
                id: setListContainer
                visible: AchievementService.loggedIn && rcheevosGame.achievementSets.length >= 1
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                KeyNavigation.right: achievementListContainer
                width: (parent.width - 700) > 280 ? 280 : 108
                background: Item {}
                contentItem: ListView {
                    id: actualList
                    readonly property var selectedSet: rcheevosGame.achievementSets[currentIndex] ?? null
                    model: rcheevosGame.achievementSets
                    spacing: 6
                    highlightMoveDuration: 80
                    highlightMoveVelocity: -1
                    highlightRangeMode: InputMethodManager.usingMouse ? ListView.NoHighlightRange : ListView.ApplyRange
                    preferredHighlightBegin: 200
                    preferredHighlightEnd: height - 200
                    boundsBehavior: Flickable.StopAtBounds
                    keyNavigationEnabled: true
                    focus: true
                    onSelectedSetChanged: {
                        if (selectedSet) {
                            sortButton.currentIndex = sortButton.model.findIndex(option => option.value === selectedSet.achievements.sortMethod)
                        }
                    }
                    delegate: Button {
                        id: control
                        width: setListContainer.width > 108 ? actualList.width : implicitWidth
                        TapHandler {
                            onTapped: {
                                actualList.currentIndex = index
                            }
                        }
                        property bool showGlobalCursor: true
                        padding: 8
                        background: Rectangle {
                            color: "white"
                            opacity: control.hovered ? 0.20 : actualList.currentIndex === index ? 0.15 : 0
                            radius: 6
                        }
                        contentItem: RowLayout {
                            spacing: 12
                            Image {
                                source: model.iconUrl
                                sourceSize.width: 64
                                fillMode: Image.PreserveAspectFit
                                Layout.alignment: Qt.AlignVCenter | Qt.AlignLeft
                                smooth: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: setListContainer.width > 108

                                Text {
                                    Layout.fillWidth: true
                                    text: model.name
                                    color: ColorPalette.neutral100
                                    font.family: Constants.mainFontFamily
                                    font.pixelSize: 16
                                    elide: Text.ElideRight
                                    horizontalAlignment: Text.AlignLeft
                                    verticalAlignment: Text.AlignVCenter
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: (AchievementService.inHardcoreSession ? model.numEarnedHardcore : model.numEarned) + "/" + model.numAchievements + " earned"
                                    color: ColorPalette.neutral300
                                    font.family: Constants.mainFontFamily
                                    font.pixelSize: 14
                                    horizontalAlignment: Text.AlignLeft
                                    verticalAlignment: Text.AlignVCenter
                                }

                                Item {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                }

                                Rectangle {
                                    color: "#1e1e1e"
                                    implicitHeight: 14
                                    Layout.fillWidth: true
                                    radius: 4

                                    Rectangle {
                                        color: "#FFD700"
                                        anchors.left: parent.left
                                        anchors.top: parent.top
                                        anchors.bottom: parent.bottom
                                        width: parent.width * ((AchievementService.inHardcoreSession ? model.numEarnedHardcore : model.numEarned) / model.numAchievements)
                                        radius: 4
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Pane {
                id: achievementListContainer
                visible: setListContainer.visible
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.left: setListContainer.right
                anchors.right: sortBar.left
                KeyNavigation.right: sortBar
                clip: true
                focus: true
                background: Item {}
                contentItem: ColumnLayout {
                    spacing: 16

                    Pane {
                        visible: AchievementService.inHardcoreSession
                        verticalPadding: 4
                        background: Rectangle {
                            color: "transparent"
                            border.color: "#FFD700"
                            radius: 6
                        }
                        contentItem: Text {
                            text: "Hardcore mode active"
                            color: "white"
                            font.family: Constants.mainFontFamily
                            font.pixelSize: 16
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    ListView {
                        id: achievementList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: actualList.selectedSet ? actualList.selectedSet.achievements : null
                        highlightMoveDuration: 80
                        highlightMoveVelocity: -1
                        highlightRangeMode: InputMethodManager.usingMouse ? ListView.NoHighlightRange : ListView.ApplyRange
                        preferredHighlightBegin: 200
                        preferredHighlightEnd: height - 200
                        boundsBehavior: Flickable.StopAtBounds
                        keyNavigationEnabled: true
                        contentY: 0
                        focus: true
                        cacheBuffer: 1000

                        ScrollBar.vertical: ScrollBar { }

                        spacing: 12

                        delegate: AchievementListButton {
                            required property var model
                            required property var index

                            name: model.name
                            description: model.description
                            type: model.type
                            points: model.points
                            iconUrl: model.iconUrl
                            earned: model.earned
                            achievementId: model.achievementId
                        }
                    }
                }
            }

            Pane {
                id: sortBar
                visible: setListContainer.visible
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 64
                padding: 7
                background: Item {}
                contentItem: ColumnLayout {
                    RadioIconButton {
                        id: sortButton
                        Layout.alignment: Qt.AlignTop | Qt.AlignHCenter
                        focus: true
                        icon.source: "qrc:/icons/sort"
                        icon.width: 60
                        icon.height: 60
                        model: [
                              { label: "Default order", value: "default" },
                              { label: "A-Z", value: "a-z" },
                              { label: "Z-A", value: "z-a" },
                              { label: "Points (most first)", value: "points_most" },
                              { label: "Points (least first)", value: "points_least" },
                              { label: "Earned date", value: "earned_date" },
                              { label: "Type", value: "type" }
                          ]

                        onSelectionChanged: function(index, value, text) {
                            actualList.selectedSet.achievements.sortMethod = value
                        }
                    }
                }
            }
        }
    }

    Component {
        id: emulationView
        FocusScope {
            RowLayout {
                anchors.fill: parent
                spacing: 32
                 ColumnLayout {
                    id: menuColumn
                    KeyNavigation.right: quickMenuStack
                     Layout.maximumWidth: 400
                     Layout.alignment: Qt.AlignCenter
                     FirelightMenuItem {
                         id: resumeGameButton
                         labelText: "Resume Game"
                         focus: true
                         Layout.fillWidth: true
                         KeyNavigation.down: restartGameButton
                         // Layout.preferredWidth: parent.width / 2
                         Layout.preferredHeight: 40
                         Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                         checkable: false
                         alignRight: true
                         onClicked: function () {
                             root.resumeGame()
                         }
                     }
                     FirelightMenuItem {
                         id: restartGameButton
                         labelText: "Restart Game"
                         Layout.fillWidth: true
                         KeyNavigation.down: rewindButton
                         // Layout.preferredWidth: parent.width / 2
                         Layout.preferredHeight: 40
                         Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                         checkable: false
                         alignRight: true
                         onClicked: {
                             resetGameDialog.open()
                         }
                     }
                     FirelightMenuItem {
                         id: rewindButton
                         labelText: "Rewind"
                         KeyNavigation.down: suspendPointButton
                         Layout.fillWidth: true
                         // Layout.preferredWidth: parent.width / 2
                         Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                         Layout.preferredHeight: 40
                         checkable: false
                         enabled: EmulationService.rewindEnabled
                         alignRight: true
                         onClicked: {
                             root.rewindPressed()
                         }
                     }
                     // Rectangle {
                     //     Layout.fillWidth: true
                     //     // Layout.preferredWidth: parent.width / 2
                     //     Layout.preferredHeight: 1
                     //     Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                     //     opacity: 0.3
                     //     color: "#dadada"
                     // }
                     FirelightMenuItem {
                         id: suspendPointButton
                         labelText: "Suspend Points"
                         Layout.fillWidth: true
                         KeyNavigation.down: closeGameButton
                         // Layout.preferredWidth: parent.width / 2
                         Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                         Layout.preferredHeight: 40
                         checkable: false
                         alignRight: true
                         // enabled: false
                         onClicked: {
                             quickMenuStack.replaceCurrentItem(suspendPointMenu, {}, StackView.Immediate)
                             quickMenuStack.forceActiveFocus()
                         }
                     }
                     FirelightMenuItem {
                         id: closeGameButton
                         labelText: "Close Game"
                         Layout.fillWidth: true
                         // Layout.preferredWidth: parent.width / 2
                         Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                         Layout.preferredHeight: 40
                         checkable: false
                         alignRight: true

                         onClicked: {
                             closeGameDialog.open()
                         }
                     }
                 }

                 StackView {
                     id: quickMenuStack
                     Layout.fillWidth: true
                     Layout.fillHeight: true

                     KeyNavigation.left: resumeGameButton

                     Keys.onBackPressed: {
                        if (quickMenuStack.depth >= 1) {
                            quickMenuStack.pop()
                            resumeGameButton.forceActiveFocus()
                        }
                     }
                 }
             }
        }

    }

    Component {
        id: gameSettingsView
        GameSettingsView {
            contentHash: EmulationService.currentContentHash
            platformId: EmulationService.currentPlatformId
            platformName: EmulationService.currentPlatformName
        }
    }

    Component {
        id: suspendPointMenu
        Item {
            SuspendPoints {
                id: suspendData
                contentHash: emulatorLoader.item ? emulatorLoader.item.contentHash : ""
                saveSlot: EmulationService.currentSaveSlotNumber
            }

            FirelightDialog {
                id: deleteSuspendPointDialog
                property int index: 0
                text: "Are you sure you want to delete the Suspend Point in slot " + (index + 1) + "?"
                onAccepted: {
                    suspendData.deleteSuspendPoint(index)
                    index = 0
                }
            }

            FirelightDialog {
                id: overwriteSuspendPointDialog
                property int index: 0
                text: "Are you sure you want to overwrite the data in slot " + (index + 1) + "?"
                onAccepted: {
                    emulatorLoader.item.writeSuspendPoint(index)
                    index = 0
                }
            }

            GridView {
                id: suspendPointGrid
                anchors.fill: parent
                anchors.leftMargin: (parent.width % cellWidth) / 2
                anchors.rightMargin: (parent.width % cellWidth) / 2
                model: suspendData.suspendPoints
                cellWidth: 300
                cellHeight: 360

                header: Pane {
                    width: GridView.view.width
                    verticalPadding: 0
                    horizontalPadding: 8
                    background: Item {}
                    contentItem: ColumnLayout {
                        spacing: 8
                        RowLayout {
                            spacing: 12
                            Layout.preferredHeight: 40
                            Layout.fillWidth: true
                            Text {
                                Layout.fillHeight: true
                                text: "Suspend Points"
                                color: "white"
                                font.family: Constants.regularFontFamily
                                font.pixelSize: 22
                                font.weight: Font.DemiBold
                                verticalAlignment: Text.AlignVCenter
                            }
                            Item {
                                Layout.fillHeight: true
                                Layout.fillWidth: true
                            }
                            Button {
                                id: undoButton
                                Layout.fillHeight: true
                                horizontalPadding: 12
                                background: Rectangle {
                                    color: "white"
                                    opacity: parent.pressed ? 0.16 : 0.1
                                    radius: 4
                                    visible: createHoverHandler.hovered && parent.enabled
                                }
                                HoverHandler {
                                    id: createHoverHandler
                                    cursorShape: parent.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                }
                                contentItem: RowLayout {
                                    spacing: 8
                                    FLIcon {
                                        id: createIcon
                                        icon: "undo"
                                        Layout.fillHeight: true
                                        size: height
                                        color: undoButton.enabled ? "white" : "#737373"
                                    }
                                    Text {
                                        Layout.fillHeight: true
                                        Layout.fillWidth: true
                                         text: "Undo last load"
                                         color: undoButton.enabled ? "white" : "#737373"
                                         font.family: Constants.regularFontFamily
                                         font.pixelSize: 16
                                         font.weight: Font.Medium
                                         verticalAlignment: Text.AlignVCenter
                                            horizontalAlignment: Text.AlignHCenter
                                     }
                                 }

                                 enabled: emulatorLoader.item ? emulatorLoader.item.canUndoLoadSuspendPoint : false

                                 onClicked: {
                                    emulatorLoader.item.undoLoadSuspendPoint()
                                 }
                            }

                        }
                        // RowLayout {
                        //     spacing: 12
                        //     Layout.preferredHeight: 40
                        //     Layout.fillWidth: true
                        //     Button {
                        //         Layout.fillHeight: true
                        //         horizontalPadding: 12
                        //         background: Rectangle {
                        //             color: "white"
                        //             opacity: parent.pressed ? 0.16 : 0.1
                        //             radius: 4
                        //             visible: createHoverHandler.hovered && parent.enabled
                        //         }
                        //         HoverHandler {
                        //             id: createHoverHandler
                        //             cursorShape: Qt.PointingHandCursor
                        //         }
                        //         contentItem: RowLayout {
                        //             spacing: 8
                        //             FLIcon {
                        //                 id: createIcon
                        //                 icon: "undo"
                        //                 Layout.fillHeight: true
                        //                 size: height
                        //                 color: "white"
                        //             }
                        //             Text {
                        //                 Layout.fillHeight: true
                        //                 Layout.fillWidth: true
                        //                  text: "Undo last load"
                        //                  color: "white"
                        //                  font.family: Constants.regularFontFamily
                        //                  font.pixelSize: 16
                        //                  font.weight: Font.Medium
                        //                  verticalAlignment: Text.AlignVCenter
                        //                     horizontalAlignment: Text.AlignHCenter
                        //              }
                        //          }
                        //
                        //          // onClicked: {
                        //          //    emulatorLoader.item.writeSuspendPoint(suspendPointGrid.count)
                        //          // }
                        //     }
                        //     Item {
                        //         Layout.fillHeight: true
                        //         Layout.fillWidth: true
                        //     }
                        //
                        // }
                    }
                }

                populate: FLGridViewPopulateTransition {}
                add: FLGridViewAddTransition {}

                delegate: Pane {
                    id: theThing
                    required property var model
                    required property var index
                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                    padding: 8
                    background: Item {}

                    property bool showGlobalCursor: true
                    property var globalCursorProxy: contentItem

                    contentItem: FocusScope {
                        FLSuspendPointCard {
                            anchors.fill: parent
                            visible: model.has_data
                            imageUrl: theThing.model.image_url
                            dateTimeString: theThing.model.timestamp
                            index: theThing.index

                            onDeleteClicked: function() {
                                deleteSuspendPointDialog.index = index
                                deleteSuspendPointDialog.open()
                            }

                            onOverwriteClicked: function() {
                                overwriteSuspendPointDialog.index = index
                                overwriteSuspendPointDialog.open()
                            }
                        }
                        Button {
                            anchors.fill: parent
                            visible: !model.has_data
                            HoverHandler {
                                id: theHoverHandler
                                cursorShape: Qt.PointingHandCursor
                            }
                            background: Rectangle {
                                color: "white"
                                opacity: parent.pressed ? 0.08 : theHoverHandler.hovered ? 0.24 : 0.16
                                border.color: "#737373"
                                radius: 4
                            }
                            contentItem: Text {
                                color: "white"
                                text: "Create in slot " + (theThing.index + 1)
                                font.pixelSize: 15
                                font.family: Constants.regularFontFamily
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: {
                                console.log("clicked create suspend point")
                                emulatorLoader.item.writeSuspendPoint(theThing.index)
                            }
                        }
                    }
                }
            }
        }
    }
}
}