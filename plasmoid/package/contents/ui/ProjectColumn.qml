pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The project column. At rest, the project with the nearest deadline (or the latest progress):
// its progress and next action, and the sizes of the GTD lists. Open, a GTD system: Page Up and Page Down step
// through the views (the project cards, next actions, waiting, someday, the inbox), each a list
// that works like the todo column; Enter on a card opens that project's list, Esc comes back.
// See docs/design/gtd.md and docs/design/project-today.md.
FocusScope {
    id: column

    objectName: "projectColumn"

    required property Style style
    required property TodoModel todos
    required property ProjectModel project
    required property DeadlineModel deadlines
    property bool active: false
    property bool open: false
    // The open view: an index into `views`, and the project opened from the cards, or empty.
    property int view: 0
    property string opened: ""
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
        }
    ]
    // The view name the list's TodoModel takes; see TodoModel::view.
    readonly property string listView: opened !== "" ? "+" + opened : views[view].name
    readonly property bool showsCards: view === 0 && opened === ""
    // The project the column at rest shows: the first card.
    readonly property var focal: project.cards.length > 0 ? project.cards[0] : null
    readonly property var focalDeadline: focal && focal.deadline.title !== undefined ? focal.deadline : null

    // Tells the panel which project the column at rest shows: the last one opened.
    signal projectPicked(string name)

    function stepView(by: int) {
        column.view = (column.view + by + column.views.length) % column.views.length;
        column.opened = "";
    }

    function openProject(name: string) {
        column.opened = name;
        column.projectPicked(name);
    }

    // The column stays loaded when it opens, so it takes the keys itself.
    onOpenChanged: {
        column.opened = "";
        column.view = 0;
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
        } else if (event.key === Qt.Key_Escape && column.opened !== "") {
            column.opened = ""; // back to the cards, before the panel's step back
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
            visible: column.focal !== null && column.focal.weekSeconds !== undefined
            text: visible ? `${column.style.duration(column.focal.weekSeconds)} on ${column.focal.name} this week` : ""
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

        Row {
            objectName: "viewTabs"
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
                            column.view = parent.index;
                            column.opened = "";
                        }
                    }
                }
            }
        }

        // An opened project: its name, and the way back.
        RowLayout {
            Layout.fillWidth: true
            visible: column.opened !== ""

            Text {
                Layout.fillWidth: true
                text: column.opened
                elide: Text.ElideRight
                color: column.style.text
                font.family: column.style.geometric
                font.pixelSize: column.style.unit * 1.6
            }

            Text {
                text: "esc  projects"
                color: column.style.dim
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.55
            }
        }

        Loader {
            id: content

            Layout.fillWidth: true
            Layout.fillHeight: true
            focus: true
            active: column.open
            sourceComponent: column.showsCards ? cardsView : listOfView
            onLoaded: (item as Item).forceActiveFocus()
        }
    }

    Component {
        id: cardsView

        ProjectCards {
            focus: true
            style: column.style
            project: column.project
            deadlines: column.deadlines
            onOpened: name => column.openProject(name)
        }
    }

    Component {
        id: listOfView

        TodoOpen {
            focus: true
            style: column.style
            todos: viewTodos
        }
    }
}
