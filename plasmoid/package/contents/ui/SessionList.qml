pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The TIME section of the open today column: an input line that adds a session to the shown day
// ("9:30-11:05 +AidWalk"), and the day's sessions, where the highlighted one can be edited or
// removed. ↓ past the last session goes on to the deadlines below; keys it doesn't use go on to
// the panel. See docs/design/timer.md, "Adding a session by hand".
FocusScope {
    id: list

    required property Style style
    required property TimerModel timer
    // The highlighted row, or -1 for none.
    property int highlight: -1
    // The number of the session being edited in the input line, or -1.
    property int editing: -1
    // Whether the last Enter found no session to read.
    property bool unreadable: false
    // The times a click on a block put into the input line, in minutes, for Shift+click to widen.
    property int fromStart: -1
    property int fromEnd: -1

    // ↓ on the last row: the deadlines below take the keys.
    signal leftDown

    function roleAt(row: int, role: int): var {
        return list.timer.data(list.timer.index(row, 0), role);
    }

    function move(by: int) {
        const last = list.timer.rowCount() - 1;
        if (by > 0 && list.highlight >= last) {
            list.highlight = -1;
            list.leftDown();
            return;
        }
        list.highlight = Math.max(-1, Math.min(list.highlight + by, last));
    }

    // Comes in from the deadlines below, on the last session.
    function enterFromBelow() {
        list.highlight = list.timer.rowCount() - 1;
        input.forceActiveFocus();
    }

    // A click on a block puts its times into the input line, "10:00-11:30 +", to type the project;
    // with `widen`, a Shift+click, the times grow to cover the block too.
    function takeTimes(start: int, end: int, widen: bool) {
        const grow = widen && list.fromStart >= 0;
        list.fromStart = grow ? Math.min(list.fromStart, start) : start;
        list.fromEnd = grow ? Math.max(list.fromEnd, end) : end;
        const words = input.text.trim().split(/\s+/).slice(1).join(" ");
        list.editing = -1;
        input.text = `${list.clock(list.fromStart)}-${list.clock(list.fromEnd)} ${grow && words !== "" ? words : "+"}`;
        input.cursorPosition = input.length;
        input.forceActiveFocus();
    }

    // A click on a band highlights its session.
    function pick(number: int) {
        for (let row = 0; row < list.timer.rowCount(); ++row) {
            if (list.roleAt(row, TimerModel.NumberRole) === number) {
                list.highlight = row;
            }
        }
        input.forceActiveFocus();
    }

    // Enter: adds or saves what is typed.
    function enter() {
        if (input.text.trim() === "") {
            return;
        }
        const saved = list.editing >= 0 ? list.timer.change(list.editing, input.text) : list.timer.add(input.text);
        list.unreadable = !saved;
        if (saved) {
            list.editing = -1;
            list.fromStart = -1;
            input.clear();
        }
    }

    function startEditing() {
        if (list.highlight < 0) {
            return;
        }
        list.editing = list.roleAt(list.highlight, TimerModel.NumberRole);
        input.text = list.roleAt(list.highlight, TimerModel.LineRole);
    }

    function remove() {
        if (list.highlight < 0) {
            return;
        }
        list.timer.remove(list.roleAt(list.highlight, TimerModel.NumberRole));
        list.highlight = Math.min(list.highlight, list.timer.rowCount() - 1);
    }

    function clock(minutes: int): string {
        return `${String(Math.floor(minutes / 60)).padStart(2, "0")}:${String(minutes % 60).padStart(2, "0")}`;
    }

    implicitHeight: content.implicitHeight

    ColumnLayout {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        spacing: list.style.unit * 0.3

        Text {
            Layout.topMargin: list.style.unit * 0.8
            text: "TIME"
            color: list.style.dim
            font.family: list.style.mono
            font.pixelSize: list.style.unit * 0.55
            font.letterSpacing: list.style.unit * 0.1
        }

        // The input line.
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: input.implicitHeight + list.style.unit * 0.8
            radius: list.style.unit * 0.45
            color: list.style.withAlpha("black", 0.16)
            border.color: list.unreadable ? list.style.late : list.style.withAlpha(list.style.text, 0.08)

            TextInput {
                id: input

                objectName: "sessionInput"
                anchors.fill: parent
                anchors.leftMargin: list.style.unit * 0.6
                anchors.rightMargin: list.style.unit * 0.6
                verticalAlignment: TextInput.AlignVCenter
                focus: true
                clip: true
                color: list.style.text
                selectionColor: list.style.accent
                font.family: list.style.geometric
                font.pixelSize: list.style.unit * 0.75
                onTextChanged: list.unreadable = false

                Keys.onPressed: event => {
                    const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
                    const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
                    const empty = input.text === "";
                    const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                    if (enter && ctrl && list.timer.awaySince !== "") {
                        list.timer.stopAtAway();
                    } else if (enter) {
                        list.enter();
                    } else if (event.key === Qt.Key_Down) {
                        list.move(1);
                    } else if (event.key === Qt.Key_Up) {
                        list.move(-1);
                    } else if (ctrl && event.key === Qt.Key_E) {
                        list.startEditing();
                    } else if (shift && (event.key === Qt.Key_Delete || (event.key === Qt.Key_Backspace && empty))) {
                        list.remove();
                    } else if (ctrl && event.key === Qt.Key_Z) {
                        list.timer.undo();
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

                Text {
                    anchors.fill: parent
                    visible: input.text === ""
                    verticalAlignment: Text.AlignVCenter
                    text: list.editing >= 0 ? "times and a +project" : "9:30-11:05 +AidWalk"
                    color: list.style.dim
                    font: input.font
                }
            }
        }

        Text {
            visible: list.unreadable
            text: "times and a project: 9:30-11:05 +AidWalk"
            color: list.style.late
            font.family: list.style.mono
            font.pixelSize: list.style.unit * 0.5
        }

        // A forgotten timer: the offer to stop it where the user left.
        Text {
            objectName: "awayOffer"
            visible: list.timer.awaySince !== ""
            text: `away since ${list.timer.awaySince} · ⌃↵ stops ${list.timer.runningProject} at ${list.timer.awaySince}`
            color: list.style.soon
            font.family: list.style.mono
            font.pixelSize: list.style.unit * 0.55
        }

        Repeater {
            model: list.timer

            Item {
                id: row

                required property int index
                required property string project
                required property string note
                required property int start
                required property int end
                required property int minutes
                required property bool running
                required property bool overlaps
                required property real hue

                objectName: "session-" + index
                Layout.fillWidth: true
                implicitHeight: cells.implicitHeight + list.style.unit * 0.4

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

                    // The times, in the warning colour over another session: the day counts that
                    // time twice.
                    Text {
                        objectName: "times"
                        text: `${row.running ? "▶ " : ""}${list.clock(row.start)}–${row.running ? "" : list.clock(row.end)}`
                        color: row.overlaps ? list.style.late : list.style.mid
                        font.family: list.style.mono
                        font.pixelSize: list.style.unit * 0.55
                    }

                    Text {
                        text: row.project
                        color: list.style.projectColour(row.hue)
                        font.family: list.style.geometric
                        font.pixelSize: list.style.unit * 0.75
                    }

                    Text {
                        Layout.fillWidth: true
                        text: row.note
                        elide: Text.ElideRight
                        color: list.style.dim
                        font.family: list.style.geometric
                        font.pixelSize: list.style.unit * 0.7
                    }

                    Text {
                        text: list.style.duration(row.minutes * 60)
                        color: list.style.dim
                        font.family: list.style.mono
                        font.pixelSize: list.style.unit * 0.55
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        list.highlight = row.index;
                        input.forceActiveFocus();
                    }
                }
            }
        }
    }
}
