pragma ComponentBehavior: Bound

import QtQuick

// The day from 00:00 to 24:00 as the open today column shows it: an hour ruler, the calendar's
// events in the planned lane, ActivityWatch's blocks in the actual lane, and a line at now. It
// scrolls, and opens with now in view. See docs/design/activity.md.
Flickable {
    id: view

    required property Style style
    // A TodayModel, or in tests any object with its properties.
    required property var day
    required property var timed
    readonly property real hourHeight: style.unit * 2.6
    readonly property real rulerWidth: style.unit * 2.2
    readonly property real laneWidth: (width - rulerWidth - style.unit) / 2

    // Hours since today's midnight, clamped to the day.
    function hourOf(when: date): real {
        const midnight = new Date(view.day.now);
        midnight.setHours(0, 0, 0, 0);
        const hours = (when.getTime() - midnight.getTime()) / 3600000;
        return Math.max(0, Math.min(24, hours));
    }

    function yOf(when: date): real {
        return view.hourOf(when) * view.hourHeight;
    }

    // Scrolls so that now sits a third of the way down.
    function showNow() {
        const target = view.yOf(view.day.now) - view.height / 3;
        view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, target));
    }

    clip: true
    contentHeight: hourHeight * 24 + style.unit
    boundsBehavior: Flickable.StopAtBounds
    onVisibleChanged: if (visible)
        showNow()
    Component.onCompleted: showNow()

    Item {
        width: view.width
        height: view.contentHeight
        y: view.style.unit * 0.5

        Repeater {
            model: 25

            Item {
                id: hour

                required property int index

                y: hour.index * view.hourHeight
                width: view.width

                Text {
                    y: -height / 2
                    text: String(hour.index % 24).padStart(2, "0")
                    color: view.style.dim
                    font.family: view.style.mono
                    font.pixelSize: view.style.unit * 0.5
                }

                Rectangle {
                    x: view.rulerWidth
                    width: view.width - view.rulerWidth
                    height: 1
                    color: view.style.hair
                    opacity: hour.index % 6 === 0 ? 1 : 0.5
                }
            }
        }

        // The planned lane: the calendar's timed events.
        Repeater {
            model: view.timed

            Rectangle {
                id: planned

                required property var modelData
                readonly property bool past: modelData.end <= view.day.now

                x: view.rulerWidth + view.style.unit * 0.3
                y: view.yOf(modelData.start)
                width: view.laneWidth - view.style.unit * 0.3
                height: Math.max(view.style.unit * 0.5, view.yOf(modelData.end) - y)
                radius: view.style.unit * 0.2
                color: view.style.withAlpha(view.style.accent, 0.12)
                border.width: 1
                border.color: view.style.accent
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

        // The actual lane: what ActivityWatch saw.
        Repeater {
            model: view.day.activity

            Rectangle {
                id: actual

                required property var modelData

                objectName: "block-" + modelData.app
                // Overlapping blocks take half the lane each, side by side.
                readonly property real half: (view.laneWidth - view.style.unit * 0.2) / 2

                x: view.rulerWidth + view.laneWidth + view.style.unit * 0.8 + (modelData.shared ? modelData.lane * (half + view.style.unit * 0.2) : 0)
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

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: view.style.unit * 0.45
                    anchors.rightMargin: view.style.unit * 0.3
                    visible: parent.height >= view.style.unit * 0.7
                    text: `${actual.modelData.app} · ${actual.modelData.title}`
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
            visible: !view.day.tracked
            x: view.rulerWidth + view.laneWidth + view.style.unit * 0.8
            y: view.yOf(view.day.now) + view.style.unit * 0.4
            width: view.laneWidth
            wrapMode: Text.WordWrap
            text: "ActivityWatch is not running"
            color: view.style.dim
            font.family: view.style.mono
            font.pixelSize: view.style.unit * 0.55
        }

        // Now.
        Rectangle {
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
