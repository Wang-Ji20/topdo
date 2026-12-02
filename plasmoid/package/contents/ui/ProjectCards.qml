pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The Projects view of the open project column: one card per active project, and an input line
// that opens a new project, renames the highlighted one (Ctrl+E), gives it a deadline (Ctrl+D) or
// writes its outcome (Ctrl+I).
// ↑ ↓ move the highlight, Enter opens a project. Keys it doesn't use go on to the column.
// See "Projects" in docs/design/gtd.md.
FocusScope {
    id: cards

    objectName: "projectCards"

    required property Style style
    required property ProjectModel project
    required property DeadlineModel deadlines
    required property TimerModel timer
    // The phone: the input line waits for a tap, so the soft keyboard stays closed.
    property bool touch: false
    property int highlight: 0
    // What the input line does: "new" (open a project of that name), "rename", "deadline" or
    // "outcome".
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

    function startOutcome() {
        if (cards.current) {
            cards.mode = "outcome";
            input.text = cards.current.outcome;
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
        } else if (cards.mode === "outcome") {
            if (cards.project.setOutcome(cards.current.name, cards.typed)) {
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
                focus: !cards.touch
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
                    } else if (ctrl && event.key === Qt.Key_I) {
                        cards.startOutcome();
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
                    objectName: "cardsPlaceholder"
                    anchors.fill: parent
                    visible: input.text === ""
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: cards.mode === "deadline" ? `12-08 CVPR submission   (for +${cards.current ? cards.current.name : ""})` : cards.mode === "outcome" ? "what done looks like, in one line" : cards.touch ? "a new project's name" : "a new project's name, or ↵ to open the highlighted one"
                    color: cards.style.dim
                    font: input.font
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: cards.mode !== "new"
                    text: cards.mode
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
                id: cardItem

                required property int index
                required property var modelData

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

                    ProjectSummary {
                        Layout.fillWidth: true
                        style: cards.style
                        timer: cards.timer
                        card: cardItem.modelData
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: cards.style.unit * 0.5

                        Text {
                            text: cardItem.modelData.stalled ? "STALLED" : cardItem.modelData.next === "" && cardItem.modelData.later !== "" ? "LATER" : "NEXT"
                            color: cardItem.modelData.stalled ? cards.style.late : cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                            font.letterSpacing: cards.style.unit * 0.08
                        }

                        Text {
                            Layout.fillWidth: true
                            objectName: "cardNext"

                            text: {
                                const card = cardItem.modelData;
                                if (card.stalled) {
                                    return "everything left is waiting";
                                }
                                if (card.next === "" && card.later !== "") {
                                    return `${card.later} · ${Qt.locale().toString(card.laterStart, "ddd d MMM")}`;
                                }
                                return card.next;
                            }
                            elide: Text.ElideRight
                            color: cardItem.modelData.stalled ? cards.style.dim : cards.style.text
                            font.family: cards.style.geometric
                            font.pixelSize: cards.style.unit * 0.8
                        }

                        Text {
                            visible: cardItem.modelData.nextTags.length > 0
                            text: cardItem.modelData.nextTags.join("  ")
                            color: cards.style.dim
                            font.family: cards.style.mono
                            font.pixelSize: cards.style.unit * 0.55
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        cards.highlight = cardItem.index;
                        cards.opened(cardItem.modelData.name);
                    }
                }
            }
        }
    }
}
