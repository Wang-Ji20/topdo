pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// An opened project's time from the timer: a bar per week for the last 8 weeks, the week's and
// the whole time, and the last sessions with their notes. See docs/design/timer.md, "A project's
// view".
ColumnLayout {
    id: time

    required property Style style
    // The project's entry of TimerModel.projectTimes, or null.
    required property var times
    required property real hue
    readonly property int most: times ? Math.max(1, ...times.weeks) : 1

    spacing: style.unit * 0.3

    RowLayout {
        Layout.fillWidth: true
        spacing: time.style.unit * 0.6

        Row {
            spacing: time.style.unit * 0.12

            Repeater {
                model: time.times ? time.times.weeks : []

                Item {
                    required property int modelData

                    width: time.style.unit * 0.45
                    height: time.style.unit * 1.0

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: Math.max(1, parent.height * parent.modelData / time.most)
                        color: parent.modelData > 0 ? time.style.projectColour(time.hue) : time.style.hair
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: time.times ? `${time.style.duration(time.times.week * 60)} this week · ${time.style.duration(time.times.all * 60)} in all` : ""
            color: time.style.mid
            font.family: time.style.mono
            font.pixelSize: time.style.unit * 0.6
        }
    }

    Repeater {
        model: time.times ? time.times.recent : []

        RowLayout {
            id: session

            required property var modelData

            Layout.fillWidth: true
            spacing: time.style.unit * 0.6

            Text {
                text: `${session.modelData.day}  ${session.modelData.start}–${session.modelData.end}`
                color: time.style.dim
                font.family: time.style.mono
                font.pixelSize: time.style.unit * 0.55
            }

            Text {
                text: time.style.duration(session.modelData.minutes * 60)
                color: time.style.mid
                font.family: time.style.mono
                font.pixelSize: time.style.unit * 0.55
            }

            Text {
                Layout.fillWidth: true
                text: session.modelData.note
                elide: Text.ElideRight
                color: time.style.dim
                font.family: time.style.geometric
                font.pixelSize: time.style.unit * 0.65
            }
        }
    }
}
