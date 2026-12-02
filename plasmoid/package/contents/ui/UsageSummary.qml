pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// The open today column's usage: the time at the computer (or, with touch, on the phone) so far
// and its top apps, then on the desktop the synced phone time and its top apps, kept apart so
// overlapping use isn't counted twice. Each app's bar is in its colour in the actual lane, so the
// bars are the lane's legend. See docs/design/activity.md, "What the open column shows".
ColumnLayout {
    id: usage

    required property Style style
    // A TodayModel, or in tests a FakeDay.
    required property var day
    property bool touch: false
    // Only with a tracker: without one the day view's actual lane already says so.
    readonly property bool trackedShown: day.tracked && day.shownStart <= day.now
    readonly property bool phoneShown: !touch && (day.phoneSeconds ?? 0) > 0

    // Up to five apps, a bar each, the first one's full width.
    component AppBars: Repeater {
        id: bars

        required property var apps
        // The phone's apps on the desktop: a step smaller than the computer's.
        property bool small: false

        model: apps.slice(0, 5)

        RowLayout {
            id: app

            required property var modelData

            Layout.fillWidth: true
            spacing: usage.style.unit * 0.6

            Text {
                Layout.preferredWidth: usage.style.unit * 6
                text: app.modelData.app
                elide: Text.ElideRight
                color: usage.style.mid
                font.family: usage.style.geometric
                font.pixelSize: usage.style.unit * (bars.small ? 0.65 : 0.7)
            }

            Item {
                Layout.fillWidth: true
                implicitHeight: usage.style.unit * (bars.small ? 0.3 : 0.35)

                Rectangle {
                    width: parent.width * app.modelData.seconds / Math.max(1, bars.apps[0].seconds)
                    height: parent.height
                    radius: height / 2
                    color: usage.style.appColour(app.modelData.colour)
                }
            }

            Text {
                Layout.preferredWidth: usage.style.unit * 3.6
                horizontalAlignment: Text.AlignRight
                text: usage.style.duration(app.modelData.seconds)
                color: usage.style.dim
                font.family: usage.style.mono
                font.pixelSize: usage.style.unit * 0.55
            }
        }
    }

    visible: trackedShown || phoneShown
    spacing: usage.style.unit * 0.3

    SectionLabel {
        visible: usage.trackedShown
        theme: usage.style
        text: usage.day.shownIsToday ? "SO FAR TODAY" : (usage.touch ? "ON THE PHONE" : "AT THE COMPUTER")
    }

    Text {
        objectName: "soFar"

        visible: usage.trackedShown
        text: `${usage.style.duration(usage.day.activeSeconds)} ${usage.touch ? "on the phone" : "at the computer"}`
        color: usage.style.text
        font.family: usage.style.geometric
        font.pixelSize: usage.style.unit * 1.0
    }

    AppBars {
        apps: usage.trackedShown ? usage.day.apps : []
    }

    Text {
        visible: usage.phoneShown
        text: `${usage.style.duration(usage.day.phoneSeconds ?? 0)} on the phone`
        color: usage.style.text
        font.family: usage.style.geometric
        font.pixelSize: usage.style.unit * 0.85
    }

    AppBars {
        apps: usage.phoneShown ? usage.day.phoneApps ?? [] : []
        small: true
    }
}
