pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The project column. At rest, one +project of the todo file: its name, a square per milestone
// and the current milestone with its next step. Open, a GTD system: Page Up and Page Down step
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
    readonly property var currentMilestone: project.current >= 0 ? project.milestones[project.current] : null
    readonly property var nextStep: currentMilestone ? currentMilestone.steps.find(step => !step.done) ?? null : null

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

    // At rest.
    ColumnLayout {
        anchors.fill: parent
        visible: !column.open
        spacing: column.style.unit * 0.95

        ColumnLabel {
            Layout.fillWidth: true
            style: column.style
            number: 2
            name: "Project"
            active: column.active
        }

        Text {
            Layout.fillWidth: true
            text: column.project.name || "no project"
            elide: Text.ElideRight
            color: column.project.name ? column.style.text : column.style.dim
            font.family: column.style.geometric
            font.weight: Font.Light
            font.pixelSize: column.style.unit * 2.9
        }

        Text {
            Layout.fillWidth: true
            visible: column.project.name === ""
            text: "Add +Name to a todo to start a project."
            wrapMode: Text.Wrap
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.62
        }

        // One square per milestone: filled when done, outlined in the accent colour when current.
        Flow {
            Layout.fillWidth: true
            visible: column.project.milestones.length > 0
            spacing: column.style.unit * 0.45

            Repeater {
                model: column.project.milestones

                Rectangle {
                    required property int index
                    required property var modelData
                    readonly property bool now: index === column.project.current

                    width: column.style.unit * 1.2
                    height: width
                    color: modelData.done ? column.style.mid : "transparent"
                    border.width: now ? 2 : (modelData.done ? 0 : 1)
                    border.color: now ? column.style.accent : column.style.dim
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: column.style.hair
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: column.currentMilestone !== null
            spacing: column.style.unit * 0.3

            Text {
                text: `MILESTONE ${column.project.current + 1} OF ${column.project.milestones.length}`
                color: column.style.dim
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.55
                font.letterSpacing: column.style.unit * 0.1
            }

            Text {
                Layout.fillWidth: true
                text: column.currentMilestone ? column.currentMilestone.title : ""
                elide: Text.ElideRight
                color: column.style.text
                font.family: column.style.geometric
                font.pixelSize: column.style.unit * 1.1
            }

            Text {
                Layout.fillWidth: true
                visible: column.nextStep !== null
                text: column.nextStep ? column.nextStep.title : ""
                elide: Text.ElideRight
                color: column.style.mid
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.62
            }
        }

        Text {
            visible: column.project.name !== "" && column.currentMilestone === null
            text: "ALL DONE"
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.55
            font.letterSpacing: column.style.unit * 0.1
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
