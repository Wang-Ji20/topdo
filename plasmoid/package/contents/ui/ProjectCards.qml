pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The Projects view of the open project column: one card per active project, and an input line
// that opens a new project, renames the highlighted one (Ctrl+E) or gives it a deadline (Ctrl+D).
// ↑ ↓ move the highlight, Enter opens a project. Keys it doesn't use go on to the column.
// See "Projects" in docs/design/gtd.md.
FocusScope {
    id: cards

    objectName: "projectCards"

    required property Style style
    required property ProjectModel project
    required property DeadlineModel deadlines
    required property TimerModel timer
    property int highlight: 0
    // What the input line does: "new" (open a project of that name), "rename" or "deadline".
    property string mode: "new"
    readonly property var current: project.cards[highlight] ?? null
    readonly property string typed: input.text.trim()

    // Asks the column to open a project's list.
    signal opened(string name)

    function move(by: int) {
        cards.highlight = Math.max(0, Math.min(cards.highlight + by, cards.project.cards.length - 1));
        list.positionViewAtIndex(cards.highlight, ListView.Contain);
    }

    function startRename() {
        if (cards.current) {
            cards.mode = "rename";
            input.text = cards.current.name;
        }
    }

    function startDeadline() {
        if (cards.current) {
            cards.mode = "deadline";
            input.clear();
        }
    }

    function cancel() {
        cards.mode = "new";
        input.clear();
    }

    // Enter: what the input line holds, or, empty, opens the highlighted project.
    function enter() {
        if (cards.mode === "rename") {
            if (cards.project.rename(cards.current.name, cards.typed.replace(/^\+/, ""))) {
                cards.cancel();
            }
        } else if (cards.mode === "deadline") {
            if (cards.deadlines.add(`${cards.typed} +${cards.current.name}`)) {
                cards.cancel();
            }
        } else if (cards.typed !== "") {
            const name = cards.typed.replace(/^\+/, "");
            if (!name.includes(" ")) {
                cards.opened(name);
            }
        } else if (cards.current) {
            cards.opened(cards.current.name);
        }
    }

    function sinceLabel(days: int): string {
        if (days < 0) {
            return "no progress yet";
        }
        return days === 0 ? "progress today" : days === 1 ? "last progress yesterday" : `last progress ${days} days ago`;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: cards.style.unit * 0.6

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: cards.style.unit * 1.9
            radius: cards.style.unit * 0.4
            color: cards.style.withAlpha(cards.style.text, 0.06)

            TextInput {
                id: input

                objectName: "cardsInput"
                anchors.fill: parent
                anchors.leftMargin: cards.style.unit * 0.6
                anchors.rightMargin: cards.style.unit * 0.6
                verticalAlignment: TextInput.AlignVCenter
                focus: true
                clip: true
                color: cards.style.text
                selectionColor: cards.style.accent
                font.family: cards.style.geometric
                font.pixelSize: cards.style.unit * 0.85

                Keys.onPressed: event => {
                    const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
                    const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                    if (enter && ctrl && cards.timer.awaySince !== "") {
                        cards.timer.stopAtAway();
                    } else if (enter) {
                        cards.enter();
                    } else if (event.key === Qt.Key_Down || (ctrl && event.key === Qt.Key_J)) {
                        cards.move(1);
                    } else if (event.key === Qt.Key_Up || (ctrl && event.key === Qt.Key_K)) {
                        cards.move(-1);
                    } else if (ctrl && event.key === Qt.Key_E) {
                        cards.startRename();
                    } else if (ctrl && event.key === Qt.Key_D) {
                        cards.startDeadline();
                    } else if (ctrl && (event.modifiers & Qt.ShiftModifier) === 0 && event.key === Qt.Key_S && cards.current) {
                        cards.timer.toggle(cards.current.name);
                    } else if (event.key === Qt.Key_Escape && (cards.mode !== "new" || input.text !== "")) {
                        cards.cancel();
                    } else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && input.text !== "") {
                        const by = event.key === Qt.Key_Left ? -1 : 1;
                        input.cursorPosition = Math.max(0, Math.min(input.cursorPosition + by, input.length));
                    } else {
                        return; // on to the text, or up to the column
                    }
                    event.accepted = true;
                }

                Text {
                    anchors.fill: parent
                    visible: input.text === ""
                    verticalAlignment: Text.AlignVCenter
                    text: cards.mode === "deadline" ? `12-08 CVPR submission   (for +${cards.current ? cards.current.name : ""})` : "a new project's name, or ↵ to open the highlighted one"
                    color: cards.style.dim
                    font: input.font
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: cards.mode !== "new"
                    text: cards.mode === "rename" ? "rename" : "deadline"
                    color: cards.style.accent
                    font.family: cards.style.mono
                    font.pixelSize: cards.style.unit * 0.55
                }
            }
        }

        Text {
            visible: cards.project.cards.length === 0
            text: "No projects yet: type a name and ↵, or add +Name to a todo."
            color: cards.style.dim
            font.family: cards.style.mono
            font.pixelSize: cards.style.unit * 0.62
        }

        ListView {
            id: list

            objectName: "cardList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: cards.style.unit * 0.5
            boundsBehavior: Flickable.StopAtBounds
            model: cards.project.cards

            delegate: Rectangle {
                id: card

                required property int index
                required property var modelData
                readonly property var deadline: modelData.deadline
                readonly property bool hasDeadline: deadline.title !== undefined
                readonly property int open: modelData.total - modelData.done
                readonly property int most: Math.max(1, ...modelData.weeks)
                // The timer's time on the project, or null without a session.
                readonly property var times: cards.timer.projectTimes[modelData.name] ?? null
                readonly property bool timing: cards.timer.running && cards.timer.runningProject === modelData.name

                objectName: "card-" + modelData.name
                width: ListView.view.width
                implicitHeight: body.implicitHeight + cards.style.unit * 1.2
                radius: cards.style.unit * 0.4
                color: index === cards.highlight ? cards.style.withAlpha(cards.style.accent, 0.12) : cards.style.withAlpha(cards.style.text, 0.03)
                border.width: index === cards.highlight ? 1 : 0
                border.color: cards.style.withAlpha(cards.style.accent, 0.5)

                ColumnLayout {
                    id: body

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: cards.style.unit * 0.7
                    spacing: cards.style.unit * 0.3

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            Layout.fillWidth: true
                            text: card.modelData.name
                            elide: Text.ElideRight
                            color: cards.style.text
                            font.family: cards.style.geometric
                            font.pixelSize: cards.style.unit * 1.15
                        }

                        Text {
                            objectName: "deadline"
                            visible: card.hasDeadline
                            text: card.hasDeadline ? `${card.deadline.title} · ${cards.style.deadlineLabel(card.deadline.days, true).text}` : ""
                            color: card.hasDeadline ? cards.style.deadlineLabel(card.deadline.days, true).colour : cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.6
                        }
                    }

                    // Progress: done out of all.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: cards.style.unit * 0.6

                        Item {
                            Layout.fillWidth: true
                            implicitHeight: cards.style.unit * 0.4

                            Rectangle {
                                anchors.fill: parent
                                radius: height / 2
                                color: cards.style.hair
                            }

                            Rectangle {
                                width: parent.width * card.modelData.done / Math.max(1, card.modelData.total)
                                height: parent.height
                                radius: height / 2
                                color: cards.style.positive
                            }
                        }

                        Text {
                            text: `${card.modelData.done}/${card.modelData.total}`
                            color: cards.style.mid
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.6
                        }

                        Text {
                            objectName: "pace"
                            visible: card.hasDeadline && card.open > 0
                            text: `${card.open} left · ${card.modelData.pace.toFixed(1)} a day`
                            color: cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }
                    }

                    // Done per week, the last 8, and the days since the last.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: cards.style.unit * 0.6

                        Row {
                            spacing: cards.style.unit * 0.12

                            Repeater {
                                model: card.modelData.weeks

                                Item {
                                    required property int modelData

                                    width: cards.style.unit * 0.45
                                    height: cards.style.unit * 1.0

                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: Math.max(1, parent.height * parent.modelData / card.most)
                                        color: parent.modelData > 0 ? cards.style.withAlpha(cards.style.positive, 0.8) : cards.style.hair
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: cards.sinceLabel(card.modelData.lastDone)
                            color: cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }
                    }

                    // Time spent: the timer's sessions, or without any the window titles that
                    // name the project, marked as a guess.
                    RowLayout {
                        Layout.fillWidth: true
                        visible: card.times !== null || card.modelData.weekSeconds !== undefined
                        spacing: cards.style.unit * 0.6

                        Text {
                            objectName: "timing"
                            visible: card.timing
                            text: `▶ ${cards.style.clock(cards.timer.runningMinutes)}`
                            color: cards.timer.overdue ? cards.style.late : cards.style.projectColour(cards.timer.hue(card.modelData.name))
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.6
                        }

                        Text {
                            objectName: "awayOffer"
                            visible: card.timing && cards.timer.awaySince !== ""
                            text: `away since ${cards.timer.awaySince} · ⌃↵ stops it there`
                            color: cards.style.soon
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }

                        Text {
                            objectName: "timeSpent"
                            Layout.fillWidth: true
                            text: {
                                const d = minutes => cards.style.duration(minutes * 60);
                                if (card.times) {
                                    return `${d(card.times.today)} today · ${d(card.times.week)} this week · ${d(card.times.all)} in all`;
                                }
                                return card.modelData.weekSeconds === undefined ? "" : `~${cards.style.duration(card.modelData.weekSeconds)} this week, from window titles`;
                            }
                            elide: Text.ElideRight
                            color: cards.style.mid
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: cards.style.unit * 0.5

                        Text {
                            text: card.modelData.stalled ? "STALLED" : "NEXT"
                            color: card.modelData.stalled ? cards.style.late : cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                            font.letterSpacing: cards.style.unit * 0.08
                        }

                        Text {
                            Layout.fillWidth: true
                            text: card.modelData.stalled ? "everything left is waiting" : card.modelData.next
                            elide: Text.ElideRight
                            color: card.modelData.stalled ? cards.style.dim : cards.style.text
                            font.family: cards.style.geometric
                            font.pixelSize: cards.style.unit * 0.8
                        }

                        Text {
                            visible: card.modelData.nextTags.length > 0
                            text: card.modelData.nextTags.join("  ")
                            color: cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        cards.highlight = card.index;
                        cards.opened(card.modelData.name);
                    }
                }
            }
        }
    }
}
