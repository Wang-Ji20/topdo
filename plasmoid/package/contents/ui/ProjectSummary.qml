pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// A project's summary, as a project card and the head of an opened project show it: name and
// deadline, outcome, progress and pace, done per week, and time spent. See "Projects" in
// docs/design/gtd.md and docs/design/project-page.md.
ColumnLayout {
    id: summary

    required property Style style
    required property TimerModel timer
    // An entry of ProjectModel.cards.
    required property var card
    // Whether to show the name: the head of an opened project writes it larger above.
    property bool showsName: true
    // What the outcome's line says while the project has none, or empty to leave the line out.
    property string outcomePlaceholder: ""
    readonly property var deadline: card.deadline
    readonly property bool hasDeadline: deadline.title !== undefined
    readonly property int open: card.total - card.done
    readonly property int most: Math.max(1, ...card.weeks)
    // The timer's time on the project, or null without a session.
    readonly property var times: timer.projectTimes[card.name] ?? null
    readonly property bool timing: timer.running && timer.runningProject === card.name

    function sinceLabel(days: int): string {
        if (days < 0) {
            return "no progress yet";
        }
        return days === 0 ? "progress today" : days === 1 ? "last progress yesterday" : `last progress ${days} days ago`;
    }

    spacing: style.unit * 0.3

    RowLayout {
        Layout.fillWidth: true

        Text {
            Layout.fillWidth: true
            visible: summary.showsName
            text: summary.card.name
            elide: Text.ElideRight
            color: summary.style.text
            font.family: summary.style.geometric
            font.pixelSize: summary.style.unit * 1.15
        }

        // Keeps the deadline at the right while the name is left out.
        Item {
            Layout.fillWidth: true
            visible: !summary.showsName
        }

        Text {
            objectName: "deadline"
            visible: summary.hasDeadline
            text: summary.hasDeadline ? `${summary.deadline.title} · ${summary.style.deadlineLabel(summary.deadline.days, true).text}` : ""
            color: summary.hasDeadline ? summary.style.deadlineLabel(summary.deadline.days, true).colour : summary.style.dim
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.6
        }
    }

    // What done looks like: projects.txt.
    Text {
        objectName: "outcome"
        Layout.fillWidth: true
        readonly property bool missing: (summary.card.outcome ?? "") === ""

        visible: text !== ""
        text: missing ? summary.outcomePlaceholder : summary.card.outcome
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        color: missing ? summary.style.dim : summary.style.mid
        font.family: summary.style.geometric
        font.italic: true
        font.pixelSize: summary.style.unit * 0.7
    }

    // Progress: done out of all.
    RowLayout {
        Layout.fillWidth: true
        spacing: summary.style.unit * 0.6

        Item {
            Layout.fillWidth: true
            implicitHeight: summary.style.unit * 0.4

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: summary.style.hair
            }

            Rectangle {
                width: parent.width * summary.card.done / Math.max(1, summary.card.total)
                height: parent.height
                radius: height / 2
                color: summary.style.positive
            }
        }

        Text {
            text: `${summary.card.done}/${summary.card.total}`
            color: summary.style.mid
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.6
        }

        Text {
            objectName: "pace"
            visible: summary.hasDeadline && summary.open > 0
            text: `${summary.open} left · ${summary.card.pace.toFixed(1)} a day`
            color: summary.style.dim
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.55
        }
    }

    // Done per week, the last 8, and the days since the last.
    RowLayout {
        Layout.fillWidth: true
        spacing: summary.style.unit * 0.6

        Row {
            spacing: summary.style.unit * 0.12

            Repeater {
                model: summary.card.weeks

                Item {
                    required property int modelData

                    width: summary.style.unit * 0.45
                    height: summary.style.unit * 1.0

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: Math.max(1, parent.height * parent.modelData / summary.most)
                        color: parent.modelData > 0 ? summary.style.withAlpha(summary.style.positive, 0.8) : summary.style.hair
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: summary.sinceLabel(summary.card.lastDone)
            color: summary.style.dim
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.55
        }
    }

    // Time spent: the timer's sessions, or without any the window titles that
    // name the project, marked as a guess.
    RowLayout {
        Layout.fillWidth: true
        visible: summary.times !== null || summary.card.weekSeconds !== undefined
        spacing: summary.style.unit * 0.6

        Text {
            objectName: "timing"
            visible: summary.timing
            text: `▶ ${summary.style.clock(summary.timer.runningMinutes)}`
            color: summary.timer.overdue ? summary.style.late : summary.style.projectColour(summary.timer.hue(summary.card.name))
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.6
        }

        Text {
            objectName: "awayOffer"
            visible: summary.timing && summary.timer.awaySince !== ""
            text: `away since ${summary.timer.awaySince} · ⌃↵ stops it there`
            color: summary.style.soon
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.55
        }

        Text {
            objectName: "timeSpent"
            Layout.fillWidth: true
            text: {
                const d = minutes => summary.style.duration(minutes * 60);
                if (summary.times) {
                    return `${d(summary.times.today)} today · ${d(summary.times.week)} this week · ${d(summary.times.all)} in all`;
                }
                return summary.card.weekSeconds === undefined ? "" : `~${summary.style.duration(summary.card.weekSeconds)} this week, from window titles`;
            }
            elide: Text.ElideRight
            color: summary.style.mid
            font.family: summary.style.mono
            font.pixelSize: summary.style.unit * 0.55
        }
    }
}
