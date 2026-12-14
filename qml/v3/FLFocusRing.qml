import QtQuick

// `phase` (0 to 1) turns the colours once around the ring
ShaderEffect {
    id: control

    property real radiusPx: 0

    property real topLeftPx: radiusPx
    property real topRightPx: radiusPx
    property real bottomLeftPx: radiusPx
    property real bottomRightPx: radiusPx

    property real ringWidthPx: 2
    property real padPx: 8
    property real fillPx: 0
    property color fillColor: "transparent"
    property real phase: 0
    property color colorA: "#89c5f9"
    property color colorB: "#a78bfa"
    property color colorC: "#433173"
    property color colorD: "#8a8ade"
    property real widthPx: width
    property real heightPx: height

    blending: true
    fragmentShader: "qrc:/qt/qml/QMLFirelight/shaders/focus_ring.frag.qsb"
}
