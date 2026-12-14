import QtQuick

Text {
    id: root

    property string name

    // For callers that already hold a codepoint, such as a dynamic `iconCode`
    property string glyph: ""

    property int size: 24

    property bool filled: true
    property int weight: Font.Light
    property int grade: 0

    text: root.glyph.length > 0 ? root.glyph : MaterialSymbols.glyph(root.name)
    color: Theme.textPrimary

    font.family: AppStyle.symbolFontFamily
    font.pixelSize: root.size
    font.variableAxes: ({
            "opsz": Math.max(20, Math.min(48, root.size)),
            "wght": root.weight,
            "FILL": root.filled ? 1 : 0,
            "GRAD": root.grade
        })

    // Native hinted glyphs: sharpest for small static UI icons. Pixel-snapped, so
    // not ideal under fractional scale/rotation. Set per-instance if that comes up
    renderType: Text.NativeRendering
    textFormat: Text.PlainText
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
}
