import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The open todo column, driven with keys through the whole panel, on a real todo file.
// See docs/design/widget.md, "Panel: an expanded card".
Item {
    id: root

    // The example in docs/design/format.md. Rows, by project: 1 Call the bank, 2 Buy milk,
    // 3 Plan trip, 5 Book hotel, 6 Write report; done: 4 Book flight, 7 Renew passport.
    readonly property string example: "(A) Call the bank @phone due:2026-11-21\nBuy milk\nPlan trip +Holiday id:1\nx 2026-11-20 Book flight +Holiday p:1\nBook hotel +Holiday p:1\n2026-11-18 Write report +Work\nx 2026-11-19 Renew passport pri:B\n"
    property string path

    width: 1400
    height: 900

    DeadlineModel {
        id: deadlineModel

        path: "/nonexistent/topdo-test/ddl.txt"
    }

    TimerModel {
        id: timerModel

        path: "/nonexistent/topdo-test/time.txt"
    }

    TodoModel {
        id: todoModel

        path: "/nonexistent/topdo-test/todo.txt"
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
    }

    FakeDay {
        id: fakeDay
    }

    SignalSpy {
        id: closeSpy

        target: panel
        signalName: "closeRequested"
    }

    // Takes the keyboard focus, as another window does while the panel is hidden.
    Item {
        id: elsewhere

        focus: false
    }

    Panel {
        id: panel

        width: implicitWidth
        height: implicitHeight
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
        fullHeight: 800
    }

    TestCase {
        function init() {
            mouseMove(root, root.width - 1, root.height - 1); // out of the list: hover moves the highlight
            todoModel.foldsPath = Fixture.write(""); // no folds, and none kept from another test
            root.path = Fixture.write(root.example);
            todoModel.path = root.path;
            todoModel.showDone = false;
            todoModel.showEarlierDone = false;
            todoModel.showLater = false;
            panel.notice = ""; // a notice from the test before
            panel.open(-1);
            panel.forceActiveFocus();
            keyClick(Qt.Key_1); // open the todo column
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        function file(): string {
            return Fixture.read(root.path);
        }

        function rows(): int {
            return todoModel.rowCount();
        }

        function column(): var {
            return findChild(panel, "todoOpen");
        }

        function hint(): string {
            return findChild(panel, "hintLine").text;
        }

        // Ctrl+C copies the highlighted todo's title, Ctrl+Shift+C its line; pasting into the input
        // line reads the clipboard back. See docs/design/interaction.md, "Copying text".
        function test_ctrlCCopiesTheHighlightedTodo() {
            const input = findChild(panel, "input");
            keyClick(Qt.Key_C, Qt.ControlModifier); // (A) Call the bank
            keyClick(Qt.Key_V, Qt.ControlModifier);
            compare(input.text, "Call the bank");
            input.text = "";
            keyClick(Qt.Key_C, Qt.ControlModifier | Qt.ShiftModifier);
            keyClick(Qt.Key_V, Qt.ControlModifier);
            compare(input.text, "(A) Call the bank @phone due:2026-11-21");
        }

        function test_ctrlCCopiesTheSelectionWhenThereIsOne() {
            const input = findChild(panel, "input");
            type("milk tea");
            input.select(0, 4);
            keyClick(Qt.Key_C, Qt.ControlModifier);
            input.text = "";
            keyClick(Qt.Key_V, Qt.ControlModifier);
            compare(input.text, "milk");
        }

        // The pin keeps the panel open; Esc on the overview still closes it.
        // See docs/design/interaction.md, "The pin".
        function test_pinTogglesAndEscStillCloses() {
            panel.pinned = false;
            keyClick(Qt.Key_P, Qt.ControlModifier);
            compare(panel.pinned, true, "Ctrl+P pins, even from the open todo column");
            mouseClick(findChild(panel, "pin"));
            compare(panel.pinned, false, "a click on the pin unpins");
            mouseClick(findChild(panel, "pin"));
            closeSpy.clear();
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_Escape);
            compare(closeSpy.count, 1, "Esc on the overview closes a pinned panel too");
            panel.pinned = false;
        }

        // Opened again within 5 minutes, the panel is as it was left; later, it is the overview.
        // See docs/design/interaction.md, "Opening again".
        function test_openingAgainKeepsThePlaceForFiveMinutes() {
            const minute = 60 * 1000;
            type("Book");
            panel.hidden(10 * minute);
            elsewhere.forceActiveFocus();
            panel.shown(14 * minute);
            compare(panel.openColumn, 0);
            compare(findChild(panel, "input").text, "Book");
            type("s");
            compare(findChild(panel, "input").text, "Books", "the input has the focus again");

            panel.hidden(20 * minute);
            panel.shown(26 * minute);
            compare(panel.openColumn, -1, "after 5 minutes, the overview");
            compare(panel.focusColumn, 0);
        }

        // With text typed, the arrows belong to the text field. See docs/design/interaction.md,
        // "Keys in the input line".
        function test_shiftArrowsSelectTypedText() {
            type("abc");
            keyClick(Qt.Key_Left, Qt.ShiftModifier);
            keyClick(Qt.Key_Left, Qt.ShiftModifier);
            compare(findChild(panel, "input").selectedText, "bc");
            compare(panel.openColumn, 0);
        }

        function test_ctrlArrowsJumpAWord() {
            type("pay rent");
            keyClick(Qt.Key_Left, Qt.ControlModifier);
            compare(findChild(panel, "input").cursorPosition, 4);
            compare(panel.openColumn, 0);
        }

        function test_arrowsAtEitherEndStayInTheColumn() {
            type("ab");
            keyClick(Qt.Key_Right);
            compare(panel.openColumn, 0);
            keyClick(Qt.Key_Left);
            keyClick(Qt.Key_Left);
            keyClick(Qt.Key_Left);
            compare(findChild(panel, "input").cursorPosition, 0);
            compare(panel.openColumn, 0);
        }

        function test_ctrlZUndoesTypingBeforeARemoval() {
            keyClick(Qt.Key_Delete, Qt.ShiftModifier); // removes Call the bank
            const removed = file();
            type("ab");
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(findChild(panel, "input").text, "", "the typing is undone");
            compare(file(), removed, "the removal stays");
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(file(), root.example);
        }

        // The hint line shows the keys of the top layer. See docs/design/interaction.md.
        function test_hintLineFollowsTheTopLayer() {
            verify(hint().startsWith("↵ tick"), hint());
            keyClick(Qt.Key_E, Qt.ControlModifier);
            verify(hint().startsWith("↵  save"), hint());
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_Return, Qt.ShiftModifier);
            verify(hint().startsWith("↵  add subtask"), hint());
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => hint().startsWith("↵ save"));
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_Escape);
            compare(panel.openColumn, -1);
            verify(hint().startsWith("← →  pick"), hint());
            keyClick(Qt.Key_2);
            verify(hint().startsWith("⇞ ⇟  views"), hint());
            keyClick(Qt.Key_Tab);
            verify(hint().startsWith("↵ add   ↑↓ pick"), hint());
        }

        function test_typingFilters() {
            type("BOOK");
            compare(todoModel.filter, "BOOK");
            compare(rows(), 2, "Book flight (done) and Book hotel");
            keyClick(Qt.Key_Escape);
            compare(todoModel.filter, "", "Esc clears the input first");
            compare(panel.openColumn, 0);
        }

        // Every typed word must match; +word a project only. See docs/design/widget.md, "Todo".
        function test_typingFiltersByEveryWord() {
            type("trip +hol");
            compare(rows(), 1, "Plan trip");
            const list = findChild(panel, "todoList");
            tryVerify(() => list.itemAtIndex(0) !== null && findChild(list.itemAtIndex(0), "title").text === "Plan <u>trip</u>");
        }

        function test_enterTicksTheHighlightedTodo() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_Return);
            verify(/\nx \d{4}-\d{2}-\d{2} Buy milk\n/.test(file()), file());
        }

        function test_enterOnTheAddRowAdds() {
            type("Pay rent");
            compare(rows(), 0);
            keyClick(Qt.Key_Return);
            compare(file(), root.example + "Pay rent\n");
            compare(todoModel.filter, "", "the input is cleared");
        }

        function test_ctrlEnterAddsDespiteMatches() {
            type("Buy");
            compare(rows(), 1);
            keyClick(Qt.Key_Return, Qt.ControlModifier);
            compare(file(), root.example + "Buy\n", "added, and nothing was ticked");
        }

        function test_ctrlEEditsAndEnterSaves() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_E, Qt.ControlModifier);
            compare(column().editing >= 0, true);
            for (let i = 0; i < 4; ++i) {
                keyClick(Qt.Key_Backspace);
            }
            type("eggs");
            keyClick(Qt.Key_Return);
            compare(column().editing, -1);
            verify(file().includes("\nBuy eggs\n"), file());
        }

        // The edit box shows the user's words; the tags that tie todos come back on save.
        // See docs/design/format.md, rule 12.
        function test_editLeavesOutTheTagsThatTieTodos() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip +Holiday id:1
            keyClick(Qt.Key_E, Qt.ControlModifier);
            compare(findChild(panel, "input").text, "Plan trip +Holiday");
            type(" now");
            keyClick(Qt.Key_Return);
            verify(file().includes("\nPlan trip +Holiday now id:1\n"), file());
        }

        // Ctrl+1 to Ctrl+3 set a priority, Ctrl+0 clears it, in the list and the detail page.
        function test_ctrlDigitsSetThePriority() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_2, Qt.ControlModifier);
            verify(file().includes("\n(B) Buy milk\n"), file());
            compare(panel.openColumn, 0, "Ctrl+2 doesn't switch columns");
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            keyClick(Qt.Key_0, Qt.ControlModifier);
            verify(file().includes("\nBuy milk\n"), file());
        }

        // An open todo's priority shows before its title. See docs/design/widget.md, "Todo".
        function test_priorityShowsBeforeTheTitle() {
            const list = findChild(panel, "todoList");
            tryVerify(() => list.itemAtIndex(1) !== null);
            compare(findChild(list.itemAtIndex(0), "priority").text, "A"); // (A) Call the bank
            compare(findChild(list.itemAtIndex(1), "priority").text, "", "Buy milk has none");
        }

        // While an edit is under way the list stays as it was: the highlight on the edited todo,
        // and no words underlined, since the input doesn't filter.
        function test_anEditKeepsTheHighlightAndMarksNothing() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Book hotel, under Plan trip
            const at = findChild(panel, "todoOpen").highlight;
            keyClick(Qt.Key_E, Qt.ControlModifier);
            compare(findChild(panel, "todoOpen").highlight, at);
            const list = findChild(panel, "todoList");
            for (let row = 0; row < list.count; ++row) {
                const item = list.itemAtIndex(row);
                verify(!item || !findChild(item, "title").text.includes("<u>"), `row ${row}`);
            }
        }

        function test_escapeCancelsAnEdit() {
            keyClick(Qt.Key_E, Qt.ControlModifier);
            type("!!");
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 0, "no switching columns in the middle of an edit");
            keyClick(Qt.Key_Escape);
            compare(column().editing, -1);
            compare(file(), root.example);
            keyClick(Qt.Key_Escape);
            compare(panel.openColumn, -1, "then Esc goes back to the overview");
        }

        function test_shiftEnterAddsASubtask() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip
            keyClick(Qt.Key_Return, Qt.ShiftModifier);
            compare(column().subtaskOf >= 0, true);
            type("Pack");
            compare(todoModel.filter, "", "a new subtask doesn't filter");
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 0, "no switching columns in the middle of a new subtask");
            keyClick(Qt.Key_Return);
            compare(column().subtaskOf, -1);
            verify(file().includes("Book hotel +Holiday p:1\nPack p:1\n"), file());
        }

        function test_escapeCancelsASubtask() {
            keyClick(Qt.Key_Return, Qt.ShiftModifier);
            type("Pack");
            keyClick(Qt.Key_Escape);
            compare(column().subtaskOf, -1);
            compare(file(), root.example);
        }

        function test_shiftDeleteRemovesWithSubtasks() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip
            keyClick(Qt.Key_Delete, Qt.ShiftModifier);
            verify(!file().includes("Plan trip"), file());
            verify(!file().includes("Book hotel"), file());
            verify(file().includes("Write report"), file());
        }

        function test_shiftBackspaceRemovesOnlyWithAnEmptyInput() {
            keyClick(Qt.Key_Backspace, Qt.ShiftModifier); // Call the bank
            verify(!file().includes("Call the bank"), file());
            type("Wr");
            keyClick(Qt.Key_Backspace, Qt.ShiftModifier);
            compare(todoModel.filter, "W", "with text, it deletes a character");
            verify(file().includes("Write report"), file());
        }

        function test_ctrlZUndoesARemoval() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip
            keyClick(Qt.Key_Delete, Qt.ShiftModifier);
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(file(), root.example);
        }

        function test_ctrlTPlansForTodayAndBack() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_T, Qt.ControlModifier);
            const day = Qt.formatDate(new Date(), "yyyy-MM-dd");
            verify(file().includes(`\nBuy milk today:${day}\n`), file());
            compare(todoModel.todayTodos.map(todo => todo.title), ["Buy milk"]);
            keyClick(Qt.Key_T, Qt.ControlModifier);
            compare(file(), root.example);
        }

        function test_ctrlWAndCtrlMSortTheTodo() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_W, Qt.ControlModifier);
            verify(file().includes("\nBuy milk @waiting\n"), file());
            keyClick(Qt.Key_W, Qt.ControlModifier);
            keyClick(Qt.Key_M, Qt.ControlModifier);
            verify(file().includes("\nBuy milk @someday\n"), file());
            keyClick(Qt.Key_M, Qt.ControlModifier);
            compare(file(), root.example);
        }

        function test_ctrlLeftFoldsSubtasksThenTheGroup() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip
            keyClick(Qt.Key_Left, Qt.ControlModifier);
            compare(rows(), 4, "Book hotel is hidden");
            compare(panel.openColumn, 0, "Ctrl+← doesn't switch columns");
            keyClick(Qt.Key_Left, Qt.ControlModifier);
            compare(rows(), 4, "Holiday is one line");
            compare(todoModel.foldedGroups, ["Holiday"]);
            keyClick(Qt.Key_Return); // on the group line: unfolds it
            compare(todoModel.foldedGroups, []);
            keyClick(Qt.Key_Right, Qt.ControlModifier);
            compare(rows(), 5);
            compare(file(), root.example, "folding never touches the file");
        }

        // Pairs of rows or group headings that cover each other in the list.
        function overlaps(): list<string> {
            const list = findChild(panel, "todoList");
            const items = list.contentItem.children.filter(item => item.visible && item.height > 0 && item.objectName !== "dropLine");
            items.sort((a, b) => a.y - b.y);
            const found = [];
            for (let i = 1; i < items.length; ++i) {
                const above = items[i - 1];
                if (items[i].y < above.y + above.height - 0.5) {
                    found.push(`${above.title ?? above.section} / ${items[i].title ?? items[i].section}`);
                }
            }
            return found;
        }

        // A heading hidden while typing, after a fold, came back over the first row.
        function test_headingsNeverCoverRows() {
            const steps = [() => todoModel.setGroupFolded("Holiday", true), () => todoModel.setGroupFolded("Holiday", false), () => type("x"), () => keyClick(Qt.Key_Backspace), () => todoModel.setGroupFolded("Holiday", true), () => keyClick(Qt.Key_H, Qt.ControlModifier), () => type("b"), () => keyClick(Qt.Key_Backspace), () => todoModel.setGroupFolded("Holiday", false)];
            steps.forEach((step, i) => {
                step();
                waitForRendering(panel);
                compare(overlaps(), [], `after step ${i}`);
            });
        }

        function test_typingShowsFoldedMatches() {
            todoModel.setGroupFolded("Holiday", true);
            type("hotel");
            compare(rows(), 1);
        }

        function test_aClickOnTheChevronFolds() {
            const list = findChild(panel, "todoList");
            tryVerify(() => list.itemAtIndex(2) !== null);
            mouseClick(findChild(list.itemAtIndex(2), "chevron")); // ▾ of Plan trip
            compare(rows(), 4);
            compare(file(), root.example, "and doesn't tick");
        }

        // Ctrl+H shows the todos done in the last 14 days; the earlier ones fold into a row of
        // their own. Dates from today, so the test doesn't age. See docs/design/widget.md, "Todo".
        function test_ctrlHShowsRecentDoneTodos() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            root.path = Fixture.write(`Open\nx ${today} Fresh\nx 2000-01-01 Old\n`);
            todoModel.path = root.path;
            const earlier = findChild(panel, "earlierDoneRow");
            compare(rows(), 1);
            verify(!earlier.visible, "no earlier row while done todos are hidden");
            keyClick(Qt.Key_H, Qt.ControlModifier);
            compare(rows(), 2, "Open and Fresh");
            verify(earlier.visible);
            compare(earlier.text, "▸ 1 done earlier");
            mouseClick(earlier);
            compare(rows(), 3, "and Old");
            compare(earlier.text, "▾ 1 done earlier");
            mouseClick(earlier);
            keyClick(Qt.Key_H, Qt.ControlModifier);
            type("old");
            compare(rows(), 1, "typed text finds an earlier done todo");
        }

        // docs/design/recurring.md: a later todo folds away; Ctrl+L or a click on the later row
        // shows it; Enter on a repeating todo writes its copy, later again.
        function test_laterTodosAndRepeats() {
            root.path = Fixture.write("Mop t:2000-01-02 rec:+1w\nCall t:2099-01-01\n");
            todoModel.path = root.path;
            compare(rows(), 1, "Call is later");
            const later = findChild(panel, "laterRow");
            verify(later.visible);
            compare(later.text, "▸ 1 later");
            keyClick(Qt.Key_L, Qt.ControlModifier);
            compare(rows(), 2);
            mouseClick(later);
            compare(rows(), 1);
            keyClick(Qt.Key_Return); // ticks Mop
            verify(/^x \d{4}-\d{2}-\d{2} Mop t:2000-01-02 rec:\+1w\nMop t:\d{4}-\d{2}-\d{2} rec:\+1w\nCall/.test(file()), file());
            compare(rows(), 0, "the copy is later");
            compare(later.text, "▸ 2 later");
        }

        function test_arrowsSwitchColumnsOnlyWithAnEmptyInput() {
            type("ab");
            keyClick(Qt.Key_Left);
            keyClick(Qt.Key_Left);
            keyClick(Qt.Key_Left);
            compare(panel.openColumn, 0, "with text, the arrows move the cursor");
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_Right);
            compare(panel.openColumn, 1);
        }

        function test_altDownMovesAndTheHighlightFollows() {
            keyClick(Qt.Key_Down, Qt.AltModifier); // Call the bank, after Buy milk
            verify(file().startsWith("Buy milk\n(A) Call the bank"), file());
            keyClick(Qt.Key_Return);
            verify(/^Buy milk\nx \d{4}-\d{2}-\d{2} Call the bank/.test(file()), file());
        }

        function test_altRightNestsAndAltLeftUndoes() {
            keyClick(Qt.Key_Down); // Buy milk
            keyClick(Qt.Key_Right, Qt.AltModifier);
            verify(file().startsWith("(A) Call the bank @phone due:2026-11-21 id:2\nBuy milk p:2\n"), file());
            compare(panel.openColumn, 0, "Alt+→ doesn't switch columns");
            keyClick(Qt.Key_Left, Qt.AltModifier);
            compare(file(), root.example.replace("due:2026-11-21", "due:2026-11-21 id:2"));
        }

        function test_altUpOnAFirstTodoChangesNothing() {
            keyClick(Qt.Key_Up, Qt.AltModifier);
            compare(file(), root.example);
        }

        // Drags row `from` to the upper (or lower, with `below`) part of row `to`, `levels`
        // indents to the right (negative: left). Stops before the release with `hold`.
        function drag(from: int, to: int, below: bool, levels: int, hold: bool) {
            const list = findChild(panel, "todoList");
            const column = findChild(panel, "todoOpen");
            tryVerify(() => list.itemAtIndex(from) !== null && list.itemAtIndex(to) !== null);
            const source = list.itemAtIndex(from);
            const target = list.itemAtIndex(to);
            const start = Qt.point(source.width / 2, source.height / 2);
            const end = target.mapToItem(source, target.width / 2 + levels * column.indent, target.height * (below ? 0.8 : 0.2));
            mousePress(source, start.x, start.y);
            mouseMove(source, start.x, start.y + 10, -1, Qt.LeftButton);
            mouseMove(source, end.x, end.y, -1, Qt.LeftButton);
            if (!hold) {
                mouseRelease(source, end.x, end.y);
            }
            return source;
        }

        function test_dragUpReorders() {
            drag(1, 0, false, 0, false); // Buy milk above Call the bank
            verify(file().startsWith("Buy milk\n(A) Call the bank"), file());
        }

        function test_dragRightNests() {
            drag(4, 3, true, 1, false); // Write report under Plan trip, after Book hotel
            verify(file().includes("\nBook hotel +Holiday p:1\n2026-11-18 Write report +Work p:1\n"), file());
        }

        function test_dragIntoAGroupTakesItsProject() {
            drag(1, 2, false, 0, false); // Buy milk to the top of Holiday
            verify(file().includes("\nBuy milk +Holiday\nPlan trip +Holiday id:1\n"), file());
        }

        function test_escapeCancelsADrag() {
            const source = drag(1, 0, false, 0, true);
            keyClick(Qt.Key_Escape);
            mouseRelease(source, 1, 1);
            compare(file(), root.example);
            compare(panel.openColumn, 0, "Esc ended the drag, not the column");
        }

        // Regression: the drop line was drawn in the list's coordinates, not its content's, so in
        // a scrolled list it sat as far below the pointer as the list had scrolled.
        function test_dropLineFollowsAScrolledList() {
            let lines = "";
            for (let i = 1; i <= 80; ++i) {
                lines += `Todo ${i}\n`;
            }
            root.path = Fixture.write(lines);
            todoModel.path = root.path;
            const list = findChild(panel, "todoList");
            list.positionViewAtIndex(60, ListView.Beginning);
            tryVerify(() => list.itemAtIndex(62) !== null);
            verify(list.contentY > 0);
            const source = list.itemAtIndex(62);
            mousePress(source, source.width / 2, source.height / 2);
            mouseMove(source, source.width / 2, source.height / 2 + 10, -1, Qt.LeftButton);
            mouseMove(source, source.width / 2, source.height * 1.8, -1, Qt.LeftButton);
            const line = findChild(panel, "dropLine");
            verify(line.visible);
            const pointer = source.mapToItem(list, 0, source.height * 1.8).y;
            const drawn = line.mapToItem(list, 0, line.height / 2).y;
            verify(Math.abs(drawn - pointer) < source.height, `line at ${drawn}, pointer at ${pointer}`);
            keyClick(Qt.Key_Escape);
            mouseRelease(source, 1, 1);
        }

        function test_clickSelectsAndOnlyCircleTicks() {
            const column = findChild(panel, "todoOpen");
            const list = findChild(panel, "todoList");
            tryVerify(() => list.itemAtIndex(2) !== null);
            const row0 = list.itemAtIndex(0);
            const row1 = list.itemAtIndex(1);
            const row2 = list.itemAtIndex(2);
            // Hovering does not steal the persistent selection.
            mouseMove(row2, row2.width / 2, row2.height / 2);
            compare(column.highlight, 0, "hover keeps selection on row 0");
            // Clicking the title selects persistently without ticking.
            mouseClick(findChild(row1, "title"));
            compare(column.highlight, 1, "click selects row 1");
            compare(file(), root.example, "clicking the row did not tick it");
            // Moving the pointer away keeps row 1 selected.
            mouseMove(row0, row0.width / 2, row0.height / 2);
            compare(column.highlight, 1, "selection persists after moving pointer away");
            // Clicking the circle ticks the todo.
            mouseClick(findChild(row1, "circle"));
            verify(/\nx \d{4}-\d{2}-\d{2} Buy milk\n/.test(file()), file());
        }

        function test_doubleClickOpensDetailAndEscReturns() {
            const column = findChild(panel, "todoOpen");
            const list = findChild(panel, "todoList");
            tryVerify(() => list.itemAtIndex(2) !== null);
            const planRow = list.itemAtIndex(2); // Plan trip (#3)
            mouseDoubleClickSequence(findChild(planRow, "title"));
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            compare(column.detailNumber, 3);
            compare(findChild(panel, "detailTitle").text, "Plan trip");
            // Esc closes the detail page without leaving the Todo column.
            keyClick(Qt.Key_Escape);
            tryVerify(() => findChild(panel, "todoDetail") === null);
            compare(column.detailNumber, -1);
            compare(panel.openColumn, 0);
            compare(column.highlight, 2, "selection stayed on Plan trip");
        }

        // Esc goes back along the details it came through. See docs/design/interaction.md.
        function test_escGoesBackAlongTheDetails() {
            const column = findChild(panel, "todoOpen");
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip (#3)
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            findChild(panel, "todoDetail").opened(5); // its subtask Book hotel
            tryCompare(findChild(panel, "detailTitle"), "text", "Book hotel");
            keyClick(Qt.Key_Escape);
            compare(column.detailNumber, 3, "back to Plan trip");
            tryCompare(findChild(panel, "detailTitle"), "text", "Plan trip");
            keyClick(Qt.Key_Escape);
            tryVerify(() => findChild(panel, "todoDetail") === null);
            compare(panel.openColumn, 0);
        }

        // The detail page's text can be selected and copied; Esc from it still steps back one
        // layer. See docs/design/interaction.md, "Copying text".
        function test_detailTextCanBeSelectedAndCopied() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip (#3)
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            const title = findChild(panel, "detailTitle");
            waitForRendering(title);
            mouseDrag(title, 1, title.height / 2, title.width, 0);
            verify(title.selectedText !== "", "the mouse selects the title");
            title.select(0, 4);
            keyClick(Qt.Key_C, Qt.ControlModifier);
            keyClick(Qt.Key_Escape);
            tryVerify(() => findChild(panel, "todoDetail") === null);
            compare(panel.openColumn, 0, "Esc leaves the detail, not the column");
            keyClick(Qt.Key_V, Qt.ControlModifier);
            compare(findChild(panel, "input").text, "Plan");
        }

        // The detail page says each thing once: no preview until the text changes, and a plan for
        // today in its action only. See docs/design/todo-detail.md.
        function test_detailSaysEachThingOnce() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip (#3)
            keyClick(Qt.Key_T, Qt.ControlModifier); // for today
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            const detail = findChild(panel, "todoDetail");
            const edit = findChild(detail, "detailEditInput");
            compare(edit.reads, false, "no preview of the unchanged text");
            verify(!detail.fields.some(field => field.label === "PLANNED"), "today's plan shows in its action");
            findChild(edit, "input").text = "Plan a trip +Holiday";
            compare(edit.reads, true, "a preview once the text changes");
        }

        function test_ctrlODetailEditsActionsAndSubtasks() {
            const column = findChild(panel, "todoOpen");
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip (#3)
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryVerify(() => findChild(panel, "todoDetail") !== null);
            const detail = findChild(panel, "todoDetail");
            waitForRendering(detail);
            compare(column.detailNumber, 3);

            // Toggle planned, waiting, someday via clickable pills.
            mouseClick(findChild(detail, "actionPlanned"));
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            verify(file().includes(`Plan trip +Holiday id:1 today:${today}`), file());
            mouseClick(findChild(detail, "actionWaiting"));
            verify(file().includes("@waiting"), file());
            mouseClick(findChild(detail, "actionSomeday"));
            verify(file().includes("@someday"), file());

            // Click the detail circle to toggle done and back.
            mouseClick(findChild(detail, "detailCircle"));
            verify(/\nx \d{4}-\d{2}-\d{2} Plan trip /.test(file()), file());
            mouseClick(findChild(detail, "detailCircle"));
            verify(!/\nx \d{4}-\d{2}-\d{2} Plan trip /.test(file()), file());

            // Edit the todo text in the detail page's input line.
            const editBox = findChild(findChild(detail, "detailEditInput"), "input");
            editBox.forceActiveFocus();
            editBox.selectAll();
            type("Plan summer trip +Holiday id:1");
            keyClick(Qt.Key_Return);
            verify(file().includes(`Plan summer trip +Holiday id:1 today:${today}\n`), file()); // the edit keeps the plan
            compare(findChild(detail, "detailTitle").text, "Plan summer trip");

            // Add a subtask from the detail page.
            const subBox = findChild(findChild(detail, "detailSubtaskInput"), "input");
            subBox.forceActiveFocus();
            type("Pack bags");
            keyClick(Qt.Key_Return);
            verify(file().includes("Pack bags p:1\n"), file());

            // Click ← back to return to the list.
            mouseClick(findChild(detail, "detailBack"));
            tryVerify(() => findChild(panel, "todoDetail") === null);
            compare(panel.openColumn, 0);
        }

        // Regression: every edit reset the model, and the list jumped back to its top.
        function test_tickingKeepsTheScrollPosition() {
            let lines = "";
            for (let i = 1; i <= 80; ++i) {
                lines += `Todo ${i}\n`;
            }
            root.path = Fixture.write(lines);
            todoModel.path = root.path;
            const list = findChild(panel, "todoList");
            for (let i = 0; i < 60; ++i) {
                keyClick(Qt.Key_Down);
            }
            const scrolled = list.contentY;
            verify(scrolled > 0, "the highlight scrolled the list");
            keyClick(Qt.Key_Return);
            compare(rows(), 79, "the ticked todo left the list");
            compare(list.contentY, scrolled);
            keyClick(Qt.Key_H, Qt.ControlModifier);
            compare(list.contentY, scrolled, "showing the done todo again keeps it too");
        }

        function test_pageKeysMoveAPage() {
            let lines = "";
            for (let i = 1; i <= 80; ++i) {
                lines += `Todo ${i}\n`;
            }
            root.path = Fixture.write(lines);
            todoModel.path = root.path;
            const list = findChild(panel, "todoList");
            const column = list.parent.parent;
            // The view reports its new rows on its next layout, as a user's key press always finds.
            tryVerify(() => column.rowCount === 80 && list.itemAtIndex(0) !== null);
            const page = Math.floor(list.height / list.itemAtIndex(0).height) - 1;
            keyClick(Qt.Key_PageDown);
            compare(column.highlight, page, "a page down: as many rows as fit, less one");
            verify(page > 1);
            keyClick(Qt.Key_PageDown);
            compare(column.highlight, 2 * page);
            verify(list.contentY > 0, "the list scrolled with it");
            for (let i = 0; i < 20; ++i) {
                keyClick(Qt.Key_PageDown);
            }
            compare(column.highlight, 79, "the last todo");
            for (let i = 0; i < 20; ++i) {
                keyClick(Qt.Key_PageUp);
            }
            compare(column.highlight, 0, "back at the first");
            compare(list.contentY, list.originY);
        }

        // widget.md, "The key sheet".
        function test_questionMarkShowsEveryKey() {
            const sheet = findChild(panel, "keySheet");
            const list = findChild(panel, "todoList");
            keyClick("?");
            verify(sheet.visible && !list.visible, "the sheet in place of the list");
            compare(todoModel.filter, "", "? didn't go into the input");
            keyClick(Qt.Key_Return);
            verify(!sheet.visible && list.visible, "any key closes it");
            compare(file(), root.example, "and does nothing else: Enter ticked nothing");
            type("a?");
            compare(todoModel.filter, "a?", "after text, ? is typed");
            verify(!sheet.visible);
        }

        function test_leavingClearsTheFilter() {
            type("milk");
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 1);
            compare(todoModel.filter, "", "the overview gets the whole list back");
        }

        // The suggestion in the accent colour in the preview line.
        function highlightedSuggestion(): string {
            const row = findChild(panel, "suggestions");
            const accent = findChild(panel, "todoOpen").style.accent;
            const item = [...row.children].find(child => child.text !== undefined && Qt.colorEqual(child.color, accent));
            return item ? item.text : "";
        }

        // docs/design/completion.md.
        function test_tabCompletesAndStepsThroughSuggestions() {
            const input = findChild(panel, "input");
            type("Pack +");
            verify(findChild(panel, "suggestions").visible);
            compare(highlightedSuggestion(), "+Holiday", "before Tab: the first suggestion");
            keyClick(Qt.Key_Tab);
            compare(input.text, "Pack +Holiday ", "the project on the most open todos first");
            compare(highlightedSuggestion(), "+Holiday", "matches the word Tab wrote");
            keyClick(Qt.Key_Tab);
            compare(input.text, "Pack +Work ");
            compare(highlightedSuggestion(), "+Work");
            keyClick(Qt.Key_Backtab, Qt.ShiftModifier);
            compare(input.text, "Pack +Holiday ");
            compare(highlightedSuggestion(), "+Holiday");
            compare(panel.openColumn, 0, "Tab didn't switch columns");
            type("@");
            keyClick(Qt.Key_Tab);
            compare(input.text, "Pack +Holiday @phone ");
            compare(highlightedSuggestion(), "@phone");
            keyClick(Qt.Key_Tab);
            compare(input.text, "Pack +Holiday @phone ", "the only suggestion again");
            type("x");
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 1, "without suggestions, Tab switches columns");
        }

        function test_aClickTakesASuggestion() {
            const input = findChild(panel, "input");
            type("Pack +");
            waitForRendering(panel);
            const row = findChild(panel, "suggestions");
            const work = [...row.children].find(child => child.text === "+Work");
            mouseClick(work);
            compare(input.text, "Pack +Work ");
            compare(highlightedSuggestion(), "+Work");
        }

        function test_escapeHidesTheSuggestions() {
            const input = findChild(panel, "input");
            type("+W");
            keyClick(Qt.Key_Escape);
            verify(!findChild(panel, "suggestions").visible);
            compare(input.text, "+W");
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 1, "hidden: Tab switches columns");
        }

        function test_enterNeverTakesASuggestion() {
            type("Pay +Ho");
            keyClick(Qt.Key_Return);
            compare(file(), root.example + "Pay +Ho\n");
        }

        function test_aCompleteWordHasNoSuggestions() {
            type("+Work");
            verify(!findChild(panel, "suggestions").visible);
        }

        function test_previewReadsTheLine() {
            const line = findChild(panel, "previewLine");
            const preview = findChild(panel, "preview");
            type("Pack");
            verify(!line.visible, "plain words: no preview");
            type(" +Holiday due:tom");
            verify(line.visible);
            verify(preview.text.startsWith("Pack"), preview.text);
            verify(preview.text.includes("HOLIDAY"), preview.text);
            const tomorrow = new Date();
            tomorrow.setDate(tomorrow.getDate() + 1);
            verify(preview.text.includes(`due ${Qt.locale().toString(tomorrow, "ddd MM-dd")}`), preview.text);
            type(" t:frii");
            verify(preview.text.includes("t:frii is not a date"), preview.text);
        }

        function test_aSubtaskPreviewsItsParentsGroup() {
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down); // Plan trip, +Holiday
            keyClick(Qt.Key_Return, Qt.ShiftModifier);
            type("Visa +Work");
            const preview = findChild(panel, "preview");
            verify(preview.text.includes("HOLIDAY") && preview.text.includes("+Work"), preview.text);
        }

        function test_todayViewAndReorder() {
            // Plan "Call the bank" (row 0) and "Buy milk" (row 1) for today.
            keyClick(Qt.Key_T, Qt.ControlModifier);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_T, Qt.ControlModifier);

            // Ctrl+Shift+T switches to the TODAY view.
            keyClick(Qt.Key_T, Qt.ControlModifier | Qt.ShiftModifier);
            compare(todoModel.view, "today");
            compare(todoModel.rowCount(), 2);
            compare(todoModel.data(todoModel.index(0, 0), TodoModel.TitleRole), "Call the bank");
            compare(todoModel.data(todoModel.index(1, 0), TodoModel.TitleRole), "Buy milk");

            // Alt+Up on "Buy milk" moves it to #1.
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Up, Qt.AltModifier);
            compare(todoModel.data(todoModel.index(0, 0), TodoModel.TitleRole), "Buy milk");
            compare(todoModel.data(todoModel.index(1, 0), TodoModel.TitleRole), "Call the bank");
            compare(todoModel.nextTitle, "Buy milk");

            // Ticking "Buy milk" keeps it visible dimmed at the bottom.
            keyClick(Qt.Key_Return);
            compare(todoModel.rowCount(), 2);
            compare(todoModel.data(todoModel.index(0, 0), TodoModel.TitleRole), "Call the bank");
            compare(todoModel.data(todoModel.index(1, 0), TodoModel.TitleRole), "Buy milk");
            compare(todoModel.data(todoModel.index(1, 0), TodoModel.DoneRole), true);

            // Ctrl+Shift+T switches back to ALL.
            keyClick(Qt.Key_T, Qt.ControlModifier | Qt.ShiftModifier);
            compare(todoModel.view, "");
        }

        name: "TodoOpen"
        when: windowShown
    }
}
