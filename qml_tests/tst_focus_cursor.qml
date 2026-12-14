import QtQuick
import QtTest
import QMLFirelightTest

TestCase {
    name: "FocusCursorBump"

    Item {
        id: ring

        property bool blinking: false
        property bool canBump: true
        property int bumps: 0

        function bumpUp(): bool {
            return record();
        }

        function bumpDown(): bool {
            return record();
        }

        function bumpLeft(): bool {
            return record();
        }

        function bumpRight(): bool {
            return record();
        }

        function record(): bool {
            if (canBump) {
                bumps++;
            }
            return canBump;
        }
    }

    function init() {
        ring.canBump = true;
        ring.bumps = 0;
        FocusCursor.register(ring);
    }

    function cleanup() {
        FocusCursor.register(null);
    }

    function test_reportsABumpTheRingShowed() {
        compare(FocusCursor.bump(Qt.Key_Left), true);
        compare(ring.bumps, 1);
    }

    function test_reportsNoBumpWhenTheRingCannotShowOne() {
        ring.canBump = false;
        compare(FocusCursor.bump(Qt.Key_Down), false);
    }

    function test_reportsNoBumpForAKeyThatIsNotAnArrow() {
        compare(FocusCursor.bump(Qt.Key_Return), false);
        compare(ring.bumps, 0);
    }

    function test_reportsNoBumpWithoutARing() {
        FocusCursor.register(null);
        compare(FocusCursor.bump(Qt.Key_Up), false);
    }
}
