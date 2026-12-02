pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo
import org.kde.kirigami as Kirigami

// The panel: one glass slab with a metal edge, divided by hairlines into three columns, and a
// line of key hints. It opens as an overview; an open column is wider and the slab grows to
// `fullHeight`. See docs/design/widget.md, "Panel".
FocusScope {
    id: panel

    required property TodoModel todos
    required property ProjectModel project
    required property DeadlineModel deadlines
    required property TimerModel timer
    // A TodayModel, or in tests any object with its properties.
    required property var day
    // The evening wrap-up, and the timer's minutes on its day; none in tests that don't need it.
    property WrapUpModel wrapUp: null
    property int nightMinutes: 0
    // The column picked in the overview, and the open column (-1: none).
    property int focusColumn: 0
    property int openColumn: -1
    // The height of the slab while a column is open: the screen below the top bar.
    property real fullHeight: theme.unit * 40
    // Whether the evening wrap-up takes the panel, in place of the columns.
    property bool wrappingUp: false
    // The open column's content, which offers the hint line its keys; null on the overview.
    property var openContent: null

    // Whether the panel stays open while another window has the focus; Ctrl+P or the pin.
    property bool pinned: false
    // When the panel was last hidden, in milliseconds since the epoch; 0 for never.
    property real closedAt: 0

    // A short message in the hint line, such as why Ctrl+S did nothing; it fades after a while.
    property string notice: ""

    signal closeRequested

    // The panel is hidden at `now`, keeping every layer as it is.
    function hidden(now: real) {
        panel.closedAt = now;
    }

    // The panel shows again at `now`: within 5 minutes of closing, as it was left, else the
    // overview. See docs/design/interaction.md, "Opening again".
    function shown(now: real) {
        const keepFor = 5 * 60 * 1000;
        if (panel.closedAt === 0 || now - panel.closedAt > keepFor) {
            panel.open(-1);
            panel.focusColumn = 0;
        }
        panel.forceActiveFocus(); // the panel's focus scope gives it back to where it was
    }

    function tell(message: string) {
        panel.notice = message;
        noticeTimer.restart();
    }

    // Opens a column, or with -1 goes back to the overview.
    function open(column: int) {
        panel.wrappingUp = false;
        if (column >= 0) {
            panel.focusColumn = column;
        }
        panel.openColumn = column;
        if (column < 0) {
            panel.forceActiveFocus(); // the overview's keys are the panel's own
        }
    }

    // Ctrl+U: wrap-up on the wrap-up day while the today column shows today, else on its day,
    // which the today column then shows too, so its blocks are that day's.
    function wrapUpShownDay() {
        if (!panel.wrapUp) {
            return;
        }
        const key = panel.day.shownIsToday ? panel.wrapUp.day : panel.day.shownKey;
        panel.day.showDay(key);
        panel.wrapUp.shown = key;
        panel.wrappingUp = true;
    }

    // Steps one column left (-1) or right (+1), wrapping around.
    function step(by: int) {
        const next = (panel.focusColumn + by + 3) % 3;
        if (panel.openColumn >= 0) {
            panel.open(next);
        } else {
            panel.focusColumn = next;
        }
    }

    // In the overview the three columns share the width; an open column takes all of it, and
    // the tabs above it show the others.
    function weight(column: int): real {
        if (panel.openColumn < 0) {
            return 1;
        }
        return column === panel.openColumn ? 1 : 0;
    }

    implicitWidth: theme.unit * 62
    implicitHeight: openColumn < 0 && !wrappingUp ? theme.unit * 25 : fullHeight
    focus: true

    Keys.onPressed: event => {
        const overview = panel.openColumn < 0;
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        if (ctrl && event.key === Qt.Key_P) {
            panel.pinned = !panel.pinned;
        } else if (ctrl && shift && event.key === Qt.Key_S) {
            panel.timer.stop();
        } else if (ctrl && event.key === Qt.Key_U) {
            panel.wrapUpShownDay();
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Backtab) {
            panel.step(-1);
        } else if (event.key === Qt.Key_Right || event.key === Qt.Key_Tab) {
            panel.step(1);
        } else if (!ctrl && event.key >= Qt.Key_1 && event.key <= Qt.Key_3) {
            panel.open(event.key - Qt.Key_1);
        } else if (overview && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            panel.open(panel.focusColumn);
        } else if (event.key === Qt.Key_Escape) {
            if (overview) {
                panel.closeRequested();
            } else {
                panel.open(-1);
            }
        } else {
            return;
        }
        event.accepted = true;
    }

    PlasmaStyle {
        id: theme
    }

    Timer {
        id: noticeTimer

        interval: 4000
        onTriggered: panel.notice = ""
    }

    // The metal edge: light at the top, darker below, under the glass.
    Rectangle {
        id: edge

        anchors.fill: parent
        radius: theme.radius

        gradient: Gradient {
            GradientStop {
                position: 0
                color: theme.withAlpha(theme.text, 0.42)
            }

            GradientStop {
                position: 0.45
                color: theme.withAlpha(theme.text, 0.07)
            }

            GradientStop {
                position: 1
                color: theme.withAlpha(theme.text, 0.2)
            }
        }
    }

    Rectangle {
        id: glass

        anchors.fill: parent
        anchors.margins: 1
        radius: theme.radius - 1
        color: theme.glass

        // The paper theme's grain: a light fall-off to the edges and fine fibres of ink-coloured
        // dust, drawn once per size.
        Canvas {
            id: grain

            anchors.fill: parent
            visible: theme.paper
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const context = getContext("2d");
                context.reset();
                context.beginPath();
                context.roundedRect(0, 0, width, height, glass.radius, glass.radius);
                context.clip();
                const fallOff = context.createRadialGradient(width / 2, height / 3, 0, width / 2, height / 3, Math.max(width, height) * 0.75);
                fallOff.addColorStop(0, Qt.rgba(1, 1, 1, 0.18));
                fallOff.addColorStop(1, theme.withAlpha("#8a6d2f", 0.09));
                context.fillStyle = fallOff;
                context.fillRect(0, 0, width, height);
                for (let i = 0; i < width * height / 220; ++i) {
                    context.fillStyle = theme.withAlpha("#6b5428", Math.random() * 0.07);
                    context.fillRect(Math.random() * width, Math.random() * height, 1 + Math.random() * 2, 1);
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // The tabs, while a column is open: each column's label; a click opens it.
            Row {
                id: tabs

                visible: panel.openColumn >= 0 && !panel.wrappingUp
                Layout.fillWidth: true

                Repeater {
                    model: ["Todo", "Project", "Today"]

                    Item {
                        id: tab

                        required property int index
                        required property string modelData

                        width: tabs.width / 3
                        height: tabLabel.implicitHeight + theme.unit * 1.6

                        Rectangle {
                            anchors.fill: parent
                            visible: panel.openColumn === tab.index
                            color: theme.withAlpha(theme.text, 0.05)
                        }

                        Rectangle {
                            visible: tab.index > 0
                            width: 1
                            height: parent.height
                            color: theme.hair
                        }

                        ColumnLabel {
                            id: tabLabel

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: theme.unit * 1.4
                            anchors.rightMargin: theme.unit * 1.4
                            style: theme
                            number: tab.index + 1
                            name: tab.modelData
                            active: panel.openColumn === tab.index
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: panel.open(tab.index)
                        }
                    }
                }
            }

            Rectangle {
                visible: panel.openColumn >= 0 && !panel.wrappingUp
                Layout.fillWidth: true
                implicitHeight: 1
                color: theme.hair
            }

            // The evening wrap-up, in place of the columns; it fades in slowly, as the day ends.
            Loader {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: theme.unit * 1.4
                active: panel.wrappingUp
                visible: active
                focus: active
                onLoaded: {
                    (item as Item).forceActiveFocus();
                    calm.restart();
                }

                sourceComponent: WrapUp {
                    style: theme
                    model: panel.wrapUp
                    todos: panel.todos
                    day: panel.day
                    timer: panel.timer
                    onClosed: panel.open(-1)
                }

                OpacityAnimator on opacity {
                    id: calm

                    from: 0
                    to: 1
                    duration: Kirigami.Units.longDuration * 2
                    easing.type: Easing.InOutQuad
                }
            }

            Row {
                id: columns

                visible: !panel.wrappingUp
                Layout.fillWidth: true
                Layout.fillHeight: true

                Repeater {
                    model: 3

                    Item {
                        id: column

                        required property int index
                        readonly property bool picked: panel.openColumn === index || (panel.openColumn < 0 && panel.focusColumn === index)

                        width: columns.width * panel.weight(index) / (panel.weight(0) + panel.weight(1) + panel.weight(2))
                        height: columns.height
                        visible: panel.weight(index) > 0
                        clip: true

                        Rectangle {
                            visible: column.index > 0 && panel.openColumn < 0
                            width: 1
                            height: parent.height
                            color: theme.hair
                        }

                        MouseArea {
                            anchors.fill: parent
                            enabled: panel.openColumn !== column.index
                            onClicked: panel.open(column.index)
                        }

                        Loader {
                            id: loader

                            anchors.fill: parent
                            anchors.margins: theme.unit * 1.4
                            focus: panel.openColumn === column.index
                            sourceComponent: column.index === 0 && panel.openColumn === 0 ? todoOpen : [todoOverview, projectColumn, todayColumn][column.index]
                            onLoaded: {
                                if (panel.openColumn === column.index) {
                                    (item as Item).forceActiveFocus();
                                    fadeIn.restart();
                                }
                            }

                            // Sizes change at once: animating them resizes the window every
                            // frame. Only the opened column's content fades in, on the render
                            // thread.
                            OpacityAnimator {
                                id: fadeIn

                                target: column
                                from: 0.4
                                to: 1
                                duration: 120
                                easing.type: Easing.OutQuad
                            }
                        }

                        Binding {
                            target: panel
                            property: "openContent"
                            value: loader.item
                            when: panel.openColumn === column.index
                        }

                        Component {
                            id: todoOverview

                            TodoOverview {
                                style: theme
                                todos: panel.todos
                                active: column.picked
                            }
                        }

                        Component {
                            id: todoOpen

                            TodoOpen {
                                focus: true
                                style: theme
                                todos: panel.todos
                                timer: panel.timer
                                onTold: message => panel.tell(message)
                            }
                        }

                        Component {
                            id: projectColumn

                            ProjectColumn {
                                id: projectView

                                focus: true
                                style: theme
                                todos: panel.todos
                                project: panel.project
                                deadlines: panel.deadlines
                                timer: panel.timer
                                onTold: message => panel.tell(message)
                                onProjectPicked: name => {
                                    panel.open(column.index);
                                    projectView.openProject(name);
                                }
                                active: column.picked
                                open: panel.openColumn === column.index
                            }
                        }

                        Component {
                            id: todayColumn

                            TodayColumn {
                                style: theme
                                todos: panel.todos
                                deadlines: panel.deadlines
                                timer: panel.timer
                                day: panel.day
                                wrapUp: panel.wrapUp
                                nightMinutes: panel.nightMinutes
                                active: column.picked
                                open: panel.openColumn === column.index
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: theme.hair
            }

            // The hint line, with the pin at its right end.
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: theme.unit * 0.6
                Layout.leftMargin: theme.unit * 1.4
                spacing: theme.unit * 0.6

                Text {
                    objectName: "hintLine"

                    Layout.fillWidth: true
                    text: {
                        if (panel.notice !== "") {
                            return panel.notice;
                        }
                        if (panel.wrappingUp) {
                            return "↑↓ pick   ⇧↑↓ more   1–9 A–L sort   X split   C cut   ⌦ unsort   ⌃Z undo   ⇥ next   ⌃↵ done   esc leave";
                        }
                        if (panel.openColumn < 0) {
                            return "← →  pick     1 2 3  open     ↵  open     esc  close";
                        }
                        return panel.openContent?.hint ?? "";
                    }
                    color: theme.dim
                    font.family: theme.mono
                    font.pixelSize: theme.unit * 0.6
                    elide: Text.ElideRight
                }

                Kirigami.Icon {
                    objectName: "pin"

                    implicitWidth: theme.unit * 0.9
                    implicitHeight: theme.unit * 0.9
                    source: "window-pin"
                    isMask: true
                    color: panel.pinned ? theme.accent : theme.dim
                    opacity: panel.pinned || pinArea.containsMouse ? 1 : 0.5

                    MouseArea {
                        id: pinArea

                        anchors.fill: parent
                        anchors.margins: -theme.unit * 0.3
                        hoverEnabled: true
                        onClicked: panel.pinned = !panel.pinned
                    }
                }
            }
        }
    }
}
