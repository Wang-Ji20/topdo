pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.github.wangji20.topdo
import topdo.app

// The phone app: set up sync once, then the widget's columns as tabs, read with touch, synced like
// the desktop widget. Paper and ink, as the paper theme. See docs/design/phone.md.
ApplicationWindow {
    id: window

    readonly property color ink: style.text

    visible: true
    title: "topdo"
    color: style.paperColour
    // Qt's controls (tabs, buttons, the menu) in the paper theme's colours, not Android's.
    Material.theme: Material.Light
    Material.background: style.paperColour
    Material.foreground: style.text
    Material.accent: style.accent
    Material.primary: style.accent

    // The grid unit follows the system font, as Kirigami's does on the desktop.
    FontMetrics {
        id: fontMetrics
    }

    Style {
        id: style

        theme: "paper"
        unit: fontMetrics.height
    }

    PhoneSetup {
        id: setup
    }

    Loader {
        anchors.fill: parent
        sourceComponent: setup.configured ? list : setupForm
    }

    Component {
        id: setupForm

        ColumnLayout {
            spacing: 12

            Label {
                Layout.fillWidth: true
                Layout.margins: 24
                wrapMode: Text.WordWrap
                color: window.ink
                text: "Connect topdo to your sync server. The address and token are the ones you set up with wrangler (see the user manual)."
            }

            TextField {
                id: server

                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                placeholderText: "https://topdo.<account>.workers.dev"
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
            }

            TextField {
                id: token

                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                placeholderText: "token"
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }

            Label {
                id: problem

                Layout.fillWidth: true
                Layout.leftMargin: 24
                wrapMode: Text.WordWrap
                color: style.late
            }

            Button {
                Layout.leftMargin: 24
                text: "Connect"
                onClicked: problem.text = setup.save(server.text.trim(), token.text)
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }

    Component {
        id: list

        Item {
            id: app

            // The list whose row was held: the menu acts on its highlighted todo.
            property TodoOpen menuList
            property string notice

            function showMenu(list: TodoOpen) {
                app.menuList = list;
                menu.popup();
            }

            function tell(message: string) {
                app.notice = message;
                noticeTimer.restart();
            }

            TodoModel {
                id: todoModel
            }

            // Deadlines: ddl.txt beside todo.txt.
            DeadlineModel {
                id: deadlineModel
            }

            // The timer: time.txt beside todo.txt.
            TimerModel {
                id: timerModel
            }

            // No ActivityWatch on the phone, so no time per project from it.
            ProjectModel {
                id: projectModel

                todos: todoModel
                deadlines: deadlineModel
            }

            // The same files the widget syncs, but the journal: wrap-up is the desktop's.
            Sync {
                id: sync

                path: todoModel.path
            }

            Sync {
                id: ddlSync

                path: deadlineModel.path
            }

            Sync {
                id: timeSync

                path: timerModel.path
            }

            Sync {
                id: projectsSync

                path: projectModel.outcomesPath
            }

            Timer {
                id: noticeTimer

                interval: 4000
                onTriggered: app.notice = ""
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: style.unit * 0.5

                    Label {
                        Layout.fillWidth: true
                        text: timerModel.running ? `▶ +${timerModel.runningProject}  ${style.clock(timerModel.runningMinutes)}` : ""
                        color: style.accent
                        font.family: style.mono
                    }

                    Label {
                        readonly property list<string> states: [sync.state, ddlSync.state, timeSync.state, projectsSync.state]

                        text: states.includes("failed") ? "sync failed" : states.includes("offline") ? "offline" : sync.state
                        color: states.includes("failed") ? style.late : style.dim
                        font.family: style.mono
                    }

                    ToolButton {
                        text: "sync"
                        onClicked: {
                            sync.syncNow();
                            ddlSync.syncNow();
                            timeSync.syncNow();
                            projectsSync.syncNow();
                        }
                    }
                }

                SwipeView {
                    id: pages

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: tabs.currentIndex
                    clip: true

                    // Each page clips itself: the swipe view keeps its neighbours beside it.
                    TodoOpen {
                        id: todoList

                        clip: true
                        touch: true
                        style: style
                        todos: todoModel
                        timer: timerModel
                        onTold: message => app.tell(message)
                        onHeld: app.showMenu(todoList)
                    }

                    ProjectColumn {
                        clip: true
                        touch: true
                        active: true
                        open: true
                        style: style
                        todos: todoModel
                        project: projectModel
                        deadlines: deadlineModel
                        timer: timerModel
                        onTold: message => app.tell(message)
                        onHeld: list => app.showMenu(list)
                    }

                    // Until the phone reads its calendar: the timer's day and the deadlines.
                    Flickable {
                        contentHeight: today.implicitHeight
                        clip: true

                        ColumnLayout {
                            id: today

                            width: parent.width
                            spacing: style.unit * 0.5

                            Label {
                                Layout.margins: style.unit * 0.5
                                text: timerModel.dayMinutes > 0 ? `${style.clock(timerModel.dayMinutes)} timed today` : "nothing timed today"
                                color: style.mid
                                font.family: style.mono
                            }

                            Button {
                                Layout.leftMargin: style.unit * 0.5
                                visible: timerModel.running
                                text: `stop +${timerModel.runningProject}`
                                onClicked: timerModel.stop()
                            }

                            DeadlineList {
                                Layout.fillWidth: true
                                style: style
                                deadlines: deadlineModel
                            }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: style.unit * 0.5
                    visible: app.notice !== ""
                    text: app.notice
                    wrapMode: Text.WordWrap
                    color: style.mid
                }

                TabBar {
                    id: tabs

                    Layout.fillWidth: true
                    Material.background: style.paperColour
                    currentIndex: pages.currentIndex

                    TabButton {
                        text: `Todo ${todoModel.openCount}`
                    }

                    TabButton {
                        text: "Project"
                    }

                    TabButton {
                        text: "Today"
                    }
                }
            }

            // What the desktop does with keys, for the held todo. See docs/design/phone.md, "Touch".
            Menu {
                id: menu

                MenuItem {
                    text: "Add a subtask"
                    onTriggered: app.menuList.startSubtask()
                }

                MenuItem {
                    text: "For today"
                    onTriggered: app.menuList.togglePlanned()
                }

                MenuItem {
                    text: "Start or stop the timer"
                    onTriggered: app.menuList.toggleTimer()
                }

                MenuItem {
                    text: "Waiting for"
                    onTriggered: app.menuList.toggleWaiting()
                }

                MenuItem {
                    text: "Someday"
                    onTriggered: app.menuList.toggleSomeday()
                }

                MenuSeparator {}

                MenuItem {
                    text: "Move up"
                    onTriggered: app.menuList.nudge(TodoModel.Direction.Up)
                }

                MenuItem {
                    text: "Move down"
                    onTriggered: app.menuList.nudge(TodoModel.Direction.Down)
                }

                MenuItem {
                    text: "Make a subtask"
                    onTriggered: app.menuList.nudge(TodoModel.Direction.In)
                }

                MenuItem {
                    text: "Out of its parent"
                    onTriggered: app.menuList.nudge(TodoModel.Direction.Out)
                }

                MenuSeparator {}

                MenuItem {
                    text: "Remove"
                    onTriggered: app.menuList.remove()
                }
            }
        }
    }
}
