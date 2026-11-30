pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The project column. At rest, the project with the nearest deadline (or the latest progress):
// its progress and next action, and the sizes of the GTD lists. Open, a GTD system: Page Up and Page Down step
// through the views (the project cards, next actions, waiting, someday, the inbox, the weekly
// review), each but the cards and the review a list
// that works like the todo column; Enter on a card opens that project's list, Esc comes back.
// See docs/design/gtd.md and docs/design/project-today.md.
FocusScope {
    id: column

    objectName: "projectColumn"

    required property Style style
    required property TodoModel todos
    required property ProjectModel project
    required property DeadlineModel deadlines
    required property TimerModel timer
    property bool active: false
    property bool open: false
    // The phone: the views' lists read touch, see TodoOpen.touch.
    property bool touch: false
    // The open view: an index into `views`, and the project opened from the cards, or empty.
    property int view: 0
    property string opened: ""
    // The view to come back to with Esc from a list the review opened, or -1.
    property int returnTo: -1
    // Whether Someday/Maybe was opened since the last review: the review's fourth step.
    property bool somedaySeen: false
    // The review's steps not done yet.
    readonly property int reviewSteps: [project.inboxCount > 0, project.stalled.length > 0, project.waitingPastCount > 0, !somedaySeen].filter(Boolean).length
    readonly property var views: [
        {
            "label": "PROJECTS",
            "name": "",
            "count": column.project.cards.length
        },
        {
            "label": "NEXT",
            "name": "next",
            "count": column.project.nextCount
        },
        {
            "label": "WAITING",
            "name": "waiting",
            "count": column.project.waitingCount
        },
        {
            "label": "SOMEDAY",
            "name": "someday",
            "count": column.project.somedayCount
        },
        {
            "label": "INBOX",
            "name": "inbox",
            "count": column.project.inboxCount
        },
        {
            "label": "REVIEW",
            "name": "",
            "count": column.reviewSteps
        }
    ]
    // The view name the list's TodoModel takes; see TodoModel::view.
    readonly property string listView: opened !== "" ? "+" + opened : views[view].name
    readonly property bool showsCards: view === 0 && opened === ""
    readonly property bool showsReview: view === 5
    // The project the column at rest shows: the first card.
    readonly property var focal: project.cards.length > 0 ? project.cards[0] : null
    readonly property var focalDeadline: focal && focal.deadline.title !== undefined ? focal.deadline : null
    // The timer's time on the focal project and on the opened one, or null without a session.
    readonly property var focalTimes: focal ? timer.projectTimes[focal.name] ?? null : null
    // The timer's time on the opened project, or null without a session.
    readonly property var openedTimes: timer.projectTimes[opened] ?? null
    // The opened project's card, or null for one without open todos.
    readonly property var openedCard: project.cards.find(card => card.name === opened) ?? null
    // Whether Ctrl+I is editing the opened project's outcome.
    property bool editingOutcome: false

    // A message for the panel's hint line.
    signal told(string message)
    // Touch (the phone): a row of a view's list was held; the app shows its menu for that list.
    signal held(TodoOpen list)

    function stepView(by: int) {
        column.show((column.view + by + column.views.length) % column.views.length);
        column.returnTo = -1;
    }

    function show(view: int) {
        column.view = view;
        column.opened = "";
        if (view === 3) {
            column.somedaySeen = true;
        }
    }

    function openProject(name: string) {
        column.opened = name;
    }

    function editOutcome() {
        column.editingOutcome = true;
        outcomeInput.text = column.project.outcome(column.opened);
        outcomeInput.forceActiveFocus();
    }

    function endOutcome() {
        column.editingOutcome = false;
        (content.item as Item)?.forceActiveFocus();
    }

    onOpenedChanged: editingOutcome = false
    // The column stays loaded when it opens, so it takes the keys itself.
    onOpenChanged: {
        column.opened = "";
        column.view = 0;
        column.returnTo = -1;
        if (open) {
            column.forceActiveFocus();
        }
    }
    // Keys the cards and the list leave alone come up here.
    Keys.onPressed: event => {
        if (!column.open) {
            return;
        }
        if (event.key === Qt.Key_PageDown) {
            column.stepView(1);
        } else if (event.key === Qt.Key_PageUp) {
            column.stepView(-1);
        } else if (event.key === Qt.Key_I && (event.modifiers & Qt.ControlModifier) && column.opened !== "") {
            column.editOutcome();
        } else if ((event.key === Qt.Key_Escape || event.key === Qt.Key_Back) && column.opened !== "") {
            column.opened = ""; // back to the cards, before the panel's step back
        } else if ((event.key === Qt.Key_Escape || event.key === Qt.Key_Back) && column.returnTo >= 0) {
            column.show(column.returnTo); // back to the review
            column.returnTo = -1;
        } else {
            return; // on to the panel
        }
        event.accepted = true;
    }

    // The list of a view other than the cards; the todo file is the panel's.
    TodoModel {
        id: viewTodos

        path: column.todos.path
        foldsPath: column.todos.foldsPath
        view: column.listView
    }

    // At rest: the project with the nearest deadline, or else the latest progress (the first
    // card), and the sizes of the GTD lists. See "The column at rest" in docs/design/gtd.md.
    ColumnLayout {
        anchors.fill: parent
        visible: !column.open
        spacing: column.style.unit * 0.7

        ColumnLabel {
            Layout.fillWidth: true
            style: column.style
            number: 2
            name: "Project"
            active: column.active
        }

        Text {
            objectName: "focalProject"
            Layout.fillWidth: true
            text: column.focal ? column.focal.name : "no project"
            elide: Text.ElideRight
            color: column.focal ? column.style.text : column.style.dim
            font.family: column.style.geometric
            font.weight: Font.Light
            font.pixelSize: column.style.unit * 2.9
        }

        Text {
            Layout.fillWidth: true
            visible: column.focal === null
            text: "Add +Name to a todo to start a project."
            wrapMode: Text.Wrap
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.62
        }

        Text {
            objectName: "focalDeadline"
            Layout.fillWidth: true
            visible: column.focal !== null
            text: !column.focal ? "" : column.focalDeadline ? `${column.focalDeadline.title} · ${column.style.deadlineLabel(column.focalDeadline.days, true).text} · ${column.focal.total - column.focal.done} left` : `${column.focal.total - column.focal.done} left`
            elide: Text.ElideRight
            color: column.focalDeadline ? column.style.deadlineLabel(column.focalDeadline.days, true).colour : column.style.mid
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.62
        }

        RowLayout {
            Layout.fillWidth: true
            visible: column.focal !== null
            spacing: column.style.unit * 0.6

            Item {
                Layout.fillWidth: true
                implicitHeight: column.style.unit * 0.4

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: column.style.hair
                }

                Rectangle {
                    width: column.focal ? parent.width * column.focal.done / Math.max(1, column.focal.total) : 0
                    height: parent.height
                    radius: height / 2
                    color: column.style.positive
                }
            }

            Text {
                text: column.focal ? `${column.focal.done}/${column.focal.total}` : ""
                color: column.style.mid
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.6
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: column.focal !== null
            spacing: column.style.unit * 0.5

            Text {
                text: column.focal && column.focal.stalled ? "STALLED" : "NEXT"
                color: column.focal && column.focal.stalled ? column.style.late : column.style.dim
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.55
                font.letterSpacing: column.style.unit * 0.08
            }

            Text {
                Layout.fillWidth: true
                text: !column.focal ? "" : column.focal.stalled ? "everything left is waiting" : column.focal.next
                elide: Text.ElideRight
                color: column.style.text
                font.family: column.style.geometric
                font.pixelSize: column.style.unit * 0.95
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: column.style.unit * 0.3
            implicitHeight: 1
            color: column.style.hair
        }

        // The sizes of the GTD lists; waiting todos past their follow-up date in the late colour.
        Row {
            objectName: "listSizes"
            spacing: column.style.unit * 0.8

            Repeater {
                model: [["INBOX", column.project.inboxCount], ["NEXT", column.project.nextCount], ["WAITING", column.project.waitingCount], ["SOMEDAY", column.project.somedayCount]]

                Text {
                    required property var modelData

                    text: `${modelData[0]} ${modelData[1]}`
                    color: column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.55
                    font.letterSpacing: column.style.unit * 0.08
                }
            }

            Text {
                visible: column.project.waitingPastCount > 0
                text: `${column.project.waitingPastCount} to follow up`
                color: column.style.late
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.55
            }
        }

        Text {
            objectName: "reviewAge"
            text: column.project.reviewDays < 0 ? "no weekly review yet" : column.project.reviewDays === 0 ? "reviewed today" : `review ${column.project.reviewDays} days ago`
            color: column.project.reviewDays < 0 || column.project.reviewDays > 7 ? column.style.late : column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.55
        }

        // This week's time on the focal project: the timer's, or the window titles' guess.
        Text {
            objectName: "focalTime"
            visible: column.focalTimes !== null || (column.focal !== null && column.focal.weekSeconds !== undefined)
            text: !visible ? "" : column.focalTimes ? `${column.style.duration(column.focalTimes.week * 60)} on ${column.focal.name} this week` : `~${column.style.duration(column.focal.weekSeconds)} on ${column.focal.name} this week`
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.55
        }

        Item {
            Layout.fillHeight: true
        }
    }

    // Open: the views across the top, then the cards or a list.
    ColumnLayout {
        anchors.fill: parent
        visible: column.open
        spacing: column.style.unit * 0.8

        // The views; on a phone's narrow column they wrap onto a second line.
        Flow {
            objectName: "viewTabs"
            Layout.fillWidth: true
            spacing: column.style.unit * 1.2

            Repeater {
                model: column.views

                Text {
                    required property int index
                    required property var modelData

                    text: `${modelData.label} ${modelData.count}`
                    color: index === column.view ? column.style.accent : column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.6
                    font.letterSpacing: column.style.unit * 0.1
                    font.underline: index === column.view

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.show(parent.index);
                            column.returnTo = -1;
                        }
                    }
                }
            }
        }

        // An opened project's head: its name, then the card's summary with its outcome, or for a
        // project without open todos the name alone. See docs/design/project-page.md.
        Text {
            Layout.fillWidth: true
            visible: column.opened !== ""
            text: column.opened
            elide: Text.ElideRight
            color: column.style.text
            font.family: column.style.geometric
            font.pixelSize: column.style.unit * 1.6
        }

        // At most a third of the column, so the list keeps the rest.
        Loader {
            Layout.fillWidth: true
            Layout.maximumHeight: column.height / 3
            clip: true
            active: column.openedCard !== null
            visible: active && !column.editingOutcome

            sourceComponent: ColumnLayout {
                spacing: column.style.unit * 0.5

                ProjectSummary {
                    objectName: "projectHead"
                    Layout.fillWidth: true
                    style: column.style
                    timer: column.timer
                    card: column.openedCard
                    showsName: false
                    hint: column.touch ? "" : "⌃I outcome · esc projects"
                }

                // The timer's weeks and last sessions, for a project that has any.
                ProjectTime {
                    Layout.fillWidth: true
                    visible: column.openedTimes !== null
                    style: column.style
                    times: column.openedTimes
                    hue: column.timer.hue(column.opened)
                }
            }
        }

        // Ctrl+I: the outcome in a line of its own; Enter writes it, Esc keeps the old one.
        Rectangle {
            Layout.fillWidth: true
            visible: column.editingOutcome
            implicitHeight: column.style.unit * 1.9
            radius: column.style.unit * 0.4
            color: column.style.withAlpha(column.style.text, 0.06)

            TextInput {
                id: outcomeInput

                objectName: "outcomeInput"
                anchors.fill: parent
                anchors.leftMargin: column.style.unit * 0.6
                anchors.rightMargin: column.style.unit * 0.6
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: column.style.text
                selectionColor: column.style.accent
                font.family: column.style.geometric
                font.pixelSize: column.style.unit * 0.85

                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        column.project.setOutcome(column.opened, outcomeInput.text);
                        column.endOutcome();
                    } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                        column.endOutcome();
                    } else {
                        return;
                    }
                    event.accepted = true;
                }

                Text {
                    anchors.fill: parent
                    visible: outcomeInput.text === ""
                    verticalAlignment: Text.AlignVCenter
                    text: "what done looks like, in one line"
                    color: column.style.dim
                    font: outcomeInput.font
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: "outcome"
                    color: column.style.accent
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.55
                }
            }
        }

        Loader {
            id: content

            Layout.fillWidth: true
            Layout.fillHeight: true
            focus: true
            active: column.open
            sourceComponent: column.showsCards ? cardsView : (column.showsReview ? reviewView : listOfView)
            onLoaded: (item as Item).forceActiveFocus()
        }
    }

    Component {
        id: cardsView

        ProjectCards {
            focus: true
            touch: column.touch
            style: column.style
            project: column.project
            deadlines: column.deadlines
            timer: column.timer
            onOpened: name => column.openProject(name)
        }
    }

    Component {
        id: reviewView

        ReviewView {
            focus: true
            style: column.style
            project: column.project
            somedaySeen: column.somedaySeen
            onStepOpened: view => {
                column.show(view);
                column.returnTo = 5;
            }
            onReviewed: column.somedaySeen = false
        }
    }

    Component {
        id: listOfView

        TodoOpen {
            id: viewList

            focus: true
            touch: column.touch
            pageKeys: false // Page Up and Page Down step the views
            style: column.style
            todos: viewTodos
            timer: column.timer
            onTold: message => column.told(message)
            onHeld: column.held(viewList)
        }
    }
}
