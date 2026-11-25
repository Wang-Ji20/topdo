pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The month of the shown day in the open today column: 6 weeks from Monday, a dot under a day
// with events, a ring under a day with a deadline, today in the accent colour, the shown day
// boxed. A click shows that day. See docs/design/calendar.md.
ColumnLayout {
    id: grid

    required property Style style
    // A TodayModel, or in tests a FakeDay.
    required property var day
    required property DeadlineModel deadlines
    readonly property var deadlineKeys: deadlines.upcoming.map(deadline => deadline.key)
    readonly property real cell: width / 7

    spacing: style.unit * 0.2

    Text {
        text: grid.day.monthName.toUpperCase()
        color: grid.style.dim
        font.family: grid.style.mono
        font.pixelSize: grid.style.unit * 0.55
        font.letterSpacing: grid.style.unit * 0.1
    }

    Grid {
        Layout.fillWidth: true
        columns: 7

        Repeater {
            model: ["M", "T", "W", "T", "F", "S", "S"]

            Text {
                required property string modelData

                width: grid.cell
                horizontalAlignment: Text.AlignHCenter
                text: modelData
                color: grid.style.dim
                font.family: grid.style.mono
                font.pixelSize: grid.style.unit * 0.5
            }
        }

        Repeater {
            model: grid.day.month

            Item {
                id: date

                required property var modelData
                readonly property bool deadline: grid.deadlineKeys.includes(modelData.key)

                objectName: "day-" + modelData.key
                width: grid.cell
                height: grid.style.unit * 1.45

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: grid.style.unit * 0.08
                    visible: date.modelData.shown
                    radius: grid.style.unit * 0.2
                    color: "transparent"
                    border.width: 1
                    border.color: grid.style.mid
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: grid.style.unit * 0.12
                    text: date.modelData.day
                    color: date.modelData.today ? grid.style.accent : (date.modelData.inMonth ? grid.style.text : grid.style.dim)
                    font.family: grid.style.mono
                    font.weight: date.modelData.today ? Font.Bold : Font.Normal
                    font.pixelSize: grid.style.unit * 0.6
                }

                // A dot for events, a ring for a deadline, side by side when both.
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: grid.style.unit * 1.0
                    spacing: grid.style.unit * 0.12

                    Rectangle {
                        objectName: "eventDot"
                        visible: date.modelData.busy
                        width: grid.style.unit * 0.2
                        height: width
                        radius: width / 2
                        color: grid.style.mid
                    }

                    Rectangle {
                        objectName: "deadlineRing"
                        visible: date.deadline
                        width: grid.style.unit * 0.24
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: 1
                        border.color: grid.style.soon
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: grid.day.showDay(date.modelData.key)
                }
            }
        }
    }
}
