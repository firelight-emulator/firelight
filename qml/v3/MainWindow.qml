import QtQuick
import QtQuick.Controls
import QtQuick.Window

ApplicationWindow {
    id: root
    objectName: "MainWindow"

    property bool frameReady: false
    property real previousX: 0
    property real previousY: 0
    property real previousWidth: width
    property real previousHeight: height

    title: qsTr("Firelight")

    property int _fullscreenOverride: StartupOptions.fullscreenOverride
    readonly property bool _fullscreen: root._fullscreenOverride === -1 ? GeneralSettings.fullscreen : root._fullscreenOverride === 1

    visibility: Window.Hidden

    function _applyFullscreen() {
        root.visibility = root._fullscreen ? Window.FullScreen : Window.Windowed;
    }

    on_FullscreenChanged: {
        if (root.frameReady) {
            root._applyFullscreen();
        }
    }

    readonly property bool _savesGeometry: root.frameReady && !root._fullscreen && root.visibility === Window.Windowed

    Connections {
        target: GeneralSettings

        function onFullscreenChanged() {
            root._fullscreenOverride = -1;
        }
    }

    width: WindowGeometry.mainWindowWidth
    height: WindowGeometry.mainWindowHeight

    minimumWidth: 800
    minimumHeight: 600

    Component.onCompleted: {
        WindowFrame.setWindow(root);
        WindowFrame.setNativePosition(WindowGeometry.mainWindowX, WindowGeometry.mainWindowY);
        root.frameReady = true;
        root._applyFullscreen();
    }

    function maximize() {
        if (visibility === Window.Maximized) {
            visibility = Window.Windowed;
            WindowFrame.setNativePosition(previousX, previousY);
            WindowGeometry.mainWindowWidth = previousWidth;
            WindowGeometry.mainWindowHeight = previousHeight;
        } else {
            previousX = WindowFrame.nativeX();
            previousY = WindowFrame.nativeY();
            previousWidth = width;
            previousHeight = height;
            visibility = Window.Maximized;
        }
    }

    onHeightChanged: {
        if (root._savesGeometry) {
            WindowGeometry.mainWindowHeight = height;
        }
    }

    onWidthChanged: {
        if (root._savesGeometry) {
            WindowGeometry.mainWindowWidth = width;
        }
    }

    onXChanged: {
        if (root._savesGeometry) {
            WindowGeometry.mainWindowX = WindowFrame.nativeX();
        }
    }

    onYChanged: {
        if (root._savesGeometry) {
            WindowGeometry.mainWindowY = WindowFrame.nativeY();
        }
    }

    Item {
        anchors {
            left: parent.left
            top: parent.top
            bottom: parent.bottom
        }

        width: 6
        z: 100
        enabled: root.visibility === Window.Windowed

        HoverHandler {
            cursorShape: Qt.SizeHorCursor
        }

        DragHandler {
            target: null
            onActiveChanged: if (active)
                root.startSystemResize(Qt.LeftEdge)
        }
    }
    Item {
        anchors {
            right: parent.right
            top: parent.top
            bottom: parent.bottom
        }

        width: 6
        z: 100
        enabled: root.visibility === Window.Windowed

        HoverHandler {
            cursorShape: Qt.SizeHorCursor
        }

        DragHandler {
            target: null
            onActiveChanged: if (active)
                root.startSystemResize(Qt.RightEdge)
        }
    }
    Item {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        height: 6
        z: 100
        enabled: root.visibility === Window.Windowed

        HoverHandler {
            cursorShape: Qt.SizeVerCursor
        }

        DragHandler {
            target: null
            onActiveChanged: if (active)
                root.startSystemResize(Qt.BottomEdge)
        }
    }
    Item {
        anchors {
            left: parent.left
            bottom: parent.bottom
        }

        width: 12
        height: 12
        z: 100
        enabled: root.visibility === Window.Windowed

        HoverHandler {
            cursorShape: Qt.SizeBDiagCursor
        }

        DragHandler {
            target: null
            onActiveChanged: if (active)
                root.startSystemResize(Qt.LeftEdge | Qt.BottomEdge)
        }
    }
    Item {
        anchors {
            right: parent.right
            bottom: parent.bottom
        }

        width: 12
        height: 12
        z: 100
        enabled: root.visibility === Window.Windowed

        HoverHandler {
            cursorShape: Qt.SizeFDiagCursor
        }

        DragHandler {
            target: null
            onActiveChanged: if (active)
                root.startSystemResize(Qt.RightEdge | Qt.BottomEdge)
        }
    }
}
