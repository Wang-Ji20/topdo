pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// At rest: up to 3 nearest deadlines as horizontal bars, each with its project and full title
// on the left and a large countdown on the right. See docs/design/deadlines.md.
ColumnLayout {
    id: bars

    required property Style style
    required property DeadlineModel deadlines
    required property TimerModel timer

    spacing: bars.style.unit * 0.4

    SectionLabel {
        theme: bars.style
        Layout.topMargin: 0
        text: "DEADLINES"
    }

    Repeater {
        model: bars.deadlines.nearest

        Rectangle {
            id: block

            required property int index
            required property var modelData
            readonly property string project: modelData.projects && modelData.projects.length > 0 ? modelData.projects[0] : ""
            readonly property int days: modelData.days
            // Soft warm-orange emphasis for approaching deadlines (8–14 days).
            readonly property color approachingColour: Qt.tint(bars.style.text, bars.style.withAlpha(bars.style.soon, 0.45))
            readonly property color countColour: days <= 0 ? bars.style.late : days <= 7 ? bars.style.soon : days <= 14 ? approachingColour : bars.style.text
            readonly property color unitColour: days <= 0 ? bars.style.late : days <= 7 ? bars.style.soon : days <= 14 ? bars.style.withAlpha(bars.style.soon, 0.75) : bars.style.dim
            readonly property color accentColour: days <= 0 ? bars.style.late : days <= 7 ? bars.style.soon : days <= 14 ? bars.style.withAlpha(bars.style.soon, 0.65) : project !== "" ? bars.style.projectColour(bars.timer.hue(project)) : bars.style.mid

            objectName: "deadlineBlock-" + index
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: bars.style.unit * 2.5
            Layout.maximumHeight: bars.style.unit * 3.8
            implicitHeight: bars.style.unit * 3.1
            radius: bars.style.unit * 0.4
            color: bars.style.withAlpha(bars.style.text, 0.05)
            border.width: 1
            border.color: bars.style.hair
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
                anchors.leftMargin: bars.style.unit * 0.75
                anchors.rightMargin: bars.style.unit * 0.65
                spacing: bars.style.unit * 0.6

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: bars.style.unit * 0.12

                    RowLayout {
                        Layout.fillWidth: true
                        visible: block.project !== ""
                        spacing: bars.style.unit * 0.3

                        Rectangle {
                            implicitWidth: bars.style.unit * 0.36
                            implicitHeight: implicitWidth
                            radius: width / 2
                            color: block.project !== "" ? bars.style.projectColour(bars.timer.hue(block.project)) : "transparent"
                        }

                        Text {
                            Layout.fillWidth: true
                            text: block.project
                            elide: Text.ElideRight
                            color: bars.style.mid
                            font.family: bars.style.mono
                            font.pixelSize: bars.style.unit * 0.56
                        }
                    }

                    Text {
                        objectName: "deadlinePrimary"
                        Layout.fillWidth: true
                        text: block.modelData.title
                        elide: Text.ElideRight
                        color: bars.style.text
                        font.family: bars.style.geometric
                        font.pixelSize: bars.style.unit * (block.project !== "" ? 0.84 : 0.9)
                    }
                }

                Row {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: bars.style.unit * 0.15

                    Text {
                        id: countText

                        objectName: "deadlineCount"
                        text: block.days < 0 ? String(-block.days) : String(block.days)
                        color: block.countColour
                        font.family: bars.style.geometric
                        font.weight: Font.Light
                        font.pixelSize: bars.style.unit * 1.95
                    }

                    Text {
                        anchors.baseline: countText.baseline
                        text: block.days < 0 ? "late" : block.days === 0 ? "today" : "d"
                        color: block.unitColour
                        font.family: bars.style.mono
                        font.pixelSize: bars.style.unit * 0.56
                    }
                }
            }
        }
    }

    Item {
        Layout.fillHeight: true
        visible: bars.deadlines.nearest.length < 3
    }
}
