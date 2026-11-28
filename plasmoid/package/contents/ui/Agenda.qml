pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The agenda of the open today column: the shown day and the 6 after it, each with its events
// and deadlines. An event shows its time, title, and a detail line: location and calendar. The
// days after the shown one appear only when they hold something. See docs/design/calendar.md and
// docs/design/today-focus.md.
ColumnLayout {
    id: agenda

    required property Style style
    // A TodayModel, or in tests a FakeDay.
    required property var day
    required property DeadlineModel deadlines

    // Whether nothing comes after the shown day: no event and no deadline in the 6 days.
    readonly property bool restEmpty: day.agenda.slice(1).every(entry => isEmpty(entry))

    function clock(when: date): string {
        return Qt.formatTime(when, "HH:mm");
    }

    function dueOn(key: string): var {
        return agenda.deadlines.upcoming.filter(deadline => deadline.key === key);
    }

    function isEmpty(entry: var): bool {
        return entry.events.length === 0 && agenda.dueOn(entry.key).length === 0;
    }

    spacing: style.unit * 0.15

    Repeater {
        model: agenda.day.agenda

        ColumnLayout {
            id: date

            required property var modelData
            required property int index
            readonly property var due: agenda.dueOn(modelData.key)
            readonly property bool empty: modelData.events.length === 0 && due.length === 0

            objectName: "agenda-" + modelData.key
            visible: index === 0 || !empty
            Layout.fillWidth: true
            Layout.topMargin: agenda.style.unit * 0.45
            spacing: agenda.style.unit * 0.12

            Text {
                text: [date.modelData.label, date.modelData.relative].filter(Boolean).join(" · ").toUpperCase() + (date.empty ? "   —" : "")
                color: date.modelData.relative === "today" ? agenda.style.accent : agenda.style.dim
                font.family: agenda.style.mono
                font.pixelSize: agenda.style.unit * 0.55
                font.letterSpacing: agenda.style.unit * 0.1
            }

            Repeater {
                model: date.modelData.events

                RowLayout {
                    id: event

                    required property var modelData
                    readonly property string detail: [modelData.location, modelData.calendar].filter(Boolean).join(" · ")
                    readonly property bool past: !modelData.allDay && modelData.end <= agenda.day.now

                    Layout.fillWidth: true
                    opacity: past ? 0.6 : 1
                    spacing: agenda.style.unit * 0.5

                    Text {
                        Layout.preferredWidth: agenda.style.unit * 2.4
                        Layout.alignment: Qt.AlignTop
                        text: event.modelData.allDay ? "all day" : agenda.clock(event.modelData.start)
                        color: agenda.style.dim
                        font.family: agenda.style.mono
                        font.pixelSize: agenda.style.unit * 0.55
                        topPadding: agenda.style.unit * 0.1
                    }

                    // The calendar's colour.
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: agenda.style.unit * 0.25
                        implicitWidth: agenda.style.unit * 0.3
                        implicitHeight: implicitWidth
                        radius: width / 2
                        color: event.modelData.colour ? event.modelData.colour : agenda.style.accent
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        Text {
                            Layout.fillWidth: true
                            text: event.modelData.title
                            elide: Text.ElideRight
                            color: agenda.style.text
                            font.family: agenda.style.geometric
                            font.pixelSize: agenda.style.unit * 0.75
                        }

                        Text {
                            objectName: "eventDetail"
                            Layout.fillWidth: true
                            visible: event.detail !== ""
                            text: event.detail
                            elide: Text.ElideRight
                            color: agenda.style.dim
                            font.family: agenda.style.mono
                            font.pixelSize: agenda.style.unit * 0.5
                        }
                    }
                }
            }

            Repeater {
                model: date.due

                RowLayout {
                    id: deadline

                    required property var modelData

                    Layout.fillWidth: true
                    spacing: agenda.style.unit * 0.5

                    Text {
                        Layout.preferredWidth: agenda.style.unit * 2.4
                        text: "due"
                        color: agenda.style.soon
                        font.family: agenda.style.mono
                        font.pixelSize: agenda.style.unit * 0.55
                    }

                    Text {
                        text: "◇"
                        color: agenda.style.soon
                        font.pixelSize: agenda.style.unit * 0.6
                    }

                    Text {
                        Layout.fillWidth: true
                        text: deadline.modelData.title
                        elide: Text.ElideRight
                        color: agenda.style.text
                        font.family: agenda.style.geometric
                        font.pixelSize: agenda.style.unit * 0.75
                    }
                }
            }
        }
    }

    Text {
        objectName: "agendaRestEmpty"
        Layout.topMargin: agenda.style.unit * 0.45
        visible: agenda.restEmpty
        text: "nothing in the next 6 days"
        color: agenda.style.dim
        font.family: agenda.style.mono
        font.pixelSize: agenda.style.unit * 0.55
    }
}
