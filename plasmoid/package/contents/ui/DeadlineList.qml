pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The deadlines in the open today column: an input line that adds them ("12-08 CVPR submission"),
// and the list, nearest first, where the highlighted one can be ticked, edited or removed. Keys it
// doesn't use (Tab, Esc and ← → on an empty input) go on to the panel. See
// docs/design/deadlines.md, "In the panel".
FocusScope {
    id: list

    required property Style style
    required property DeadlineModel deadlines
    // For the completion of +projects and @kinds, which todos share.
    required property TodoModel todos
    // The highlighted row, or -1 for none.
    property int highlight: -1
    // The number of the deadline being edited in the input line, or -1.
    property int editing: -1
    // Whether the last Enter found no date and title to read.
    property bool unreadable: false
    // How Enter will read what is typed, for the preview line; see docs/design/completion.md.
    readonly property var reading: list.deadlines.preview(input.text)

    // ↑ on the input line: the TIME section above takes the keys.
    signal leftUp

    function roleAt(row: int, role: int): var {
        return list.deadlines.data(list.deadlines.index(row, 0), role);
    }

    // The row of the deadline with `number`, or -1.
    function rowOf(number: int): int {
        for (let row = 0; row < list.deadlines.rowCount(); ++row) {
            if (list.roleAt(row, DeadlineModel.NumberRole) === number) {
                return row;
            }
        }
        return -1;
    }

    function move(by: int) {
        if (by < 0 && list.highlight < 0) {
            list.leftUp();
            return;
        }
        list.highlight = Math.max(-1, Math.min(list.highlight + by, list.deadlines.rowCount() - 1));
    }

    // Comes in from the TIME section above, on the input line.
    function enterFromAbove() {
        list.highlight = -1;
        input.focusInput();
    }

    // Enter: adds or saves what is typed, or ticks the highlighted deadline.
    function enter() {
        if (input.text.trim() === "") {
            if (list.highlight >= 0) {
                const number = list.roleAt(list.highlight, DeadlineModel.NumberRole);
                list.deadlines.setDone(number, !list.roleAt(list.highlight, DeadlineModel.DoneRole));
                list.highlight = list.rowOf(number); // a done deadline moves down: follow it
            }
            return;
        }
        const saved = list.editing >= 0 ? list.deadlines.change(list.editing, input.text) : list.deadlines.add(input.text);
        list.unreadable = !saved;
        if (saved) {
            list.editing = -1;
            input.clear();
        }
    }

    function startEditing() {
        if (list.highlight < 0) {
            return;
        }
        list.editing = list.roleAt(list.highlight, DeadlineModel.NumberRole);
        input.text = list.roleAt(list.highlight, DeadlineModel.LineRole);
    }

    function remove() {
        if (list.highlight < 0) {
            return;
        }
        list.deadlines.remove(list.roleAt(list.highlight, DeadlineModel.NumberRole));
        list.move(0);
    }

    // The keys of the deadlines, which the input line hands on.
    function handleKey(event: KeyEvent) {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        const empty = input.text === "";
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            list.enter();
        } else if (event.key === Qt.Key_Down) {
            list.move(1);
        } else if (event.key === Qt.Key_Up) {
            list.move(-1);
        } else if (ctrl && event.key === Qt.Key_E) {
            list.startEditing();
        } else if (shift && (event.key === Qt.Key_Delete || (event.key === Qt.Key_Backspace && empty))) {
            list.remove();
        } else if (event.key === Qt.Key_Escape && (list.editing >= 0 || !empty)) {
            list.editing = -1;
            input.clear();
        } else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && !empty) {
            const by = event.key === Qt.Key_Left ? -1 : 1;
            input.cursorPosition = Math.max(0, Math.min(input.cursorPosition + by, input.length));
        } else {
            return; // on to the text, or up to the panel
        }
        event.accepted = true;
    }

    // The preview line's parts: the day the typed deadline counts down to, and its repeat.
    function readingParts(reading: var): var {
        if (reading.title === undefined) {
            return [];
        }
        const days = reading.days === 0 ? "today" : reading.days === 1 ? "tomorrow" : `in ${reading.days} days`;
        const parts = [Qt.locale().toString(reading.date, "ddd MM-dd"), days];
        if (reading.repeat !== "") {
            parts.push(reading.repeat);
        }
        return parts;
    }

    implicitHeight: content.implicitHeight

    ColumnLayout {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        spacing: list.style.unit * 0.3

        Text {
            Layout.topMargin: list.style.unit * 0.8
            text: "DEADLINES"
            color: list.style.dim
            font.family: list.style.mono
            font.pixelSize: list.style.unit * 0.55
            font.letterSpacing: list.style.unit * 0.1
        }

        TodoInput {
            id: input

            Layout.fillWidth: true
            focus: true
            style: list.style
            inputName: "deadlineInput"
            boxRadius: list.style.unit * 0.45
            boxAlpha: 0.16
            fontSize: list.style.unit * 0.75
            inset: list.style.unit * 0.6
            padding: list.style.unit * 0.8
            boxBorder: list.unreadable ? list.style.late : list.style.withAlpha(list.style.text, 0.08)
            placeholder: list.editing >= 0 ? "a date and a title" : "12-08 CVPR submission"
            suggestions: input.word === "" ? [] : list.todos.completions(input.word, list.deadlines.texts)
            previewTitle: list.reading.title ?? ""
            previewParts: list.readingParts(list.reading)
            previewWarnings: input.text.trim() !== "" && list.reading.title === undefined ? ["needs a date and a title"] : []
            onTextChanged: list.unreadable = false
            onKeyPressed: event => list.handleKey(event)
        }

        Text {
            visible: list.unreadable
            text: "start with a date: 12-08 or 2026-12-08"
            color: list.style.late
            font.family: list.style.mono
            font.pixelSize: list.style.unit * 0.5
        }

        Repeater {
            model: list.deadlines

            Item {
                id: row

                required property int index
                required property string title
                required property list<string> kinds
                required property var date
                required property var days
                required property bool done
                required property bool upcoming
                readonly property var label: list.style.deadlineLabel(days, upcoming)

                Layout.fillWidth: true
                implicitHeight: cells.implicitHeight + list.style.unit * 0.4
                opacity: upcoming ? 1 : 0.55

                Rectangle {
                    anchors.fill: parent
                    radius: list.style.unit * 0.3
                    color: row.index === list.highlight ? list.style.withAlpha(list.style.accent, 0.16) : "transparent"
                }

                RowLayout {
                    id: cells

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: list.style.unit * 0.3
                    anchors.rightMargin: list.style.unit * 0.3
                    spacing: list.style.unit * 0.5

                    Rectangle {
                        implicitWidth: list.style.unit * 0.5
                        implicitHeight: implicitWidth
                        radius: width / 2
                        color: row.done ? list.style.mid : "transparent"
                        border.width: 1.5
                        border.color: list.style.mid
                    }

                    Text {
                        Layout.fillWidth: true
                        text: row.title
                        elide: Text.ElideRight
                        color: list.style.text
                        font.strikeout: row.done
                        font.family: list.style.geometric
                        font.pixelSize: list.style.unit * 0.75
                    }

                    Text {
                        visible: row.kinds.length > 0
                        text: row.kinds.join(" ")
                        color: list.style.dim
                        font.family: list.style.mono
                        font.pixelSize: list.style.unit * 0.5
                    }

                    Text {
                        text: row.date ? row.date.toLocaleDateString(Qt.locale(), "ddd d MMM") : "no date"
                        color: list.style.dim
                        font.family: list.style.mono
                        font.pixelSize: list.style.unit * 0.5
                    }

                    Text {
                        Layout.preferredWidth: list.style.unit * 4.2
                        horizontalAlignment: Text.AlignRight
                        text: row.label.text
                        color: row.label.colour
                        font.family: list.style.mono
                        font.pixelSize: list.style.unit * 0.55
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        list.highlight = row.index;
                        input.focusInput();
                    }
                }
            }
        }
    }
}
