// TODO: NEEDS REVIEW
pragma Singleton
import QtQuick

Item {
    // Sizes only: color comes from Theme, and a call site never uses a literal. Tokens round to whole
    // px so text stays crisp. AppearanceSettings depends only on SettingBinding, so reading it here
    // makes no cycle
    readonly property real scale: AppearanceSettings.uiScale
    readonly property real density: AppearanceSettings.uiDensity

    // Interactive controls must never resolve below 24px (WCAG 2.5.8), whatever
    // scale/density do
    readonly property int minTarget: 24

    readonly property int fontSizeXSmall: Math.round(12 * scale)  // section labels, overlines
    readonly property int fontSizeSmall: Math.round(14 * scale)  // captions, muted/secondary labels
    readonly property int fontSizeMedium: Math.round(16 * scale)  // body / default
    readonly property int fontSizeLarge: Math.round(22 * scale)   // subtitles, section headers
    readonly property int fontSizeXLarge: Math.round(32 * scale)  // page / hero titles

    //*************************************************************
    // Fonts
    //*************************************************************
    readonly property string fontFamily: notoSansFont.name
    readonly property string symbolFontFamily: symbolsFont.name

    // TODO
    // For dense readouts. None is bundled
    readonly property string monoFontFamily: {
        const installed = Qt.fontFamilies();
        const candidates = ["Consolas", "Cascadia Mono", "Menlo", "DejaVu Sans Mono", "Courier New"];
        for (const candidate of candidates) {
            if (installed.indexOf(candidate) >= 0) {
                return candidate;
            }
        }
        return "monospace";
    }

    FontLoader {
        id: lexendFont
        source: "qrc:/fonts/lexend"
    }

    FontLoader {
        id: notoSansFont
        source: "qrc:/fonts/noto-sans"
    }

    FontLoader {
        id: symbolsFont
        source: "qrc:/fonts/symbols"
    }

    readonly property int spacingXs: Math.round(4 * scale * density)
    readonly property int spacingSm: Math.round(8 * scale * density)
    readonly property int spacingMd: Math.round(12 * scale * density)
    readonly property int spacingLg: Math.round(16 * scale * density)
    readonly property int spacingXl: Math.round(24 * scale * density)

    readonly property int controlHeight: Math.max(minTarget, Math.round(36 * scale * density))
    readonly property int rowHeight: Math.max(minTarget, Math.round(36 * scale * density))

    readonly property int iconSizeSm: Math.round(16 * scale)
    readonly property int iconSizeMd: Math.round(24 * scale)
    readonly property int iconSizeLg: Math.round(32 * scale)

    // TODO
    // Rounded tile behind a list-row icon (sidebar folder/platform chips)
    readonly property int iconChipSize: Math.round(26 * scale)

    readonly property int radiusSm: Math.round(4 * scale)
    readonly property int radiusMd: Math.round(8 * scale)
    readonly property int radiusLg: Math.round(12 * scale)

    readonly property int focusRingWidth: Math.round(3 * scale)

    readonly property int windowPadding: Math.round(36 * scale)

    readonly property int buttonHeight: Math.max(minTarget, Math.round(42 * scale * density))
    readonly property int buttonHeightCompact: Math.max(minTarget, Math.round(28 * scale * density))
    readonly property int buttonHeightJumbo: Math.max(minTarget, Math.round(46 * scale * density))
    readonly property int iconSizeButton: Math.round(28 * scale)

    readonly property int gamepadGlyphSize: Math.round(28 * scale)

    readonly property int tabBarHeight: Math.max(minTarget, Math.round(38 * scale * density))

    readonly property int textEntryFieldHeight: Math.max(minTarget, Math.round(46 * scale))

    // TODO
    // Comfortable default width for value inputs (slider/combobox) so they don't
    // collapse to their content width in a right-aligned settings slot
    readonly property int inputWidth: Math.round(280 * scale)

    readonly property int buttonStandardWidth: Math.round(200 * scale)
    readonly property int buttonStandardHeight: Math.max(minTarget, Math.round(42 * scale * density))
    readonly property int buttonTextFontSize: fontSizeMedium
    readonly property var buttonTextFontWeight: Font.DemiBold
    readonly property int buttonIconSize: iconSizeMd
    readonly property var buttonIconWeight: Font.Normal

    readonly property int listRowHeight: Math.max(minTarget, Math.round(54 * scale * density))

    readonly property int chartHeight: Math.round(120 * scale)
    readonly property int chartBarWidth: Math.max(2, Math.round(6 * scale))
    readonly property int chartBarGap: Math.max(1, Math.round(1 * scale))
    readonly property int chartPadding: spacingSm
    readonly property int chartAxisWidth: Math.round(52 * scale)

    // TODO
    // One row style, read by every row wherever it is shown, so a settings page and a menu cannot drift
    readonly property int rowLabelSize: fontSizeMedium
    readonly property var rowLabelWeight: Font.Medium
    readonly property int rowHighlightDuration: durationSnap
    // TODO
    // Breathing room under a row on a settings page; a menu row does without it
    readonly property int rowSpacerPage: Math.round(13 * scale * density)

    readonly property int reorderingLiftHeight: Math.round(10 * scale)

    //*************************************************************
    // Title Bar
    //*************************************************************
    readonly property int titleBarHeight: Math.round(60 * scale)
    // TODO
    // Banner height for the in-game quick menu
    readonly property int standardTitleBarHeight: Math.round(60 * scale)
    readonly property int titleBarPadding: Math.round(4 * scale)
    readonly property int titleBarUtilityButtonWidth: Math.round(48 * scale)
    readonly property int titleBarUtilityButtonIconSize: Math.round(10 * scale)

    readonly property int defaultPopupMinimumWidth: Math.round(240 * scale)
    readonly property int defaultDialogMinimumWidth: Math.round(500 * scale)

    // TODO
    // The dialog's scrollable content area, floored so a one-line dialog is not a sliver and
    // capped as a fraction of the window so a long one scrolls instead of growing off screen
    readonly property int dialogContentMinHeight: Math.round(100 * scale * density)
    readonly property real dialogContentMaxHeightFraction: 0.6

    //*************************************************************
    // On-screen keyboard
    //*************************************************************

    // TODO
    // A key cap is sized so the grid stays legible at any scale; width comes from the
    // available row width, height does not
    readonly property int keyboardKeyHeight: Math.max(minTarget, Math.round(46 * scale * density))
    readonly property int keyboardKeyGap: Math.round(5 * scale * density)

    readonly property real keyboardHeightFraction: 0.55

    // TODO
    // The entered-text area above the panel
    readonly property int keyboardPreviewMinHeight: Math.round(120 * scale * density)
    readonly property int keyboardPreviewFontSize: Math.round(28 * scale)

    //*************************************************************
    // Library layout
    //*************************************************************
    readonly property int sidebarWidth: Math.round(280 * scale)
    readonly property int sidebarRailWidth: Math.round(56 * scale)
    // The sidebar width below which its item labels hide
    readonly property int sidebarLabelThreshold: Math.round(64 * scale)
    readonly property int detailPanelWidth: Math.round(320 * scale)
    readonly property int readableContentWidth: Math.round(720 * scale)

    readonly property int artIconSizeSm: Math.round(48 * scale)
    readonly property int artIconSizeMd: Math.round(64 * scale)
    readonly property int artIconSizeLg: Math.round(96 * scale)

    readonly property real gameViewHeaderHeight: Math.round(40 * scale)

    //*************************************************************
    // Durations
    //*************************************************************
    readonly property int durationVeryFast: 50
    readonly property int durationFast: 80
    readonly property int durationBase: 120
    readonly property int durationSlow: 200

    readonly property int durationDimmer: 240
    // TODO
    // Near-instant crossfade for the focus cursor's tile-to-tile handoff
    readonly property int durationSnap: 40
    // TODO
    // Beat between a menu choice showing as selected and the menu closing, so
    // the selection is seen before the surface goes away
    readonly property int confirmPause: 180

    readonly property real focusBumpPeak: 5
    // TODO
    // Time a held arrow takes to carry a slider's handle across its whole track, whatever its range
    // or step
    readonly property int sliderTraverse: 1400
    // TODO
    // How long an arrow is held before a slider slides rather than stepping
    readonly property int sliderHoldDelay: 20
    // TODO
    // One full revolution of the focus ring's rotating gradient
    readonly property int durationSpin: 6600
    readonly property int easingStandard: Easing.InOutCubic

    //*************************************************************
    // Elevation
    //*************************************************************

    // A MultiEffect drop-shadow preset: normalized blur (0..1) and offset (px). Its color is
    // Theme.shadow
    readonly property real elevationBlur: 1.0
    readonly property int elevationOffset: 4

    // TODO
    // Game-tile bevel lighting: rim brighten on top-facing edges, rim darken on
    // bottom-facing edges, and how far the bevel reaches in (fraction of the tile)
    readonly property real tileTopLight: 0.12
    readonly property real tileBottomShade: 0.16
    readonly property real tileBevelDepth: 0.06

    //*************************************************************
    // Stacking layers
    //*************************************************************
    readonly property int zBase: 0
    readonly property int zDropdown: 100
    readonly property int zOverlay: 200
    readonly property int zToast: 300
    readonly property int zModal: 400
}
