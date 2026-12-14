pragma Singleton

import QtQuick

QtObject {
    function toUrl(pathOrUrl: string): string {
        if (!pathOrUrl) {
            return "";
        }
        if (pathOrUrl.indexOf("://") >= 0) {
            return pathOrUrl;
        }
        return "file:///" + pathOrUrl.replace(/\\/g, "/");
    }

    function formatPlayTime(seconds) {
        var h = Math.floor(seconds / 3600);
        var m = Math.round((seconds % 3600) / 60);
        if (h > 0) {
            return h + "h " + m + "m";
        }
        if (m > 0) {
            return m + "m";
        }
        return "<1m";
    }

    function formatLastPlayed(millis) {
        if (!millis || millis <= 0) {
            return "";
        }
        return "Last played " + Qt.formatDateTime(new Date(millis), "MMM d, yyyy");
    }
}
