pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The open todo column: an input line that filters the list and adds todos, and the list, where
// the highlighted row shows its actions. See docs/design/widget.md, "Panel: an expanded card".
// Keys it doesn't use (Tab, Esc on an empty input, arrows on an empty input) go on to the panel.
FocusScope {
    id: column

    objectName: "todoOpen"

    required property Style style
    required property TodoModel todos
    required property TimerModel timer
    // The phone: a tap on the circle ticks, a tap on the text edits, holding a row asks for the
    // menu (held), and rows don't drag, so the list scrolls. See docs/design/phone.md, "Touch".
    property bool touch: false
    // Whether Page Up and Page Down move the highlight a page; the project column keeps them to
    // step its views.
    property bool pageKeys: true
    // Whether to show the ALL · TODAY view bar above the input line: true in the todo column,
    // false when embedded in the project column's GTD views.
    property bool todayViewBar: pageKeys
    readonly property bool inTodayView: todos.view === "today"
    // Whether the key sheet shows in place of the list; see widget.md, "The key sheet".
    property bool keysShown: false
    // The highlighted row: a todo of the list, or, one past them, the add row.
    property int highlight: 0
    // The number of the todo being edited in the input line, or -1.
    property int editing: -1
    // The number of the todo the input line writes a new subtask for, or -1.
    property int subtaskOf: -1
    // The number of the todo open in the detail page, or -1; see docs/design/todo-detail.md.
    property int detailNumber: -1
    // The details the shown one was opened from, the latest last: Esc goes back along them.
    property list<int> detailTrail: []
    // Editing or writing a subtask: the input line holds text for one todo and doesn't filter.
    readonly property bool busy: editing >= 0 || subtaskOf >= 0
    // A drag of a todo with the mouse; see "Moving todos" in docs/design/widget.md.
    property int dragNumber: -1 // the dragged todo's number, or -1
    property int dragDepth: 0 // its level when the drag started
    property real dragStartX: 0
    property point pointer // the pointer during a drag, in the list's coordinates
    property int dropRow: -1
    property bool dropBelow: false
    property int dropDepth: -1 // the level the drop line shows, or -1 for none
    // One level of the outline: how far subtasks are indented, and how far a drag moves sideways
    // for one level.
    readonly property real indent: style.unit * 1.1

    readonly property string typed: input.text.trim()
    // What the list filters by: the typed text, but nothing while the input holds an edit or a
    // new subtask, so the list stays as it was.
    readonly property string filtering: busy ? "" : typed
    // How Enter will read what is typed, for the preview line; empty for plain words. See
    // docs/design/completion.md.
    readonly property var reading: column.todos.preview(input.text, column.subtaskOf, column.editing)
    // The panel's hint line: the keys of the top layer.
    readonly property string hint: {
        if (detailNumber >= 0) {
            return "↵ save   ⌃T today   ⌃W ⌃M waiting someday   ⌃S timer   ⇧⌦ remove   esc back";
        }
        if (editing >= 0) {
            return "↵  save     esc  cancel";
        }
        if (subtaskOf >= 0) {
            return "↵  add subtask     esc  cancel";
        }
        return "↵ tick   ⌃↵ add   ⇧↵ subtask   ⌃E edit   ⇧⌦ remove   ⌃Z undo   ⇥ column   ? all keys   esc back";
    }
    readonly property bool hasAddRow: !busy && typed !== ""
    readonly property int rowCount: list.count + (hasAddRow ? 1 : 0)
    // The keys that, with Alt, move the highlighted todo.
    readonly property var nudges: ({
            [Qt.Key_Up]: TodoModel.Direction.Up,
            [Qt.Key_Down]: TodoModel.Direction.Down,
            [Qt.Key_Right]: TodoModel.Direction.In,
            [Qt.Key_Left]: TodoModel.Direction.Out
        })

    // A message for the panel's hint line.
    signal told(string message)
    // Touch: a row was held; the highlight is on it, and the app shows its menu.
    signal held

    function roleAt(row: int, role: int): var {
        return column.todos.data(column.todos.index(row, 0), role);
    }

    // Back to the input line after a click, so the keys go on working. Not on the phone, where the
    // soft keyboard would open after every tap.
    function refocus() {
        if (!column.touch) {
            input.focusInput();
        }
    }

    // On the phone, the soft keyboard closes once an edit or a subtask is done.
    function closeKeyboard() {
        if (column.touch) {
            input.releaseFocus();
        }
    }

    function move(by: int) {
        column.highlight = Math.max(0, Math.min(column.highlight + by, column.rowCount - 1));
        list.positionViewAtIndex(Math.min(column.highlight, list.count - 1), ListView.Contain);
    }

    // A page of rows: as many of the highlighted row's height as fit in the list, less one, so
    // the last row of one page is the first of the next.
    function page(by: int) {
        const shown = list.itemAtIndex(Math.min(column.highlight, list.count - 1));
        const rows = shown ? Math.max(1, Math.floor(list.height / shown.height) - 1) : 1;
        column.move(by * rows);
    }

    function add() {
        if (column.typed === "") {
            return;
        }
        column.todos.add(column.typed);
        input.clear();
        column.highlight = 0;
    }

    // Whether the highlight is on a todo: not on the add row, nor on a folded group's line.
    function onTodo(): bool {
        return column.highlight < list.count && !column.roleAt(column.highlight, TodoModel.GroupLineRole);
    }

    // Enter: ticks or unticks the highlighted todo, unfolds a group line, or adds on the add row.
    function activate() {
        if (column.highlight >= list.count) {
            column.add();
            return;
        }
        if (!column.onTodo()) {
            column.todos.unfold(column.highlight);
            return;
        }
        const number = column.roleAt(column.highlight, TodoModel.NumberRole);
        const done = column.roleAt(column.highlight, TodoModel.DoneRole);
        column.todos.setDone(number, !done);
        column.move(0);
    }

    function startEditing() {
        if (!column.onTodo()) {
            return;
        }
        const text = column.roleAt(column.highlight, TodoModel.EditTextRole);
        column.editing = column.roleAt(column.highlight, TodoModel.NumberRole);
        if (!column.touch) {
            input.text = text; // on the phone the row itself turns into the box
        }
    }

    function openDetail() {
        if (!column.onTodo()) {
            return;
        }
        column.detailTrail = [];
        column.detailNumber = column.roleAt(column.highlight, TodoModel.NumberRole);
    }

    // Ctrl+C: the highlighted todo's title, or with `whole` its line, on the clipboard.
    function copyTodo(whole: bool) {
        if (!column.onTodo()) {
            return;
        }
        column.todos.copy(column.roleAt(column.highlight, TodoModel.NumberRole), whole);
        column.told(whole ? "copied the line" : "copied the title");
    }

    // From one detail page to another: a parent or a subtask.
    function followDetail(number: int) {
        column.detailTrail.push(column.detailNumber);
        column.detailNumber = number;
    }

    function closeDetail() {
        if (column.detailTrail.length > 0) {
            column.detailNumber = column.detailTrail.pop();
            return;
        }
        column.detailNumber = -1;
        column.refocus();
    }

    // Touch: the box in the row is done; the edit saves its text, which is one line.
    function saveInPlace(text: string) {
        column.todos.setText(column.editing, text.replace(/\n/g, " "));
        column.editing = -1;
    }

    function stopEditing(save: bool) {
        if (save) {
            column.todos.setText(column.editing, input.text);
        }
        input.clear(); // before the edit ends, so its text never filters the list
        column.editing = -1;
        column.closeKeyboard();
    }

    function startSubtask() {
        if (!column.onTodo()) {
            return;
        }
        column.subtaskOf = column.roleAt(column.highlight, TodoModel.NumberRole);
        input.clear();
        if (column.touch) {
            input.focusInput(); // from the menu: opens the soft keyboard
        }
    }

    function stopSubtask(add: bool) {
        if (add) {
            column.todos.addSubtask(column.subtaskOf, input.text);
        }
        input.clear(); // before the subtask ends, so its text never filters the list
        column.subtaskOf = -1;
        column.closeKeyboard();
    }

    // Alt+arrows: moves the highlighted todo, and the highlight with it.
    function nudge(direction: int) {
        if (!column.onTodo()) {
            return;
        }
        const row = column.todos.move(column.roleAt(column.highlight, TodoModel.NumberRole), direction);
        if (row >= 0) {
            column.highlight = row;
            column.move(0);
        }
    }

    function startDrag(row: int, number: int, depth: int, x: real) {
        list.currentIndex = row; // the view keeps its current item, so the dragged delegate lives
        column.dragNumber = number;
        column.dragDepth = depth;
        column.dragStartX = x;
    }

    // The row at height y of the list's content: over a group's heading, the row under it.
    function rowAt(y: real): int {
        for (let below = 0; below < column.style.unit * 2; below += column.style.unit * 0.25) {
            const row = list.indexAt(list.width / 2, y + below);
            if (row >= 0) {
                return row;
            }
        }
        return y > 0 ? list.count - 1 : 0;
    }

    // Follows the pointer, at `column.pointer`, with the drop line.
    function dragOver() {
        const at = list.mapToItem(list.contentItem, column.pointer.x, column.pointer.y);
        const row = column.rowAt(at.y);
        const item = list.itemAtIndex(row);
        const below = item !== null && at.y > item.y + item.height / 2;
        const depth = column.dragDepth + Math.round((at.x - column.dragStartX) / column.indent);
        column.dropRow = row;
        column.dropBelow = below;
        column.dropDepth = column.todos.dropDepth(column.dragNumber, row, below, depth);
    }

    function endDrag(drop: bool) {
        if (drop && column.dropDepth >= 0) {
            const depth = column.dropDepth;
            const row = column.todos.drop(column.dragNumber, column.dropRow, column.dropBelow, depth);
            column.highlight = row >= 0 ? row : column.highlight;
        }
        column.dragNumber = -1;
        column.dropDepth = -1;
        list.currentIndex = -1;
        input.focusInput();
    }

    // Ctrl+T: plans the highlighted todo for today, or unplans it.
    function togglePlanned() {
        if (column.onTodo()) {
            column.todos.togglePlanned(column.roleAt(column.highlight, TodoModel.NumberRole));
        }
    }

    // Ctrl+Shift+T or clicking a view tab: switches between ALL and TODAY.
    function setTodayView(on: bool) {
        column.todos.view = on ? "today" : "";
        column.highlight = 0;
    }

    // Ctrl+S: starts the timer on the highlighted todo's project, with its title as the note, or
    // stops it on that same todo. See docs/design/timer.md.
    function toggleTimer() {
        if (!column.onTodo()) {
            return;
        }
        const project = column.roleAt(column.highlight, TodoModel.ProjectRole);
        if (project === "") {
            column.told("no timer for a todo without a +project");
            return;
        }
        column.timer.toggle(project, column.roleAt(column.highlight, TodoModel.TitleRole));
    }

    // Ctrl+W and Ctrl+M: sorts the highlighted todo into Waiting for, or Someday/Maybe, and back.
    function toggleWaiting() {
        if (column.onTodo()) {
            column.todos.toggleWaiting(column.roleAt(column.highlight, TodoModel.NumberRole));
        }
    }

    function toggleSomeday() {
        if (column.onTodo()) {
            column.todos.toggleSomeday(column.roleAt(column.highlight, TodoModel.NumberRole));
        }
    }

    // Ctrl+1 to Ctrl+3: priority A to C; Ctrl+0 clears it.
    function setPriority(priority: string) {
        if (column.onTodo()) {
            column.todos.setPriority(column.roleAt(column.highlight, TodoModel.NumberRole), priority);
        }
    }

    function remove() {
        if (!column.onTodo()) {
            return;
        }
        column.todos.remove(column.roleAt(column.highlight, TodoModel.NumberRole));
        column.move(0);
    }

    // The keys of the column, which the input line hands on; see the table in widget.md.
    function handleKey(event: KeyEvent) {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        const alt = (event.modifiers & Qt.AltModifier) !== 0;
        if (column.dragNumber >= 0 && event.key === Qt.Key_Escape) {
            column.endDrag(false);
            event.accepted = true;
            return;
        }
        // Any key closes the key sheet and does nothing else.
        if (column.keysShown) {
            column.keysShown = false;
            event.accepted = true;
            return;
        }
        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
        if (column.editing >= 0) {
            if (enter) {
                column.stopEditing(true);
            } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                column.stopEditing(false);
            } else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                // no switching columns in the middle of an edit
            } else {
                return;
            }
        } else if (column.subtaskOf >= 0) {
            if (enter) {
                column.stopSubtask(true);
            } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                column.stopSubtask(false);
            } else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                // no switching columns in the middle of a new subtask
            } else {
                return;
            }
        } else if (event.text === "?" && input.text === "" && !column.touch) {
            column.keysShown = true;
        } else if (alt && input.text === "" && column.nudges[event.key] !== undefined) {
            column.nudge(column.nudges[event.key]);
        } else if (event.key === Qt.Key_Down || (ctrl && event.key === Qt.Key_J)) {
            column.move(1);
        } else if (event.key === Qt.Key_Up || (ctrl && event.key === Qt.Key_K)) {
            column.move(-1);
        } else if (column.pageKeys && event.key === Qt.Key_PageDown) {
            column.page(1);
        } else if (column.pageKeys && event.key === Qt.Key_PageUp) {
            column.page(-1);
        } else if (enter && ctrl) {
            column.add();
        } else if (enter && shift) {
            column.startSubtask();
        } else if (enter) {
            column.activate();
        } else if (ctrl && event.key === Qt.Key_C && input.selectedText === "") {
            // With text selected, Ctrl+C is the text field's: it copies the selection.
            column.copyTodo(shift);
        } else if (ctrl && event.key === Qt.Key_E) {
            column.startEditing();
        } else if (ctrl && event.key === Qt.Key_O) {
            column.openDetail();
        } else if (shift && event.key === Qt.Key_Delete) {
            column.remove();
        } else if (shift && event.key === Qt.Key_Backspace && input.text === "") {
            // For keyboards without Delete. With text typed, it deletes a character:
            // Shift is often still down from typing a capital.
            column.remove();
        } else if (ctrl && event.key === Qt.Key_Z && input.text === "") {
            // With text typed, Ctrl+Z is the text field's: it undoes the typing.
            column.todos.undoRemove();
            column.move(0);
        } else if (ctrl && event.key === Qt.Key_Left && input.text === "") {
            column.todos.fold(column.highlight);
            column.move(0);
        } else if (ctrl && event.key === Qt.Key_Right && input.text === "") {
            column.todos.unfold(column.highlight);
            column.move(0);
        } else if (column.todayViewBar && ctrl && shift && event.key === Qt.Key_T) {
            column.setTodayView(!column.inTodayView);
        } else if (ctrl && !shift && event.key === Qt.Key_T) {
            column.togglePlanned();
        } else if (ctrl && !shift && event.key === Qt.Key_S) {
            column.toggleTimer();
        } else if (ctrl && event.key >= Qt.Key_0 && event.key <= Qt.Key_3) {
            column.setPriority(event.key === Qt.Key_0 ? "" : "ABC"[event.key - Qt.Key_1]);
        } else if (ctrl && event.key === Qt.Key_W) {
            column.toggleWaiting();
        } else if (ctrl && event.key === Qt.Key_M) {
            column.toggleSomeday();
        } else if (ctrl && event.key === Qt.Key_H) {
            column.todos.showDone = !column.todos.showDone;
        } else if (ctrl && event.key === Qt.Key_L) {
            column.todos.showLater = !column.todos.showLater;
        } else if (event.key === Qt.Key_Escape && input.text !== "") {
            input.clear();
        } else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && input.text !== "") {
            // With text typed, the arrows belong to the text field: it moves, selects and jumps
            // words. At either end it leaves them, and they stop here instead of switching columns.
            const atEnd = event.key === Qt.Key_Left ? input.cursorPosition === 0 : input.cursorPosition === input.length;
            if (!atEnd) {
                return;
            }
        } else {
            return; // on to the text, or up to the panel
        }
        event.accepted = true;
    }

    // The title with the typed words it matches underlined.
    function marked(title: string): string {
        const escaped = s => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
        // The typed words that match a title: not the +project and @context ones.
        const words = column.filtering.toLowerCase().split(/\s+/).filter(word => word !== "" && !/^[+@]./.test(word));
        const lower = title.toLowerCase();
        const underlined = Array(title.length).fill(false);
        for (const word of words) {
            const at = lower.indexOf(word);
            for (let i = at; at >= 0 && i < at + word.length; ++i) {
                underlined[i] = true;
            }
        }
        let marked = "";
        let start = 0;
        for (let i = 1; i <= title.length; ++i) {
            if (i === title.length || underlined[i] !== underlined[start]) {
                const part = escaped(title.slice(start, i));
                marked += underlined[start] ? `<u>${part}</u>` : part;
                start = i;
            }
        }
        return marked;
    }

    // The model's filter follows what is typed; the overview wants the whole list back.
    Binding {
        target: column.todos
        property: "filter"
        value: column.filtering
    }

    Component.onDestruction: {
        column.todos.filter = "";
        if (column.todayViewBar) {
            column.todos.view = "";
        }
    }
    onFilteringChanged: column.highlight = list.count > 0 || !column.hasAddRow ? 0 : list.count

    ColumnLayout {
        anchors.fill: parent
        visible: column.detailNumber < 0
        spacing: column.style.unit * 0.8

        // ALL · TODAY view bar; see docs/design/today-plan.md.
        Flow {
            objectName: "todoViewTabs"
            visible: column.todayViewBar
            Layout.fillWidth: true
            spacing: column.style.unit * 1.2

            Repeater {
                model: [
                    {
                        "label": "ALL",
                        "view": "",
                        "count": -1 // the list itself shows how many
                    },
                    {
                        "label": "TODAY",
                        "view": "today",
                        "count": column.todos.plannedCount
                    }
                ]

                Text {
                    id: viewTab

                    required property var modelData
                    readonly property bool active: column.todos.view === modelData.view

                    objectName: modelData.view === "today" ? "todayTab" : "allTab"
                    text: modelData.count < 0 ? modelData.label : `${modelData.label} ${modelData.count}`
                    color: active ? column.style.accent : column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.6
                    font.letterSpacing: column.style.unit * 0.1
                    font.underline: active

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.setTodayView(viewTab.modelData.view === "today");
                            column.refocus();
                        }
                    }
                }
            }
        }

        TodoInput {
            id: input

            Layout.fillWidth: true
            focus: true
            style: column.style
            touch: column.touch
            placeholder: column.inTodayView ? "filter, or write a todo for today" : "filter, or write a new todo"
            // With touch an edit happens in its row, not here.
            label: column.subtaskOf >= 0 ? `SUBTASK OF ${column.subtaskOf}` : column.editing >= 0 && !column.touch ? `EDITING ${column.editing}` : ""
            // Its mode: a circle for todos, a square while editing one.
            mark: Rectangle {
                implicitWidth: column.style.unit * 0.55
                implicitHeight: implicitWidth
                radius: column.editing < 0 ? width / 2 : 0 // a subtask is a todo: a circle
                color: "transparent"
                border.width: 2
                border.color: column.style.accent
            }
            suggestions: input.word === "" ? [] : column.todos.completions(input.word)
            previewTitle: column.reading.title ?? ""
            previewParts: column.reading.parts ?? []
            previewWarnings: (column.reading.notDates ?? []).map(word => `${word} is not a date`)
            onKeyPressed: event => column.handleKey(event)
        }

        KeySheet {
            objectName: "keySheet"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: column.keysShown
            style: column.style
        }

        ListView {
            id: list

            objectName: "todoList"
            visible: !column.keysShown
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: column.todos
            // Not bound to the highlight: a view moves its current index itself when rows above
            // it go, which fought the binding. Set only during a drag; see startDrag().
            currentIndex: -1
            boundsBehavior: Flickable.StopAtBounds
            // No headings while typing: the matches show as one list. Switching the property off,
            // not hiding the headings, because a ListView places a heading once and never sees its
            // height change: a heading that grew back would cover the rows under it.
            section.property: column.filtering === "" ? "section" : ""
            // A group's heading: a click folds or unfolds the group. Its height never changes.
            section.delegate: Item {
                id: heading

                required property string section
                readonly property bool folded: column.todos.foldedGroups.includes(section)

                width: ListView.view.width
                height: section === "" ? 0 : label.implicitHeight + column.style.unit * 0.9
                visible: section !== ""

                Text {
                    id: label

                    anchors.bottom: parent.bottom
                    bottomPadding: column.style.unit * 0.25
                    leftPadding: column.style.unit * 0.45
                    text: (heading.folded ? "▸ " : "▾ ") + heading.section.toUpperCase()
                    color: column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.55
                    font.letterSpacing: column.style.unit * 0.1
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        column.todos.setGroupFolded(heading.section, !heading.folded);
                        column.refocus();
                    }
                }
            }

            // The drop line: where a dragged todo lands, indented to its level. In the content, which
            // scrolls, as the rows' y is; a ListView doesn't put its children there by itself.
            Rectangle {
                readonly property Item target: column.dropDepth >= 0 ? list.itemAtIndex(column.dropRow) : null

                parent: list.contentItem
                objectName: "dropLine"
                visible: target !== null
                x: column.style.unit * 3.45 + column.dropDepth * column.indent // at the circles
                y: target === null ? 0 : (column.dropBelow ? target.y + target.height : target.y) - height / 2
                z: 1
                width: list.width - x - column.style.unit * 0.45
                height: Math.max(2, column.style.unit * 0.12)
                radius: height / 2
                color: column.style.accent
            }

            // Near the top or bottom edge, a drag scrolls the list.
            Timer {
                readonly property real edge: column.style.unit * 1.5

                interval: 30
                repeat: true
                running: column.dragNumber >= 0 && (column.pointer.y < edge || column.pointer.y > list.height - edge)
                onTriggered: {
                    const step = column.pointer.y < edge ? -column.style.unit * 0.5 : column.style.unit * 0.5;
                    const top = list.originY;
                    const bottom = Math.max(top, list.originY + list.contentHeight - list.height);
                    list.contentY = Math.max(top, Math.min(bottom, list.contentY + step));
                    column.dragOver();
                }
            }

            delegate: Item {
                id: row

                required property int index
                required property int number
                required property string title
                required property bool done
                required property int depth
                required property var due
                required property var start
                required property string repeat
                required property string priority
                required property list<string> tags
                required property bool planned
                required property bool groupLine
                required property bool foldable
                required property bool folded
                required property int hidden
                readonly property bool highlighted: index === column.highlight
                readonly property var dueLabel: column.style.dueLabel(due)
                // Touch: the row is the box that edits its todo.
                readonly property bool editingHere: column.touch && column.editing === number

                width: ListView.view.width
                height: (editingHere ? editor.implicitHeight : cells.implicitHeight) + column.style.unit * 0.75
                opacity: column.dragNumber === number ? 0.4 : 1

                Rectangle {
                    objectName: "rowBackground"
                    anchors.fill: parent
                    radius: column.style.unit * 0.4
                    color: row.highlighted ? column.style.withAlpha(column.style.accent, 0.16) : (rowArea.containsMouse && !column.touch && column.dragNumber < 0 ? column.style.withAlpha(column.style.text, 0.06) : "transparent")
                }

                RowLayout {
                    id: cells

                    visible: !row.editingHere
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: column.style.unit * 0.45
                    anchors.rightMargin: column.style.unit * 0.45
                    spacing: column.style.unit * 0.6

                    Text {
                        Layout.preferredWidth: column.style.unit * 1.2
                        horizontalAlignment: Text.AlignRight
                        opacity: row.groupLine ? 0 : 1
                        text: row.number
                        color: column.style.dim
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.55
                    }

                    // ▾ or ▸ before a todo with subtasks, or the line of a folded group; a click on it
                    // folds or unfolds. Empty space before other todos, so the circles line up.
                    Text {
                        id: chevron

                        objectName: "chevron"

                        Layout.preferredWidth: column.style.unit * 0.6
                        horizontalAlignment: Text.AlignHCenter
                        opacity: row.foldable || row.groupLine ? 1 : 0
                        text: row.folded ? "▸" : "▾"
                        color: column.style.dim
                        font.pixelSize: column.style.unit * 0.65
                    }

                    // Subtasks: indented, with a short line before the circle.
                    Rectangle {
                        visible: row.depth > 0
                        Layout.leftMargin: (row.depth - 1) * column.style.unit * 1.1
                        implicitWidth: column.style.unit * 0.55
                        implicitHeight: 1
                        color: column.style.dim
                    }

                    Rectangle {
                        id: circle

                        objectName: "circle"

                        visible: !row.groupLine
                        implicitWidth: column.style.unit * 0.55
                        implicitHeight: implicitWidth
                        radius: width / 2
                        color: row.done ? column.style.mid : "transparent"
                        border.width: 1.5
                        border.color: column.style.mid
                    }

                    // The priority, small in the accent colour: it decides which todo the badge
                    // shows next. Every todo keeps its place, so the titles line up.
                    Text {
                        objectName: "priority"

                        visible: !row.groupLine
                        Layout.preferredWidth: column.style.unit * 0.5
                        text: row.priority
                        color: column.style.accent
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.62
                        font.bold: true
                    }

                    Text {
                        objectName: "title"

                        Layout.fillWidth: true
                        textFormat: Text.StyledText
                        text: row.groupLine ? `${row.hidden} todos` : column.marked(row.title)
                        wrapMode: Text.Wrap
                        color: row.done || row.groupLine ? column.style.dim : column.style.text
                        font.strikeout: row.done
                        font.family: column.style.geometric
                        font.pixelSize: column.style.unit * 0.85
                    }

                    // Contexts and other projects, small: they belong to the todo but aren't its
                    // title. The keys are in the panel's hint line, so nothing here changes with
                    // the highlight and the title never reflows.
                    Text {
                        visible: row.tags.length > 0
                        text: row.tags.join("  ")
                        color: column.style.dim
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.55
                    }

                    Text {
                        visible: row.folded && !row.groupLine
                        text: `${row.hidden} hidden`
                        color: column.style.dim
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.55
                    }

                    Text {
                        visible: row.planned && !column.inTodayView
                        text: "for today" // "today" alone is the due label
                        color: column.style.accent
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.55
                    }

                    Text {
                        visible: text !== ""
                        text: row.dueLabel.text
                        color: row.dueLabel.colour
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.6
                    }

                    // A later todo's start date, "Sun 29 Nov", and a repeat, "↻ 1w".
                    Text {
                        objectName: "start"

                        visible: text !== ""
                        text: {
                            const parts = [];
                            if (row.start && !isNaN(row.start.getTime()))
                                parts.push(Qt.locale().toString(row.start, "ddd d MMM"));
                            if (row.repeat !== "")
                                parts.push(`↻ ${row.repeat}`);
                            return parts.join("  ");
                        }
                        color: column.style.dim
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.55
                    }
                }

                // Touch: the todo's whole line, wrapped, edited where it stands. Enter saves, Back or
                // Esc cancels. See docs/design/phone.md, "Touch".
                Rectangle {
                    anchors.fill: editor
                    anchors.margins: -column.style.unit * 0.3
                    visible: row.editingHere
                    radius: column.style.unit * 0.3
                    color: column.style.withAlpha(column.style.accent, 0.08)
                    border.width: 1
                    border.color: column.style.withAlpha(column.style.accent, 0.5)
                }

                TextEdit {
                    id: editor

                    objectName: "editor"

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: column.style.unit * 0.75
                    anchors.rightMargin: column.style.unit * 0.75
                    visible: row.editingHere
                    wrapMode: TextEdit.Wrap
                    color: column.style.text
                    selectionColor: column.style.accent
                    font.family: column.style.geometric
                    font.pixelSize: column.style.unit * 0.85
                    onVisibleChanged: {
                        if (visible) {
                            text = column.roleAt(row.index, TodoModel.EditTextRole);
                            cursorPosition = length;
                            forceActiveFocus(); // opens the soft keyboard
                        }
                    }
                    Keys.onPressed: event => {
                        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                        if (!enter && event.key !== Qt.Key_Escape && event.key !== Qt.Key_Back) {
                            return;
                        }
                        event.accepted = true;
                        focus = false; // closes the soft keyboard; hiding the box alone doesn't
                        if (enter) {
                            column.saveInPlace(text);
                        } else {
                            column.editing = -1;
                        }
                    }
                }

                // Desktop: hover tints faintly without moving selection, click selects, clicking the
                // circle ticks, double-click opens the detail page, press and move drags.
                // Touch: see column.touch.
                MouseArea {
                    id: rowArea

                    property point pressedAt
                    property bool dragged: false

                    function onCircle(x: real, y: real): bool {
                        if (row.groupLine) {
                            return false;
                        }
                        const pad = column.style.unit * 0.35;
                        const at = mapToItem(circle, x, y);
                        return at.x >= -pad && at.x <= circle.width + pad && at.y >= -pad && at.y <= circle.height + pad;
                    }

                    anchors.fill: parent
                    enabled: !row.editingHere // the box takes the taps
                    hoverEnabled: true
                    preventStealing: !column.touch
                    onPressed: mouse => {
                        pressedAt = Qt.point(mouse.x, mouse.y);
                        dragged = false;
                    }
                    onPositionChanged: mouse => {
                        if (!pressed) {
                            return;
                        }
                        column.pointer = mapToItem(list, mouse.x, mouse.y);
                        const moved = Math.hypot(mouse.x - pressedAt.x, mouse.y - pressedAt.y);
                        if (!column.touch && !dragged && !row.groupLine && column.filtering === "" && moved >= column.style.unit * 0.5) {
                            dragged = true;
                            column.highlight = row.index;
                            const start = mapToItem(list.contentItem, pressedAt.x, pressedAt.y);
                            column.startDrag(row.index, row.number, row.depth, start.x);
                        }
                        if (column.dragNumber >= 0) {
                            column.dragOver();
                        }
                    }
                    onReleased: {
                        if (column.dragNumber >= 0) {
                            column.endDrag(true);
                        }
                    }
                    onPressAndHold: mouse => {
                        if (!column.touch) {
                            mouse.accepted = false; // a slow click still selects or ticks
                            return;
                        }
                        if (!row.groupLine) {
                            column.highlight = row.index;
                            column.held();
                        }
                    }
                    onClicked: mouse => {
                        if (dragged) {
                            return; // the end of a drag, or one Esc cancelled
                        }
                        column.highlight = row.index;
                        const onChevron = mapToItem(chevron, mouse.x, mouse.y);
                        if (row.foldable && chevron.contains(onChevron)) {
                            row.folded ? column.todos.unfold(row.index) : column.todos.fold(row.index);
                            column.refocus();
                            return;
                        }
                        if (row.groupLine) {
                            column.todos.unfold(row.index);
                            column.refocus();
                            return;
                        }
                        if (onCircle(mouse.x, mouse.y)) {
                            column.activate();
                            column.refocus();
                            return;
                        }
                        if (column.touch) {
                            column.startEditing(); // the row turns into its box
                            return;
                        }
                        column.refocus();
                    }
                    onDoubleClicked: mouse => {
                        if (column.touch || row.groupLine) {
                            return;
                        }
                        const onChevron = mapToItem(chevron, mouse.x, mouse.y);
                        if ((row.foldable && chevron.contains(onChevron)) || onCircle(mouse.x, mouse.y)) {
                            return;
                        }
                        column.highlight = row.index;
                        column.openDetail();
                    }
                }
            }

            footer: ColumnLayout {
                width: ListView.view.width
                spacing: 0

                // The add row, last, while something is typed.
                Item {
                    id: addRow

                    readonly property bool highlighted: column.hasAddRow && column.highlight === list.count

                    Layout.fillWidth: true
                    visible: column.hasAddRow
                    implicitHeight: addText.implicitHeight + column.style.unit * 0.75

                    Rectangle {
                        anchors.fill: parent
                        radius: column.style.unit * 0.4
                        color: addRow.highlighted ? column.style.withAlpha(column.style.accent, 0.16) : "transparent"
                    }

                    Text {
                        id: addText

                        anchors.verticalCenter: parent.verticalCenter
                        x: column.style.unit * 2.25 + column.style.unit * 1.2
                        width: parent.width - x
                        elide: Text.ElideRight
                        text: `add “${column.typed}”`
                        color: column.style.accent
                        font.family: column.style.geometric
                        font.pixelSize: column.style.unit * 0.85
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.add();
                            column.refocus();
                        }
                    }
                }

                Text {
                    objectName: "laterRow"

                    visible: column.filtering === "" && column.todos.laterCount > 0
                    topPadding: column.style.unit * 0.6
                    leftPadding: column.style.unit * 0.45
                    text: `${column.todos.showLater ? "▾" : "▸"} ${column.todos.laterCount} later`
                    color: column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.62

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.todos.showLater = !column.todos.showLater;
                            column.refocus();
                        }
                    }
                }

                Text {
                    visible: column.filtering === "" && column.todos.doneCount > 0
                    topPadding: column.style.unit * 0.6
                    leftPadding: column.style.unit * 0.45
                    text: `${column.todos.showDone ? "▾" : "▸"} ${column.todos.doneCount} done`
                    color: column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.62

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.todos.showDone = !column.todos.showDone;
                            column.refocus();
                        }
                    }
                }

                // Under the shown done todos, the earlier ones, folded. See docs/design/widget.md.
                Text {
                    objectName: "earlierDoneRow"

                    visible: column.filtering === "" && column.todos.showDone && column.todos.earlierDoneCount > 0
                    leftPadding: column.style.unit * 0.45
                    text: `${column.todos.showEarlierDone ? "▾" : "▸"} ${column.todos.earlierDoneCount} done earlier`
                    color: column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.62

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.todos.showEarlierDone = !column.todos.showEarlierDone;
                            column.refocus();
                        }
                    }
                }
            }
        }
    }

    Loader {
        anchors.fill: parent
        active: column.detailNumber >= 0
        focus: active
        sourceComponent: detailView
        onLoaded: (item as Item).forceActiveFocus()
    }

    Component {
        id: detailView

        TodoDetail {
            style: column.style
            todos: column.todos
            timer: column.timer
            number: column.detailNumber
            touch: column.touch
            onClosed: column.closeDetail()
            onOpened: todoNumber => column.followDetail(todoNumber)
            onTold: message => column.told(message)
        }
    }
}
