// TODO: NEEDS REVIEW
import QtQuick
import Firelight 1.0
import QMLFirelightOld as Old

FLTwoColumnPage {
    id: root
    objectName: "SettingsScreen|" + root.currentKey

    headerText: "Settings"
    routeBase: "/settings"
    contentMaxWidth: AppStyle.readableContentWidth

    model: [
        {
            "type": "page",
            "key": "directories",
            "label": "Directories",
            "page": directorySettings
        },
        {
            "type": "page",
            "key": "controllers",
            "label": "Controllers",
            "page": controllerSettings
        },
        {
            "type": "page",
            "key": "retroachievements",
            "label": "Achievements",
            "page": retroAchievementSettings
        },
        {
            "type": "page",
            "key": "about",
            "label": "About",
            "page": about
        }
    ]

    Component {
        id: directorySettings

        Old.DirectorySettings {}
    }

    Component {
        id: controllerSettings

        Old.ControllerSettings {}
    }

    Component {
        id: retroAchievementSettings

        Old.RetroAchievementSettings {
            gameRunning: EmulationService.isGameRunning
        }
    }

    Component {
        id: about

        Old.AboutPage {
            FLFocus.mode: FLFocus.Skip
        }
    }
}
