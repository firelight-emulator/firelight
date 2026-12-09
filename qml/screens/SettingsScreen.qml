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
        menuItems: ["Appearance", "Directories", "Controllers", "Achievements", "Audio / Video", "About"]
        pages: [appearanceSettings, directorySettings, controllerSettings, retroAchievementSettings, videoSettings, about]
    }

    Component {
        id: about

        AboutPage {}
    }


    Component {
        id: appearanceSettings

        AppearanceSettingsPage {
        }
    }
    Component {
        id: directorySettings

        DirectorySettings {
        }
    }
    Component {
        id: soundSettings

        SoundSettings {
        }
    }
    Component {
        id: controllerSettings

        ControllerSettings {
        }
    }
    Component {
        id: librarySettings

        LibrarySettings {
        }
    }
    Component {
        id: notificationSettings

        NotificationSettings {
        }
    }
    Component {
        id: videoSettings

        VideoSettings {
        }
    }
    Component {
        id: retroAchievementSettings

        RetroAchievementSettings {
            gameRunning: root.gameRunning
        }
    }

    Component {
        id: debugSettings

        DebugPage {
        }
    }
}