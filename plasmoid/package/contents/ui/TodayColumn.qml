pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The today column: the day's events from the KDE calendar. At rest, one focus large: an event
// when it is near, else today's plan, the running timer, or what is left of the day; and the day as
// a strip from 00:00 to 24:00 with a ring at now. Open, any day, today
// first (Page Up, Page Down; Esc back to today): its hours as planned and as ActivityWatch saw them, empty ones
// folded, and beside it the month, the week's agenda, time per app and the day's todos. See
// docs/design/project-today.md, docs/design/activity.md, docs/design/calendar.md and
// docs/design/today-focus.md.
ColumnLayout {
    id: today

    required property Style style
    required property TodoModel todos
    required property DeadlineModel deadlines
    // The timer, its day bound to the shown day: the bands and the TIME section.
    required property TimerModel timer
    // A TodayModel, or in tests a FakeDay.
    required property var day
    // The evening wrap-up: its night and the day it belongs to; none in tests that don't need it.
    property WrapUpModel wrapUp: null
    // The timer's minutes on the wrap-up day.
    property int nightMinutes: 0
    property bool active: false
    property bool open: false
    // The phone: one column that a page scrolls, taps instead of keys. See docs/design/phone.md,
    // "Touch".
    property bool touch: false

    // The panel's hint line while the column is open.
    readonly property string hint: "12-08 title ↵ deadline   9:30-11:05 +project ↵ time (↑ from deadlines)   ↑↓ pick   ⌃E edit   ⇧⌦ remove   ⇞⇟ day   ⇥ column   esc back"
    readonly property var timed: day.events.filter(event => !event.allDay)
    readonly property var allDay: day.events.filter(event => event.allDay)
    readonly property var next: day.next >= 0 ? day.events[day.next] : null
    readonly property var near: day.near >= 0 ? day.events[day.near] : null
    // An event further off keeps one quiet line: today's next, or the first of the coming days.
    readonly property string later: {
        if (next && !near) {
            return `${clock(next.start)}  ${next.title}`;
        }
        return day.later.title !== undefined ? `${day.later.dayLabel} ${clock(day.later.start)}  ${day.later.title}` : "";
    }
    // Today's plan: the todos planned for today (Ctrl+T), open and done.
    readonly property var plan: todos.todayTodos.filter(todo => todo.planned)
    readonly property var planOpen: plan.filter(todo => !todo.done)
    readonly property bool night: wrapUp !== null && wrapUp.night
    // The night's day looked back on, and the day after it, the next one's plan.
    readonly property var nightPlan: night ? todos.plans[wrapUp.day] ?? [] : []
    readonly property var nextPlan: night ? (todos.plans[nextKey(wrapUp.day)] ?? []).filter(todo => !todo.done) : []
    // Today in the done dots, whose days after today come last, as -1.
    readonly property int todayIndex: todos.doneWeeks.length - 1 - todos.doneWeeks.filter(count => count < 0).length
    // The focus at rest, the first row of docs/design/today-focus.md that applies.
    readonly property string lead: {
        if (near) {
            return "event";
        }
        if (planOpen.length > 0 && !night) {
            return "plan";
        }
        if (timer.running) {
            return "timer";
        }
        if (night) {
            return "night";
        }
        if (plan.length > 0) {
            return "done";
        }
        return todos.openCount > 0 ? "invite" : "clear";
    }
    readonly property var shownTimed: day.shownEvents.filter(event => !event.allDay)
    // The clock the column shows, to the minute: the day's own clock moves only every 30 seconds.
    property date shownNow: new Date()

    // Hours since today's midnight, clamped to the day: an event from yesterday starts at 0.
    // With touch, a tap on "tap to allow usage access": the phone opens Android's settings.
    signal allowTracking

    function hourOf(when: date): real {
        const midnight = new Date(today.day.now);
        midnight.setHours(0, 0, 0, 0);
        const hours = (when.getTime() - midnight.getTime()) / 3600000;
        return Math.max(0, Math.min(24, hours));
    }

    function clock(when: date): string {
        return Qt.formatTime(when, "HH:mm");
    }

    // The "yyyy-MM-dd" key of the day after `key`.
    function nextKey(key: string): string {
        const [year, month, date] = key.split("-").map(Number);
        return Qt.formatDate(new Date(year, month - 1, date + 1), "yyyy-MM-dd");
    }

    spacing: style.unit * 0.95
    // Closed, the column shows today again.
    onOpenChanged: if (!open)
        day.showToday()
    // Keys the deadline input leaves alone come up here.
    Keys.onPressed: event => {
        if (!today.open) {
            return;
        }
        if (event.key === Qt.Key_PageDown) {
            today.day.stepDay(1);
        } else if (event.key === Qt.Key_PageUp) {
            today.day.stepDay(-1);
        } else if (event.key === Qt.Key_Escape && !today.day.shownIsToday) {
            today.day.showToday(); // a step back before the panel's
        } else {
            return;
        }
        event.accepted = true;
    }

    ColumnLabel {
        visible: !today.open // the panel's tabs show it
        Layout.fillWidth: true
        style: today.style
        number: 3
        name: "Today"
        active: today.active
    }

    Timer {
        interval: 1000
        repeat: true
        running: today.visible
        triggeredOnStart: true
        onTriggered: today.shownNow = new Date()
    }

    // The date and the time.
    RowLayout {
        objectName: "dateLine"
        spacing: today.style.unit * 0.6

        Text {
            text: today.shownNow.toLocaleDateString(Qt.locale(), "dddd d MMMM")
            color: today.style.mid
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        Text {
            text: Qt.formatTime(today.shownNow, "HH:mm")
            color: today.style.text
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }
    }

    Text {
        objectName: "focal"
        Layout.fillWidth: true
        text: {
            switch (today.lead) {
            case "event":
                return today.clock(today.near.start);
            case "plan":
                return today.planOpen[0].title;
            case "timer":
                return today.style.clock(today.timer.runningMinutes);
            case "done":
                return "all done";
            case "night":
                return "good night";
            case "invite":
                return "no plan yet";
            }
            return "all clear";
        }
        elide: Text.ElideRight
        color: {
            switch (today.lead) {
            case "done":
                return today.style.positive;
            case "invite":
                return today.style.dim;
            case "timer":
                return today.timer.overdue ? today.style.late : today.style.text;
            }
            return today.style.text;
        }
        font.family: today.style.geometric
        font.weight: Font.Light
        // A time is set larger than words.
        font.pixelSize: today.style.unit * (today.lead === "event" || today.lead === "timer" ? 4.2 : 1.9)
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: -today.style.unit * 0.4
        spacing: today.style.unit * 0.2

        // The event's title, or the running timer's project and note.
        Text {
            objectName: "nextTitle"
            Layout.fillWidth: true
            visible: today.lead === "event" || today.lead === "timer"
            text: today.lead === "event" ? today.near.title : [today.timer.runningProject, today.timer.runningNote].filter(Boolean).join(" · ")
            elide: Text.ElideRight
            color: today.lead === "timer" ? today.style.projectColour(today.timer.hue(today.timer.runningProject)) : today.style.text
            font.family: today.style.geometric
            font.pixelSize: today.style.unit * 1.1
        }

        // The countdown, the plan's progress, the project's time today, or a hint.
        Text {
            objectName: "focusDetail"
            Layout.fillWidth: true
            visible: text !== ""
            text: {
                switch (today.lead) {
                case "event":
                    return today.day.countdown;
                case "plan":
                    return `${"●".repeat(today.plan.length - today.planOpen.length)}${"○".repeat(today.planOpen.length)}  ${today.plan.length - today.planOpen.length} of ${today.plan.length} done`;
                case "timer":
                    return `${today.style.duration(60 * (today.timer.projectTimes[today.timer.runningProject]?.today ?? 0))} today`;
                case "night":
                    return [today.nightPlan.length > 0 ? `${today.nightPlan.filter(todo => todo.done).length} of ${today.nightPlan.length} planned` : "", today.nightMinutes > 0 ? `${today.style.duration(today.nightMinutes * 60)} on projects` : ""].filter(Boolean).join(" · ");
                case "invite":
                    return today.touch ? "hold a todo to plan it for today" : "1 opens the todos · Ctrl+T plans one";
                case "clear":
                    return today.todos.doneWeeks[today.todayIndex] > 0 ? `${today.todos.doneWeeks[today.todayIndex]} done today` : "";
                }
                return "";
            }
            elide: Text.ElideRight
            color: today.lead === "event" ? today.style.accent : today.style.dim
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        // Under the plan, a running timer keeps one quiet line.
        Text {
            objectName: "runningLine"
            visible: today.lead === "plan" && today.timer.running
            text: `▶ ${today.timer.runningProject} ${today.style.clock(today.timer.runningMinutes)}`
            color: today.timer.overdue ? today.style.late : today.style.projectColour(today.timer.hue(today.timer.runningProject))
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        // At night: wrap-up still to do, or the first todo planned for the next day.
        Text {
            objectName: "nightNext"
            Layout.fillWidth: true
            visible: today.lead === "night" && text !== ""
            text: !today.night || !today.wrapUp.wrappedUp ? (today.touch ? "wrap-up waits on the desktop" : "Ctrl+U wraps up the day") : (today.nextPlan.length > 0 ? `tomorrow  ${today.nextPlan[0].title}` : "")
            elide: Text.ElideRight
            color: today.wrapUp?.wrappedUp ? today.style.mid : today.style.dim
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        // A plan all done: what got done, then room for another.
        Repeater {
            model: today.lead === "done" ? today.plan.slice(0, 5) : []

            Text {
                required property var modelData

                Layout.fillWidth: true
                text: "●  " + modelData.title
                elide: Text.ElideRight
                color: today.style.dim
                font.family: today.style.geometric
                font.pixelSize: today.style.unit * 0.75
            }
        }

        Text {
            visible: today.lead === "done"
            text: (today.plan.length > 5 ? `+ ${today.plan.length - 5} more   ` : "") + (today.touch ? "hold a todo to plan another" : "Ctrl+T plans another")
            color: today.style.dim
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        Text {
            objectName: "laterLine"
            Layout.fillWidth: true
            visible: today.lead !== "event" && today.later !== ""
            text: "next  " + today.later
            elide: Text.ElideRight
            color: today.style.mid
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }

        Text {
            Layout.fillWidth: true
            visible: today.allDay.length > 0
            text: "all day · " + today.allDay.map(event => event.title).join(" · ")
            elide: Text.ElideRight
            color: today.style.mid
            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.62
        }
    }

    // At rest: up to 3 nearest deadlines as horizontal bars, each with its project and full title
    // on the left and a large countdown on the right. See docs/design/deadlines.md.
    ColumnLayout {
        objectName: "nearestDeadlines"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.topMargin: today.style.unit * 0.2
        visible: !today.open && today.deadlines.nearest.length > 0
        spacing: today.style.unit * 0.4

        SectionLabel {
            Layout.topMargin: 0
            text: "DEADLINES"
        }

        Repeater {
            model: today.deadlines.nearest

            Rectangle {
                id: block

                required property int index
                required property var modelData
                readonly property string project: modelData.projects && modelData.projects.length > 0 ? modelData.projects[0] : ""
                readonly property int days: modelData.days
                // Soft warm-orange emphasis for approaching deadlines (8–14 days).
                readonly property color approachingColour: Qt.tint(today.style.text, today.style.withAlpha(today.style.soon, 0.45))
                readonly property color countColour: days <= 0 ? today.style.late : days <= 7 ? today.style.soon : days <= 14 ? approachingColour : today.style.text
                readonly property color unitColour: days <= 0 ? today.style.late : days <= 7 ? today.style.soon : days <= 14 ? today.style.withAlpha(today.style.soon, 0.75) : today.style.dim
                readonly property color accentColour: days <= 0 ? today.style.late : days <= 7 ? today.style.soon : days <= 14 ? today.style.withAlpha(today.style.soon, 0.65) : project !== "" ? today.style.projectColour(today.timer.hue(project)) : today.style.mid

                objectName: "deadlineBlock-" + index
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: today.style.unit * 2.5
                Layout.maximumHeight: today.style.unit * 3.8
                implicitHeight: today.style.unit * 3.1
                radius: today.style.unit * 0.4
                color: today.style.withAlpha(today.style.text, 0.05)
                border.width: 1
                border.color: today.style.hair
                clip: true

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 4
                    color: block.accentColour
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: today.style.unit * 0.75
                    anchors.rightMargin: today.style.unit * 0.65
                    spacing: today.style.unit * 0.6

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: today.style.unit * 0.12

                        RowLayout {
                            Layout.fillWidth: true
                            visible: block.project !== ""
                            spacing: today.style.unit * 0.3

                            Rectangle {
                                implicitWidth: today.style.unit * 0.36
                                implicitHeight: implicitWidth
                                radius: width / 2
                                color: block.project !== "" ? today.style.projectColour(today.timer.hue(block.project)) : "transparent"
                            }

                            Text {
                                Layout.fillWidth: true
                                text: block.project
                                elide: Text.ElideRight
                                color: today.style.mid
                                font.family: today.style.mono
                                font.pixelSize: today.style.unit * 0.56
                            }
                        }

                        Text {
                            objectName: "deadlinePrimary"
                            Layout.fillWidth: true
                            text: block.modelData.title
                            elide: Text.ElideRight
                            color: today.style.text
                            font.family: today.style.geometric
                            font.pixelSize: today.style.unit * (block.project !== "" ? 0.84 : 0.9)
                        }
                    }

                    Row {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: today.style.unit * 0.15

                        Text {
                            id: countText

                            objectName: "deadlineCount"
                            text: block.days < 0 ? String(-block.days) : String(block.days)
                            color: block.countColour
                            font.family: today.style.geometric
                            font.weight: Font.Light
                            font.pixelSize: today.style.unit * 1.95
                        }

                        Text {
                            anchors.baseline: countText.baseline
                            text: block.days < 0 ? "late" : block.days === 0 ? "today" : "d"
                            color: block.unitColour
                            font.family: today.style.mono
                            font.pixelSize: today.style.unit * 0.56
                        }
                    }
                }
            }
        }

        Item {
            Layout.fillHeight: true
            visible: today.deadlines.nearest.length < 3
        }
    }

    Item {
        Layout.fillHeight: true
        visible: !today.open && today.deadlines.nearest.length === 0
    }

    // Open: the day as planned and as it happened, and a summary beside it; with touch, below it.
    GridLayout {
        Layout.fillWidth: true
        Layout.fillHeight: !today.touch
        visible: today.open
        columns: today.touch ? 1 : 2
        columnSpacing: today.style.unit * 1.6
        rowSpacing: today.style.unit * 1.2

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: !today.touch
            spacing: today.style.unit * 0.3

            // The shown day, and the keys that step it.
            RowLayout {
                Layout.fillWidth: true
                spacing: today.style.unit * 0.6

                // It gives way with an ellipsis, so the row never widens a narrow column.
                Text {
                    objectName: "shownDay"
                    Layout.fillWidth: today.touch
                    Layout.minimumWidth: 0
                    elide: Text.ElideRight
                    text: today.day.shownStart.toLocaleDateString(Qt.locale(), today.touch ? "ddd d MMMM" : "dddd d MMMM")
                    color: today.day.shownIsToday ? today.style.accent : today.style.text
                    font.family: today.style.geometric
                    font.pixelSize: today.style.unit * 0.85
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    // With touch, the "today" tap takes its place on another day: a phone's row is
                    // too narrow for both.
                    visible: !today.touch || today.day.shownIsToday
                    elide: Text.ElideRight
                    text: today.day.agenda.length > 0 ? today.day.agenda[0].relative : ""
                    color: today.style.mid
                    font.family: today.style.mono
                    font.pixelSize: today.style.unit * 0.55
                }

                Text {
                    visible: !today.touch
                    text: today.day.shownIsToday ? "pgup pgdn  day" : "pgup pgdn  day   esc  today"
                    color: today.style.dim
                    font.family: today.style.mono
                    font.pixelSize: today.style.unit * 0.5
                }

                // Touch: the taps that step the day, in place of Page Up, Page Down and Esc.
                Repeater {
                    model: today.touch ? [
                        {
                            "name": "backToToday",
                            "label": "today",
                            "step": 0
                        },
                        {
                            "name": "previousDay",
                            "label": "‹",
                            "step": -1
                        },
                        {
                            "name": "nextDay",
                            "label": "›",
                            "step": 1
                        }
                    ] : []

                    Text {
                        required property var modelData

                        objectName: modelData.name
                        visible: modelData.step !== 0 || !today.day.shownIsToday
                        leftPadding: today.style.unit * 0.4
                        rightPadding: today.style.unit * 0.4
                        text: modelData.label
                        color: modelData.step === 0 ? today.style.accent : today.style.mid
                        font.family: today.style.mono
                        font.pixelSize: modelData.step === 0 ? today.style.unit * 0.6 : today.style.unit * 1.1

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -today.style.unit * 0.3 // a finger's worth
                            onClicked: parent.modelData.step === 0 ? today.day.showToday() : today.day.stepDay(parent.modelData.step)
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                implicitHeight: today.style.unit * 0.9

                Repeater {
                    model: dayView.laneHeaders

                    Text {
                        required property var modelData

                        x: modelData.x
                        width: modelData.width
                        text: modelData.label
                        elide: Text.ElideRight
                        color: today.style.dim
                        font.family: today.style.mono
                        font.pixelSize: today.style.unit * 0.55
                        font.letterSpacing: today.style.unit * 0.1
                    }
                }
            }

            DayView {
                id: dayView

                objectName: "dayView"
                Layout.fillWidth: true
                Layout.fillHeight: !today.touch
                Layout.preferredHeight: today.touch ? today.style.unit * 22 : -1 // the page scrolls
                style: today.style
                day: today.day
                timed: today.shownTimed
                timer: today.timer
                onBlockClicked: (start, end, widen) => sessionList.takeTimes(start, end, widen)
                onBandClicked: number => sessionList.pick(number)
                untracked: today.touch ? "tap to allow usage access" : "ActivityWatch is not running"
                onUntrackedClicked: today.allowTracking()
            }
        }

        // The summary: it scrolls when the deadlines and the rest are more than the column holds.
        Flickable {
            id: summaryView

            objectName: "summaryView"
            Layout.fillWidth: today.touch
            Layout.preferredWidth: today.touch ? today.width : today.width * 0.42
            Layout.fillHeight: !today.touch
            Layout.preferredHeight: today.touch ? summary.implicitHeight : -1
            interactive: !today.touch
            contentHeight: summary.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: summary

                width: summaryView.width
                spacing: today.style.unit * 0.3

                MonthGrid {
                    objectName: "month"
                    Layout.fillWidth: true
                    style: today.style
                    day: today.day
                    deadlines: today.deadlines
                }

                Agenda {
                    objectName: "agenda"
                    Layout.fillWidth: true
                    style: today.style
                    day: today.day
                    deadlines: today.deadlines
                }

                // Only with a tracker: without one the day view's actual lane already says so.
                SectionLabel {
                    visible: today.day.tracked && today.day.shownStart <= today.day.now
                    text: today.day.shownIsToday ? "SO FAR TODAY" : (today.touch ? "ON THE PHONE" : "AT THE COMPUTER")
                }

                Text {
                    objectName: "soFar"

                    visible: today.day.tracked && today.day.shownStart <= today.day.now
                    text: `${today.style.duration(today.day.activeSeconds)} ${today.touch ? "on the phone" : "at the computer"}`
                    color: today.style.text
                    font.family: today.style.geometric
                    font.pixelSize: today.style.unit * 1.0
                }

                Repeater {
                    model: today.day.apps.slice(0, 5)

                    RowLayout {
                        id: app

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: today.style.unit * 0.6

                        Text {
                            Layout.preferredWidth: today.style.unit * 6
                            text: app.modelData.app
                            elide: Text.ElideRight
                            color: today.style.mid
                            font.family: today.style.geometric
                            font.pixelSize: today.style.unit * 0.7
                        }

                        Item {
                            Layout.fillWidth: true
                            implicitHeight: today.style.unit * 0.35

                            Rectangle {
                                width: parent.width * app.modelData.seconds / today.day.apps[0].seconds
                                height: parent.height
                                radius: height / 2
                                color: today.style.appColour(app.modelData.colour) // the legend of the actual lane
                            }
                        }

                        Text {
                            Layout.preferredWidth: today.style.unit * 3.6
                            horizontalAlignment: Text.AlignRight
                            text: today.style.duration(app.modelData.seconds)
                            color: today.style.dim
                            font.family: today.style.mono
                            font.pixelSize: today.style.unit * 0.55
                        }
                    }
                }

                // Synced phone usage summary on the desktop, kept apart from computer time so
                // overlapping use isn't double-counted.
                Text {
                    visible: !today.touch && (today.day.phoneSeconds ?? 0) > 0
                    text: `${today.style.duration(today.day.phoneSeconds ?? 0)} on the phone`
                    color: today.style.text
                    font.family: today.style.geometric
                    font.pixelSize: today.style.unit * 0.85
                }

                Repeater {
                    model: today.touch ? [] : (today.day.phoneApps ?? []).slice(0, 5)

                    RowLayout {
                        id: phoneApp

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: today.style.unit * 0.6

                        Text {
                            Layout.preferredWidth: today.style.unit * 6
                            text: phoneApp.modelData.app
                            elide: Text.ElideRight
                            color: today.style.mid
                            font.family: today.style.geometric
                            font.pixelSize: today.style.unit * 0.65
                        }

                        Item {
                            Layout.fillWidth: true
                            implicitHeight: today.style.unit * 0.3

                            Rectangle {
                                width: parent.width * phoneApp.modelData.seconds / Math.max(1, (today.day.phoneApps ?? [
                                        {
                                            "seconds": 1
                                        }
                                    ])[0].seconds)
                                height: parent.height
                                radius: height / 2
                                color: today.style.appColour(phoneApp.modelData.colour)
                            }
                        }

                        Text {
                            Layout.preferredWidth: today.style.unit * 3.6
                            horizontalAlignment: Text.AlignRight
                            text: today.style.duration(phoneApp.modelData.seconds)
                            color: today.style.dim
                            font.family: today.style.mono
                            font.pixelSize: today.style.unit * 0.55
                        }
                    }
                }

                // The timer's time per project on the shown day; the bars are the bands' legend.
                SectionLabel {
                    objectName: "projectsToday"
                    visible: today.timer.dayMinutes > 0
                    text: `${today.day.shownIsToday ? "PROJECTS TODAY" : "PROJECTS"}  ${today.style.duration(today.timer.dayMinutes * 60)}`
                }

                Repeater {
                    model: today.timer.dayProjects

                    RowLayout {
                        id: projectTime

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: today.style.unit * 0.6

                        Text {
                            Layout.preferredWidth: today.style.unit * 6
                            text: projectTime.modelData.project
                            elide: Text.ElideRight
                            color: today.style.mid
                            font.family: today.style.geometric
                            font.pixelSize: today.style.unit * 0.7
                        }

                        Item {
                            Layout.fillWidth: true
                            implicitHeight: today.style.unit * 0.35

                            Rectangle {
                                width: parent.width * projectTime.modelData.minutes / today.timer.dayProjects[0].minutes
                                height: parent.height
                                radius: height / 2
                                color: today.style.projectColour(projectTime.modelData.hue)
                            }
                        }

                        Text {
                            Layout.preferredWidth: today.style.unit * 3.6
                            horizontalAlignment: Text.AlignRight
                            text: today.style.duration(projectTime.modelData.minutes * 60)
                            color: today.style.dim
                            font.family: today.style.mono
                            font.pixelSize: today.style.unit * 0.55
                        }
                    }
                }

                // Planned for today (Ctrl+T in the todo column), then due today.
                SectionLabel {
                    visible: today.day.shownIsToday && today.todos.todayTodos.length > 0
                    text: "TODAY'S TODOS"
                }

                Repeater {
                    model: today.day.shownIsToday ? today.todos.todayTodos : []

                    Text {
                        required property var modelData

                        Layout.fillWidth: true
                        text: (modelData.done ? "●  " : "○  ") + modelData.title
                        elide: Text.ElideRight
                        color: modelData.done ? today.style.dim : today.style.mid
                        font.strikeout: modelData.done
                        font.family: today.style.geometric
                        font.pixelSize: today.style.unit * 0.75
                    }
                }

                SessionList {
                    id: sessionList

                    objectName: "sessionList"
                    Layout.fillWidth: true
                    style: today.style
                    timer: today.timer
                    onLeftDown: deadlineList.enterFromAbove()
                }

                DeadlineList {
                    id: deadlineList

                    Layout.fillWidth: true
                    focus: true
                    style: today.style
                    deadlines: today.deadlines
                    todos: today.todos
                    onLeftUp: sessionList.enterFromBelow()
                }
            }
        }
    }

    component SectionLabel: Text {
        Layout.topMargin: today.style.unit * 0.8
        color: today.style.dim
        font.family: today.style.mono
        font.pixelSize: today.style.unit * 0.55
        font.letterSpacing: today.style.unit * 0.1
    }

    // The day strip, at rest: a scale from 00 to 24, the events as bars with their start times
    // above them, the timer's sessions as thin bands below it, and a ring at now. See "The column
    // at rest" in docs/design/calendar.md and "The day strip" in docs/design/today-focus.md.
    Item {
        id: strip

        objectName: "strip"

        readonly property real line: today.style.unit * 1.3
        // The events whose start time fits: a label that would run into the one before is left
        // out.
        readonly property var labelled: {
            const gap = today.style.unit * 0.4;
            let free = 0;
            return today.timed.filter(event => {
                const x = strip.xOf(today.hourOf(event.start));
                if (x < free) {
                    return false;
                }
                free = x + startMetrics.width + gap;
                return true;
            });
        }

        function xOf(hour: real): real {
            return Math.max(0, Math.min(1, hour / 24)) * strip.width;
        }

        // Without an event or a session it would be a scale with nothing on it.
        visible: !today.open && (today.timed.length > 0 || today.timer.busy.length > 0)
        Layout.fillWidth: true
        implicitHeight: today.style.unit * 2.6

        TextMetrics {
            id: startMetrics

            font.family: today.style.mono
            font.pixelSize: today.style.unit * 0.48
            text: "00:00"
        }

        Repeater {
            model: strip.labelled

            Text {
                required property var modelData

                objectName: "startLabel"
                x: Math.min(strip.xOf(today.hourOf(modelData.start)), strip.width - width)
                text: today.clock(modelData.start)
                color: modelData.end > today.day.now ? today.style.mid : today.style.dim
                font: startMetrics.font
            }
        }

        Rectangle {
            y: strip.line
            width: parent.width
            height: 1
            color: today.style.hair
        }

        // A tick every 3 hours, taller every 6.
        Repeater {
            model: 9

            Rectangle {
                required property int index

                x: Math.min(strip.xOf(index * 3), strip.width - width)
                y: strip.line
                width: 1
                height: today.style.unit * (index % 2 === 0 ? 0.35 : 0.2)
                color: today.style.hair
            }
        }

        Repeater {
            model: today.timed

            Rectangle {
                required property var modelData

                x: strip.xOf(today.hourOf(modelData.start))
                y: strip.line - height / 2
                width: Math.max(2, strip.xOf(today.hourOf(modelData.end)) - x)
                height: today.style.unit * 0.4
                color: modelData.end > today.day.now ? today.style.mid : today.style.dim
            }
        }

        // The timer's sessions of today, in their projects' colours.
        Repeater {
            model: today.timer

            Rectangle {
                required property int start
                required property int end
                required property real hue

                objectName: "stripSession"
                x: strip.xOf(start / 60)
                y: strip.line + today.style.unit * 0.25
                width: Math.max(2, strip.xOf(end / 60) - x)
                height: today.style.unit * 0.25
                radius: height / 2
                color: today.style.projectColour(hue)
            }
        }

        Rectangle {
            x: strip.xOf(today.hourOf(today.day.now)) - width / 2
            y: strip.line - height / 2
            width: today.style.unit * 0.75
            height: width
            radius: width / 2
            color: today.style.glass
            border.width: 2
            border.color: today.style.accent
        }

        Repeater {
            model: [0, 6, 12, 18, 24]

            Text {
                required property int modelData

                x: Math.max(0, Math.min(strip.xOf(modelData) - width / 2, strip.width - width))
                y: strip.line + today.style.unit * 0.7
                text: String(modelData).padStart(2, "0")
                color: today.style.dim
                font.family: today.style.mono
                font.pixelSize: today.style.unit * 0.48
            }
        }
    }
}
