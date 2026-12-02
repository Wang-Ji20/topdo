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

            // The timer: time.txt beside todo.txt; its day is the today column's.
            TimerModel {
                id: timerModel

                day: todayModel.shownKey
            }

            // Today's events from Android's calendar, for the today column.
            TodayModel {
                id: todayModel

                sessions: timerModel.busy
            }

            // Only for the today column's good night: the evening pass itself is the desktop's.
            WrapUpModel {
                id: wrapUpModel

                projects: projectModel.cards.map(card => card.name)
            }

            // The timer on the wrap-up day, for the good night's sum.
            TimerModel {
                id: nightTimer

                path: timerModel.path
                day: wrapUpModel.day
            }

            // The phone's usage records carry no window titles, so no time per project from them.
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

            Sync {
                id: phoneSync

                phone: true
                path: setup.phoneDir
            }

            Component.onCompleted: {
                setup.exportPhoneUsage(7);
                setup.scheduleUsageUpload();
            }

            // The badge on the home screen: the desktop badge's next todo, counts and next event.
            HomeBadge {
                title: todoModel.nextTitle || "all done"
                detail: {
                    const next = todayModel.next >= 0 ? todayModel.events[todayModel.next] : null;
                    return [`${todoModel.openCount} open`, todoModel.lateCount > 0 ? `${todoModel.lateCount} late` : "", next ? `${Qt.formatTime(next.start, "HH:mm")} ${next.title}` : ""].filter(part => part !== "").join(" · ");
                }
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
                        readonly property list<string> states: [sync.state, ddlSync.state, timeSync.state, projectsSync.state, phoneSync.state]

                        text: states.includes("failed") ? "sync failed" : states.includes("offline") ? "offline" : sync.state
                        color: states.includes("failed") ? style.late : style.dim
                        font.family: style.mono
                    }

                    ToolButton {
                        text: "sync"
                        onClicked: {
                            setup.exportPhoneUsage(7);
                            sync.syncNow();
                            ddlSync.syncNow();
                            timeSync.syncNow();
                            projectsSync.syncNow();
                            phoneSync.syncNow();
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

                    // A margin at the sides, as the other pages have.
                    Item {
                        clip: true

                        ProjectColumn {
                            anchors.fill: parent
                            anchors.leftMargin: style.unit * 0.75
                            anchors.rightMargin: style.unit * 0.75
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
                    }

                    // The today column is one long page on the phone, and the page scrolls.
                    Flickable {
                        clip: true
                        contentHeight: todayColumn.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds

                        TodayColumn {
                            id: todayColumn

                            x: style.unit * 0.75
                            width: parent.width - 2 * x
                            touch: true
                            style: style
                            todos: todoModel
                            deadlines: deadlineModel
                            timer: timerModel
                            day: todayModel
                            wrapUp: wrapUpModel
                            nightMinutes: nightTimer.dayMinutes
                            active: true
                            open: true
                            onAllowTracking: setup.allowUsageAccess()
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: style.unit * 0.5
                    // A file that can't be read or written shows until it can.
                    visible: text !== ""
                    text: [todoModel.error, deadlineModel.error, timerModel.error, app.notice].filter(line => line !== "").join("\n")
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

                // Paper behind the items: Material's own menu background left the list showing through.
                background: Rectangle {
                    implicitWidth: style.unit * 14
                    color: style.paperColour
                    border.color: style.hair
                    radius: style.unit * 0.3
                }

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

                MenuItem {
                    text: "Copy"
                    onTriggered: app.menuList.copyTodo(false)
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
