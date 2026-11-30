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

    // A click on a block, with its times in minutes since the day's midnight, and whether Shift
    // was down; a click on a band, with its session's number.
    signal blockClicked(int start, int end, bool widen)
    signal bandClicked(int number)
    signal untrackedClicked
    readonly property real minHourHeight: style.unit * 2.6
    readonly property real bandHeight: style.unit * 1.3
    readonly property real rulerWidth: style.unit * 2.2
    // The planned lane only on a day with timed events; without it the actual lane takes its room.
    readonly property bool planned: timed.length > 0
    readonly property real laneWidth: planned ? (width - rulerWidth - style.unit) / 2 : width - rulerWidth - style.unit * 0.8
    // The left edge of the actual lane's blocks.
    readonly property real actualX: rulerWidth + (planned ? laneWidth : 0) + style.unit * 0.8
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
                x: view.rulerWidth + view.style.unit * 0.3
                y: view.yOf(modelData.start)
                width: view.laneWidth - view.style.unit * 0.3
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
                readonly property real laneLeft: view.actualX - view.style.unit * 0.3
                readonly property real full: view.laneWidth + view.style.unit * 0.6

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
