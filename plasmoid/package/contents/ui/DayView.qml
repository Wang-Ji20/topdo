pragma ComponentBehavior: Bound

import QtQuick
import io.github.wangji20.topdo

// The shown day as the open today column shows it: an hour ruler, the calendar's events in the
// planned lane, ActivityWatch's blocks in the actual lane, and on today a line at now. Empty hours
// fold into free bands; the hours share the height, and the view scrolls when they need more.
// See docs/design/activity.md, docs/design/calendar.md and docs/design/today-focus.md.
Flickable {
    id: view

    required property Style style
    // A TodayModel, or in tests any object with its properties.
    required property var day
    // The shown day's timed events.
    required property var timed
    // The timer, on the shown day: its sessions are bands behind the blocks. None in tests that
    // don't need it.
    property TimerModel timer: null

    // What the actual lane says when nothing tracks the day; untrackedClicked() is a tap on it.
    property string untracked: "ActivityWatch is not running"
    // Optional highlighted time range (minutes since midnight), used by wrap-up to sync with
    // the selected piece on the right.
    property int highlightStart: -1
    property int highlightEnd: -1
    // When true (in wrap-up), hovering shows a snapped timestamp line, clicking selects that
    // minute, and double-clicking requests a cut there.
    property bool cuttable: false

    // A click on a block, with its times in minutes since the day's midnight, and whether Shift
    // was down; a click on a band, with its session's number.
    signal blockClicked(int start, int end, bool widen)
    signal bandClicked(int number)
    signal untrackedClicked
    signal minuteClicked(int minute)
    signal cutRequested(int minute)
    readonly property real minHourHeight: style.unit * 2.6
    readonly property real bandHeight: style.unit * 1.3
    readonly property real rulerWidth: style.unit * 2.2
    readonly property real laneGap: style.unit * 0.3
    // The planned lane only on a day with timed events; the phone lane only when phone blocks exist.
    readonly property bool planned: timed.length > 0
    readonly property var phoneBlocks: day.phoneActivity ?? []
    readonly property bool hasPhone: phoneBlocks.length > 0
    readonly property real lanesTotal: Math.max(0, width - rulerWidth - style.unit * 1.0)
    readonly property real plannedWidth: planned ? (hasPhone ? lanesTotal * 0.24 : (lanesTotal - laneGap) / 2) : 0
    readonly property real actualWidth: {
        if (planned && hasPhone) {
            return lanesTotal * 0.48;
        }
        if (planned) {
            return (lanesTotal - laneGap) / 2;
        }
        if (hasPhone) {
            return (lanesTotal - laneGap) * 0.64;
        }
        return width - rulerWidth - style.unit * 0.8;
    }
    readonly property real phoneWidth: hasPhone ? Math.max(0, lanesTotal - (planned ? plannedWidth + laneGap : 0) - actualWidth - laneGap) : 0
    // Kept as alias for existing callers/tests.
    readonly property real laneWidth: actualWidth
    readonly property real plannedX: rulerWidth + style.unit * 0.3
    // The left edge of the actual (PC) lane's blocks.
    readonly property real actualX: planned ? plannedX + plannedWidth + style.unit * 0.5 : rulerWidth + style.unit * 0.8
    readonly property real phoneX: actualX + actualWidth + laneGap
    // Column headers aligned with the active lanes, for TodayColumn and WrapUp.
    readonly property var laneHeaders: {
        const list = [];
        if (planned) {
            list.push({
                "label": "PLANNED",
                "x": plannedX,
                "width": plannedWidth
            });
        }
        list.push({
            "label": hasPhone ? "PC" : "ACTUAL",
            "x": actualX,
            "width": actualWidth
        });
        if (hasPhone) {
            list.push({
                "label": "PHONE",
                "x": phoneX,
                "width": phoneWidth
            });
        }
        return list;
    }
    readonly property var stretches: day.stretches
    readonly property int shownHours: stretches.reduce((sum, stretch) => stretch.free ? sum : sum + stretch.to - stretch.from, 0)
    readonly property int bands: stretches.filter(stretch => stretch.free).length
    readonly property real hourHeight: Math.max(minHourHeight, (height - style.unit - bands * bandHeight) / Math.max(1, shownHours))
    // The top of each stretch.
    readonly property var tops: {
        const tops = [];
        let y = 0;
        for (const stretch of view.stretches) {
            tops.push(y);
            y += view.heightOf(stretch);
        }
        tops.push(y);
        return tops;
    }
    // The hours the ruler labels: the edges and inner hours of the shown stretches.
    readonly property var ruled: {
        const hours = [];
        for (const stretch of view.stretches) {
            for (let hour = stretch.from; hour <= stretch.to; ++hour) {
                if ((!stretch.free || hour === stretch.from || hour === stretch.to) && !hours.includes(hour)) {
                    hours.push(hour);
                }
            }
        }
        return hours;
    }

    function heightOf(stretch: var): real {
        return stretch.free ? view.bandHeight : (stretch.to - stretch.from) * view.hourHeight;
    }

    // Hours since the shown day's midnight, cut to the day.
    function hourOf(when: date): real {
        const hours = (when.getTime() - view.day.shownStart.getTime()) / 3600000;
        return Math.max(0, Math.min(24, hours));
    }

    // The y of an hour: in a shown stretch by the hour, in a free band by its share of the band.
    // Hours outside the timeline go to its edges.
    function yOfHour(hour: real): real {
        const stretches = view.stretches;
        for (let i = 0; i < stretches.length; ++i) {
            const stretch = stretches[i];
            if (hour < stretch.to || i === stretches.length - 1) {
                const into = Math.max(0, Math.min(hour, stretch.to) - stretch.from);
                const share = stretch.free ? into / (stretch.to - stretch.from) * view.bandHeight : into * view.hourHeight;
                return view.tops[i] + share;
            }
        }
        return 0;
    }

    function yOf(when: date): real {
        return view.yOfHour(view.hourOf(when));
    }

    // Inverse of yOfHour(): returns the minute (0..1440) at a y coordinate in the content item.
    function minuteAtY(y: real): int {
        const stretches = view.stretches;
        for (let i = 0; i < stretches.length; ++i) {
            const stretch = stretches[i];
            const top = view.tops[i];
            const bottom = view.tops[i + 1];
            if (y <= bottom || i === stretches.length - 1) {
                const span = Math.max(1, bottom - top);
                const frac = Math.max(0, Math.min(1, (y - top) / span));
                const hour = stretch.from + frac * (stretch.to - stretch.from);
                return Math.max(0, Math.min(1440, Math.round(hour * 60)));
            }
        }
        return 0;
    }

    function scrollToMinute(minute: int) {
        const target = view.yOfHour(minute / 60) - view.height / 3;
        view.contentY = Math.max(0, Math.min(Math.max(0, view.contentHeight - view.height), target));
    }

    // On today, scrolls so that now sits a third of the way down; on another day, to the top.
    function showNow() {
        const target = view.day.shownIsToday ? view.yOf(view.day.now) - view.height / 3 : 0;
        view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, target));
    }

    clip: true
    contentHeight: tops[tops.length - 1] + style.unit
    boundsBehavior: Flickable.StopAtBounds
    onVisibleChanged: if (visible)
        showNow()
    onStretchesChanged: showNow()
    Component.onCompleted: showNow()

    Item {
        width: view.width
        height: view.contentHeight
        y: view.style.unit * 0.5

        Repeater {
            model: view.ruled

            Item {
                id: hour

                required property int modelData

                y: view.yOfHour(hour.modelData)
                width: view.width

                Text {
                    y: -height / 2
                    text: String(hour.modelData % 24).padStart(2, "0")
                    color: view.style.dim
                    font.family: view.style.mono
                    font.pixelSize: view.style.unit * 0.5
                }

                Rectangle {
                    x: view.rulerWidth
                    width: view.width - view.rulerWidth
                    height: 1
                    color: view.style.hair
                    opacity: hour.modelData % 6 === 0 ? 1 : 0.5
                }
            }
        }

        // The free bands: "3 h free" across both lanes.
        Repeater {
            model: view.stretches.map((stretch, index) => ({
                        stretch,
                        index
                    })).filter(entry => entry.stretch.free)

            Rectangle {
                id: band

                required property var modelData

                objectName: "freeBand"
                x: view.rulerWidth
                y: view.tops[modelData.index]
                width: view.width - view.rulerWidth
                height: view.bandHeight
                color: view.style.withAlpha(view.style.hair, 0.1)

                Text {
                    anchors.centerIn: parent
                    text: `${band.modelData.stretch.to - band.modelData.stretch.from} h free`
                    color: view.style.dim
                    font.family: view.style.mono
                    font.pixelSize: view.style.unit * 0.5
                    font.letterSpacing: view.style.unit * 0.08
                }
            }
        }

        // The planned lane: the calendar's timed events, each in its calendar's colour.
        Repeater {
            model: view.timed

            Rectangle {
                id: planned

                required property var modelData
                readonly property color colour: modelData.colour ? modelData.colour : view.style.accent
                readonly property bool past: modelData.end <= view.day.now

                objectName: "planned-" + modelData.title
                x: view.plannedX
                y: view.yOf(modelData.start)
                width: view.plannedWidth
                height: Math.max(view.style.unit * 0.5, view.yOf(modelData.end) - y)
                radius: view.style.unit * 0.2
                color: view.style.withAlpha(colour, 0.14)
                border.width: 1
                border.color: colour
                opacity: past ? 0.6 : 1

                Text {
                    anchors.fill: parent
                    anchors.margins: view.style.unit * 0.25
                    text: planned.modelData.title
                    elide: Text.ElideRight
                    clip: true
                    color: view.style.text
                    font.family: view.style.geometric
                    font.pixelSize: view.style.unit * 0.6
                }
            }
        }

        // The timer's sessions: bands across the actual lane, in the project's colour, behind the
        // blocks. Two over each other share the lane. See docs/design/timer.md.
        Repeater {
            model: view.timer

            Rectangle {
                id: session

                required property int number
                required property string project
                required property int start
                required property int end
                required property bool running
                required property bool overlaps
                required property int lane
                required property real hue
                readonly property color colour: view.style.projectColour(hue)
                readonly property real laneLeft: view.actualX - view.style.unit * 0.15
                readonly property real full: view.actualWidth + (view.hasPhone ? view.laneGap + view.phoneWidth : 0) + view.style.unit * 0.3

                objectName: "band-" + project
                x: laneLeft + (overlaps ? lane * full / 2 : 0)
                y: view.yOfHour(start / 60) - view.style.unit * 0.15
                width: overlaps ? full / 2 : full
                height: Math.max(view.style.unit * 0.5, view.yOfHour(end / 60) - view.yOfHour(start / 60) + view.style.unit * 0.3)
                radius: view.style.unit * 0.3
                color: view.style.withAlpha(colour, 0.12)
                border.width: 1
                border.color: view.style.withAlpha(colour, 0.5)

                // A stripe of the project's colour at the right edge; blocks have theirs at the left.
                Rectangle {
                    anchors.right: parent.right
                    width: Math.max(2, view.style.unit * 0.18)
                    height: parent.height
                    radius: parent.radius
                    color: session.colour
                }

                Text {
                    objectName: "bandLabel"
                    z: 1 // over the blocks
                    anchors.right: parent.right
                    anchors.rightMargin: view.style.unit * 0.35
                    y: view.style.unit * 0.05
                    text: session.running ? `${session.project} ▶` : session.project
                    color: session.colour
                    font.family: view.style.mono
                    font.pixelSize: view.style.unit * 0.5
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: view.bandClicked(session.number)
                }
            }
        }

        // The actual lane: what ActivityWatch saw.
        Repeater {
            model: view.day.activity

            Rectangle {
                id: actual

                required property var modelData

                objectName: "block-" + modelData.app
                // Overlapping blocks take half the lane each, side by side.
                readonly property real half: (view.laneWidth - view.style.unit * 0.2) / 2

                x: view.actualX + (modelData.shared ? modelData.lane * (half + view.style.unit * 0.2) : 0)
                y: view.yOf(modelData.start)
                width: modelData.shared ? half : view.laneWidth
                height: Math.max(2, view.yOf(modelData.end) - y)
                radius: view.style.unit * 0.2
                color: view.style.withAlpha(view.style.appColour(modelData.colour), 0.3)

                // A stripe of the app's colour at the left edge.
                Rectangle {
                    width: Math.max(2, view.style.unit * 0.18)
                    height: parent.height
                    radius: parent.radius
                    color: view.style.appColour(actual.modelData.colour)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: mouse => {
                        const start = Math.round(view.hourOf(actual.modelData.start) * 60);
                        const end = Math.round(view.hourOf(actual.modelData.end) * 60);
                        view.blockClicked(start, end, (mouse.modifiers & Qt.ShiftModifier) !== 0);
                    }
                }

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: view.style.unit * 0.45
                    anchors.rightMargin: view.style.unit * 0.3
                    visible: parent.height >= view.style.unit * 0.7
                    // The phone's apps have no window title.
                    text: actual.modelData.title ? `${actual.modelData.app} · ${actual.modelData.title}` : actual.modelData.app
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                    clip: true
                    color: view.style.text
                    font.family: view.style.geometric
                    font.pixelSize: view.style.unit * 0.55
                }
            }
        }

        // The phone lane: synced Android usage blocks beside PC blocks.
        Repeater {
            model: view.phoneBlocks

            Rectangle {
                id: phoneBlock

                required property var modelData
                readonly property real half: (view.phoneWidth - view.style.unit * 0.15) / 2

                objectName: "phone-" + modelData.app
                x: view.phoneX + (modelData.shared ? modelData.lane * (half + view.style.unit * 0.15) : 0)
                y: view.yOf(modelData.start)
                width: modelData.shared ? half : view.phoneWidth
                height: Math.max(2, view.yOf(modelData.end) - y)
                radius: view.style.unit * 0.2
                color: view.style.withAlpha(view.style.appColour(modelData.colour), 0.26)

                Rectangle {
                    width: Math.max(2, view.style.unit * 0.16)
                    height: parent.height
                    radius: parent.radius
                    color: view.style.appColour(phoneBlock.modelData.colour)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: mouse => {
                        const start = Math.round(view.hourOf(phoneBlock.modelData.start) * 60);
                        const end = Math.round(view.hourOf(phoneBlock.modelData.end) * 60);
                        view.blockClicked(start, end, (mouse.modifiers & Qt.ShiftModifier) !== 0);
                    }
                    onDoubleClicked: mouse => {
                        if (view.cuttable) {
                            const snapped = Math.round(view.minuteAtY(phoneBlock.y + mouse.y) / 5) * 5;
                            view.cutRequested(snapped);
                        }
                    }
                }

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: view.style.unit * 0.35
                    anchors.rightMargin: view.style.unit * 0.2
                    visible: parent.height >= view.style.unit * 0.7
                    text: phoneBlock.modelData.app
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                    clip: true
                    color: view.style.text
                    font.family: view.style.geometric
                    font.pixelSize: view.style.unit * 0.5
                }
            }
        }

        // Wrap-up highlight: marks the selected piece's time range on the timeline.
        Rectangle {
            objectName: "timelineHighlight"
            visible: view.highlightStart >= 0 && view.highlightEnd > view.highlightStart
            x: view.rulerWidth
            y: visible ? view.yOfHour(view.highlightStart / 60) : 0
            width: view.width - view.rulerWidth
            height: visible ? Math.max(2, view.yOfHour(view.highlightEnd / 60) - y) : 0
            color: view.style.withAlpha(view.style.accent, 0.12)
            border.width: 1
            border.color: view.style.withAlpha(view.style.accent, 0.55)
            z: 2

            Rectangle {
                width: Math.max(2, view.style.unit * 0.2)
                height: parent.height
                color: view.style.accent
            }
        }

        // Wrap-up interactive hover hairline: click selects, double-click cuts at that minute.
        MouseArea {
            id: cutArea

            property int hoverMinute: -1

            visible: view.cuttable
            x: view.rulerWidth
            width: view.width - view.rulerWidth
            height: parent.height
            hoverEnabled: true
            z: 3
            onPositionChanged: mouse => {
                hoverMinute = Math.round(view.minuteAtY(mouse.y) / 5) * 5;
            }
            onExited: hoverMinute = -1
            onClicked: mouse => {
                view.minuteClicked(view.minuteAtY(mouse.y));
            }
            onDoubleClicked: mouse => {
                const snapped = Math.round(view.minuteAtY(mouse.y) / 5) * 5;
                view.cutRequested(snapped);
            }

            Rectangle {
                visible: cutArea.containsMouse && cutArea.hoverMinute >= 0
                y: cutArea.hoverMinute >= 0 ? view.yOfHour(cutArea.hoverMinute / 60) : 0
                width: cutArea.width
                height: 1
                color: view.style.accent

                Rectangle {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: cutLabel.implicitWidth + view.style.unit * 0.4
                    height: cutLabel.implicitHeight + view.style.unit * 0.15
                    radius: view.style.unit * 0.15
                    color: view.style.accent

                    Text {
                        id: cutLabel

                        anchors.centerIn: parent
                        text: cutArea.hoverMinute >= 0 ? `${String(Math.floor(cutArea.hoverMinute / 60)).padStart(2, "0")}:${String(cutArea.hoverMinute % 60).padStart(2, "0")}` : ""
                        color: view.style.paper
                        font.family: view.style.mono
                        font.pixelSize: view.style.unit * 0.45
                    }
                }
            }
        }

        Text {
            visible: !view.day.tracked && view.day.shownIsToday
            x: view.actualX
            y: view.yOf(view.day.now) + view.style.unit * 0.4
            width: view.laneWidth
            wrapMode: Text.WordWrap
            text: view.untracked
            color: view.style.dim
            font.family: view.style.mono
            font.pixelSize: view.style.unit * 0.55

            MouseArea {
                anchors.fill: parent
                onClicked: view.untrackedClicked()
            }
        }

        // Now, on today.
        Rectangle {
            objectName: "nowLine"
            visible: view.day.shownIsToday
            x: view.rulerWidth - view.style.unit * 0.3
            y: view.yOf(view.day.now)
            width: view.width - x
            height: 2
            color: view.style.accent

            Rectangle {
                y: -height / 2 + 1
                width: view.style.unit * 0.5
                height: width
                radius: width / 2
                color: view.style.accent
            }
        }
    }
}
