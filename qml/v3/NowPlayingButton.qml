import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Firelight 1.0

import "utils.js" as Utils

FLButton {
    objectName: "NowPlayingTile|" + nowPlayingEntry.name
    canInteract: EmulationService.isGameRunning

    LibraryEntry {
        id: nowPlayingEntry
        visible: false
        entryId: EmulationService.currentEntryId
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: AppStyle.spacingMd
        spacing: AppStyle.spacingMd

        Image {
            Layout.fillHeight: true
            Layout.preferredWidth: height
            sourceSize.width: 128
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            visible: EmulationService.isGameRunning
            source: EmulationService.isGameRunning ? nowPlayingEntry.icon1x1SourceUrl : ""
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: EmulationService.isGameRunning ? nowPlayingEntry.name : qsTr("You're not currently playing anything")
            color: Theme.textPrimary
            font.family: AppStyle.fontFamily
            font.pixelSize: AppStyle.fontSizeMedium
            font.weight: EmulationService.isGameRunning ? Font.Medium : Font.Normal
            horizontalAlignment: EmulationService.isGameRunning ? Text.AlignLeft : Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    Text {
        property var playtimeSeconds: 0
        anchors.margins: AppStyle.spacingMd
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        visible: EmulationService.isGameRunning

        Timer {
            interval: 1000
            running: EmulationService.isGameRunning

            repeat: true
            onTriggered: {
                parent.playtimeSeconds = EmulationService.getSecondsSinceStart();
            }
        }

        text: Utils.formatSecondsHHMMSS(playtimeSeconds)
        color: Theme.textMuted
        font.family: AppStyle.fontFamily
        font.pixelSize: AppStyle.fontSizeSmall
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}