import QtQuick
import QtQuick.Controls
import QtTest
import Firelight 1.0

TestCase {
    id: testCase
    name: "FocusInfo"

    Item {
        id: declared

        FLFocus.showCursor: true
        FLFocus.spacing: -8
        FLFocus.holdEdges: FLFocus.Vertical
        FLFocus.actions: [
            FLAction {
                keys: [Qt.Key_Select, Qt.Key_Return]
                label: "Play"
            },
            FLAction {
                keys: [Qt.Key_Menu]
                label: "Options"
            }
        ]
    }

    Item {
        id: parentScope

        FLFocus.actions: [
            FLAction {
                keys: [Qt.Key_Return]
                modifiers: Qt.ShiftModifier
                label: "Select range"
            }
        ]

        Item {
            id: childInScope

            FLFocus.actions: [
                FLAction {
                    keys: [Qt.Key_Return]
                    label: "Play"
                }
            ]
        }
    }

    Item {
        id: undeclared
    }

    Item {
        id: setFromJs
    }

    FocusDerived {
        id: derived
    }

    property int plainButtonClicks: 0

    Button {
        id: plainButton
        onClicked: testCase.plainButtonClicks++
    }

    function test_declares_metadata_inline() {
        compare(declared.FLFocus.showCursor, true);
        compare(declared.FLFocus.spacing, -8);
        verify(declared.FLFocus.holdEdges & FLFocus.Up);
        verify(declared.FLFocus.holdEdges & FLFocus.Down);
        verify(!(declared.FLFocus.holdEdges & FLFocus.Left));
    }

    function test_declares_a_list_of_actions_inline() {
        compare(declared.FLFocus.getActionCount(), 2);
        compare(declared.FLFocus.getAction(0).label, "Play");
        compare(declared.FLFocus.getAction(1).label, "Options");
    }

    function test_separate_keys_reach_separate_actions() {
        compare(declared.FLFocus.getActionFor(Qt.Key_Select).label, "Play");
        compare(declared.FLFocus.getActionFor(Qt.Key_Return).label, "Play");
        compare(declared.FLFocus.getActionFor(Qt.Key_Menu).label, "Options");
        compare(declared.FLFocus.getActionFor(Qt.Key_Escape), null);
    }

    function test_modifiers_separate_two_actions_on_one_key() {
        compare(declared.FLFocus.getActionFor(Qt.Key_Select).label, "Play");
        compare(declared.FLFocus.getActionFor(Qt.Key_Select, Qt.ShiftModifier), null);
    }

    function test_collect_lists_a_key_once_per_set_of_modifiers() {
        const labels = declared.FLFocus.collectActions(childInScope).map(a => a.label);

        compare(labels, ["Play", "Select range"]);
    }

    function test_actions_outlive_the_binding() {
        // A second read must see the same objects, not a rebuilt list
        const first = declared.FLFocus.getAction(0);
        compare(declared.FLFocus.getAction(0), first);
        compare(declared.FLFocus.getActionFor(Qt.Key_Select), first);
    }

    function test_triggering_an_action_reaches_its_handler() {
        let fired = 0;
        const action = declared.FLFocus.getActionFor(Qt.Key_Menu);
        action.triggered.connect(function () {
            fired++;
        });

        action.trigger();

        compare(fired, 1);
    }

    function test_find_returns_null_for_an_item_that_declared_nothing() {
        compare(declared.FLFocus.find(undeclared), null);
        compare(declared.FLFocus.find(null), null);
    }

    function test_find_returns_the_attached_instance() {
        compare(declared.FLFocus.find(declared), declared.FLFocus);
    }

    // The Controls documentation lists only toggle() under Methods, so this pins that click() is reachable
    function test_a_plain_button_is_activated_by_calling_click() {
        compare(typeof plainButton.click, "function");

        plainButton.click();

        compare(testCase.plainButtonClicks, 1);
    }

    function test_a_plain_button_declares_no_actions() {
        compare(declared.FLFocus.find(plainButton), null);
    }

    function test_metadata_declared_in_a_base_reaches_derived_instances() {
        verify(declared.FLFocus.find(derived) !== null);
        compare(derived.FLFocus.showCursor, true);
        compare(derived.FLFocus.spacing, -4);
    }

    function test_metadata_can_be_created_from_js() {
        compare(declared.FLFocus.find(setFromJs), null);

        setFromJs.FLFocus.barrier = true;

        compare(setFromJs.FLFocus.barrier, true);
        verify(declared.FLFocus.find(setFromJs) !== null);
    }

    Item {
        id: cornered

        FLFocus.showCursor: true
        FLFocus.radius: 10
        FLFocus.bottomLeftRadius: 0
    }

    Rectangle {
        id: plainRect
        width: 40
        height: 40
        radius: 6
    }

    Rectangle {
        id: corneredRect
        width: 40
        height: 40
        radius: 6
        topLeftRadius: 20
    }

    function test_cornersAreUnsetUntilDeclared() {
        const info = FLFocus.find(cornered);
        verify(info !== null);

        verify(isNaN(info.topLeftRadius), "an undeclared corner did not read as unset");
        verify(isNaN(info.topRightRadius));
        verify(isNaN(info.bottomRightRadius));
        compare(info.bottomLeftRadius, 0, "a corner declared as square did not keep 0");
    }

    function test_aSquareCornerIsNotTheSameAsAnUnsetOne() {
        const info = FLFocus.find(cornered);

        verify(!isNaN(info.bottomLeftRadius), "a corner set to 0 read as unset");
        compare(info.radius, 10);
    }

    function test_cornersCanBeReadByName() {
        const info = FLFocus.find(cornered);

        compare(info["bottomLeftRadius"], info.bottomLeftRadius, "reading a corner by name gave something else");
        verify(isNaN(info["topLeftRadius"]), "reading an unset corner by name did not read as unset");
    }

    function test_anItemsOwnCornersReadByName() {
        compare(corneredRect["topLeftRadius"], 20, "a declared corner did not read back");
        compare(plainRect["topLeftRadius"], plainRect.radius, "an undeclared corner did not follow radius");
        compare(cornered["topLeftRadius"], undefined, "a plain Item claimed to have corners");
    }
}
