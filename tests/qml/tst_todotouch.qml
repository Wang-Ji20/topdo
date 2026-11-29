import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The open todo column as the phone uses it: touch: true, with a plain Style and no panel.
// See docs/design/phone.md, "Touch".
Item {
    id: root

    // Rows: 0 Buy milk, 1 Call the bank.
    readonly property string example: "Buy milk\nCall the bank\n"
    property string path

    width: 600
    height: 800

    // No Kirigami: the phone's Style.
    Style {
        id: style

        theme: "paper"
        unit: 18
    }

    TimerModel {
        id: timerModel

        path: "/nonexistent/topdo-test/time.txt"
    }

    TodoModel {
        id: todoModel

        path: "/nonexistent/topdo-test/todo.txt"
    }

    TodoOpen {
        id: column

        anchors.fill: parent
        touch: true
        style: style
        todos: todoModel
        timer: timerModel
    }

    SignalSpy {
        id: heldSpy

        target: column
        signalName: "held"
    }

    TestCase {
        when: windowShown

        function init() {
            todoModel.foldsPath = Fixture.write("");
            root.path = Fixture.write(root.example);
            todoModel.path = root.path;
            heldSpy.clear();
            column.editing = -1;
            root.forceActiveFocus(); // the keyboard closed, as after the app starts
            waitForRendering(column); // the list lays out its rows before a test touches them
        }

        function rowItem(row: int): Item {
            return findChild(column, "todoList").itemAtIndex(row);
        }

        function input(): Item {
            return findChild(column, "input");
        }

        // The app opens on the list, not on the keyboard.
        function test_focusLeavesTheKeyboardClosed() {
            column.forceActiveFocus();
            verify(!input().activeFocus);
        }

        function test_aTapOnTheCircleTicks() {
            mouseClick(findChild(rowItem(0), "circle"));
            compare(Fixture.read(root.path), "x " + Qt.formatDate(new Date(), "yyyy-MM-dd") + " Buy milk\nCall the bank\n");
        }

        function test_aTapOnARowLeavesTheKeyboardClosed() {
            mouseClick(findChild(rowItem(0), "circle"));
            verify(!input().activeFocus);
        }

        // The row turns into a box with the whole line, in place; the input line stays empty.
        function test_aTapOnTheTextEditsInPlaceAndEnterSaves() {
            mouseClick(findChild(rowItem(1), "title"));
            compare(column.editing, 2);
            const editor = findChild(rowItem(1), "editor");
            verify(editor.visible);
            compare(editor.text, "Call the bank");
            verify(editor.activeFocus); // the keyboard opens for the edit
            compare(input().text, "");
            verify(!findChild(column, "inputMode").visible, "the input line isn't the one editing");
            keyClick(Qt.Key_End);
            for (const character of " @phone")
                keyClick(character);
            keyClick(Qt.Key_Return);
            compare(Fixture.read(root.path), "Buy milk\nCall the bank @phone\n");
            compare(column.editing, -1);
            // and closes after it: the saved row is a new delegate, so ask the window
            const focused = root.Window.window.activeFocusItem;
            verify(!focused || (focused.objectName !== "editor" && focused.objectName !== "input"), String(focused));
        }

        // The box shows the line as the file has it, tags and dates too, wrapped to the row.
        function test_theBoxHoldsTheWholeLine() {
            const long = "Read the two papers on world models before the group meeting +Research due:2026-12-08";
            root.path = Fixture.write(long + "\n");
            todoModel.path = root.path;
            waitForRendering(column);
            mouseClick(findChild(rowItem(0), "title"));
            const editor = findChild(rowItem(0), "editor");
            compare(editor.text, long);
            verify(editor.lineCount > 1, "wrapped, not cut");
        }

        function test_backCancelsAnEdit() {
            mouseClick(findChild(rowItem(1), "title"));
            keyClick(Qt.Key_X);
            keyClick(Qt.Key_Back);
            compare(column.editing, -1);
            compare(Fixture.read(root.path), root.example);
        }

        function test_holdingARowAsksForTheMenu() {
            const row = rowItem(1);
            mousePress(row);
            wait(1200);
            mouseRelease(row);
            compare(heldSpy.count, 1);
            compare(column.highlight, 1);
            compare(Fixture.read(root.path), root.example); // a hold doesn't tick
        }

        // From the menu: the keyboard opens for the new subtask, and Back drops it.
        function test_aSubtaskFromTheMenuOpensTheKeyboard() {
            column.highlight = 0;
            column.startSubtask();
            verify(input().activeFocus);
            keyClick(Qt.Key_Back);
            compare(column.subtaskOf, -1);
            compare(Fixture.read(root.path), root.example);
        }

        function test_aSwipeOverARowDoesNotDrag() {
            const row = rowItem(0);
            mousePress(row, row.width / 2, row.height / 2);
            mouseMove(row, row.width / 2, row.height * 3);
            compare(column.dragNumber, -1);
            mouseRelease(row, row.width / 2, row.height * 3);
            compare(Fixture.read(root.path), root.example);
        }
    }
}
