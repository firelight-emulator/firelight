pragma Singleton

import QtQuick
import Firelight 1.0

// The settings page writes these through SettingsModel. The set* functions are for the few places
// that change one from anywhere else
QtObject {
    id: root

    property SettingBinding fullscreenBinding: SettingBinding {
        key: "fullscreen"
    }
    property SettingBinding advancedBinding: SettingBinding {
        key: "show-advanced-settings"
    }
    property SettingBinding newUserBinding: SettingBinding {
        key: "show-new-user-flow"
    }

    readonly property bool fullscreen: fullscreenBinding.value === "true"
    readonly property bool showAdvancedSettings: advancedBinding.value === "true"
    readonly property bool showNewUserFlow: newUserBinding.value === "true"

    function setFullscreen(value) {
        fullscreenBinding.value = value ? "true" : "false";
    }

    function setShowAdvancedSettings(value) {
        advancedBinding.value = value ? "true" : "false";
    }

    function setShowNewUserFlow(value) {
        newUserBinding.value = value ? "true" : "false";
    }
}
