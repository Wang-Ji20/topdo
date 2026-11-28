import QtQuick

// What a TodayModel offers the panel, as plain values: a day without a calendar or ActivityWatch.
// Tests set the properties they need. Stepping the shown day changes only its key and midnight.
QtObject {
    id: day

    property var events: []
    property date now: new Date()
    property int next: -1
    property int near: next
    property string countdown: ""
    property var later: ({})
    property string shownKey: Qt.formatDate(now, "yyyy-MM-dd")
    property date shownStart: new Date(now.getFullYear(), now.getMonth(), now.getDate())
    readonly property bool shownIsToday: shownKey === Qt.formatDate(now, "yyyy-MM-dd")
    property var shownEvents: events
    property var stretches: [
        {
            "from": 8,
            "to": 22,
            "free": true
        }
    ]
    property string monthName: ""
    property var month: []
    property var agenda: []
    property bool tracked: false
    property var activity: []
    property var apps: []
    property real activeSeconds: 0

    function showDay(key: string) {
        const [year, month, date] = key.split("-").map(Number);
        day.shownStart = new Date(year, month - 1, date);
        day.shownKey = key;
    }

    function stepDay(days: int) {
        const start = new Date(day.shownStart);
        start.setDate(start.getDate() + days);
        day.showDay(Qt.formatDate(start, "yyyy-MM-dd"));
    }

    function showToday() {
        day.showDay(Qt.formatDate(day.now, "yyyy-MM-dd"));
    }
}
