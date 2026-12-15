import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: root

    property bool gameRunning: false
    property bool movingDown: true
    property string section

    Component.onCompleted: {
        sectionChanged();
    }

    background: Item{}
    horizontalPadding: AppStyle.windowPadding
    verticalPadding: 16

    FLTwoColumnMenu {
        // KeyNavigation.up: closeButton
        // anchors.bottom: parent.bottom
        // anchors.left: parent.left
        // anchors.leftMargin: 40
        // anchors.right: parent.right
        // anchors.rightMargin: 40
        // anchors.top: headerBar.bottom
        anchors.fill: parent
        menuItems: ["Directories", "Controllers", "Achievements", "About"]
        pages: [directorySettings, controllerSettings, retroAchievementSettings, about]
    }

    Component {
        id: about

        AboutPage {}
    }


    Component {
        id: directorySettings

        DirectorySettings {
        }
    }
    Component {
        id: controllerSettings

        ControllerSettings {
        }
    }
    Component {
        id: retroAchievementSettings

        RetroAchievementSettings {
            gameRunning: root.gameRunning
        }
    }
}