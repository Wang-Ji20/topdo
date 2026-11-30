pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The evening wrap-up, in place of the columns: sort the day's pieces into trays, look at where
// the day went, write the journal. One step at a time; Tab goes on, Shift+Tab back, Esc leaves.
// See docs/design/wrapup.md.
FocusScope {
    id: wrap

    objectName: "wrapUp"

    required property Style style
    required property WrapUpModel model
    required property TodoModel todos
    // A TodayModel, or in tests any object with its properties: the shown day's events and blocks.
    required property var day
    // The timer on the shown day, for session bands on the left timeline.
    property TimerModel timer: null
    // The step on screen: 0 sort, 1 look, 2 write.
    property int step: 0
    // The highlighted piece, and the end of a Shift selection (the other end is the highlight).
    property int highlight: 0
    property int reach: 0
    // Inline cut time bar (opened with C on the highlighted piece).
    property bool cutting: false
    property int cutMinute: 0
    // Whether a piece is being dragged onto a tray.
    property bool dragging: false
    readonly property var pieces: model.pieces
    readonly property var trays: model.trays
    readonly property int first: Math.min(highlight, reach)
    readonly property int last: Math.max(highlight, reach)
    readonly property real sortedShare: model.dayMinutes > 0 ? model.sortedMinutes / model.dayMinutes : 0
    readonly property var timed: (day.shownEvents ?? []).filter(event => !event.allDay)
    readonly property int selectedStart: pieces.length > 0 && first < pieces.length ? pieces[first].start : -1
    readonly property int selectedEnd: pieces.length > 0 && last < pieces.length ? pieces[last].end : -1
    // The hours the day used, for the plan and day strips: from its first piece or event to its
    // last, in minutes.
    readonly property int stripFrom: Math.min(pieces.length > 0 ? pieces[0].start : 1440, ...eventMinutes.map(event => event.start))
    readonly property int stripTo: Math.max(pieces.length > 0 ? pieces[pieces.length - 1].end : 0, ...eventMinutes.map(event => event.end))
    readonly property var eventMinutes: timed.map(event => ({
                "start": event.start.getHours() * 60 + event.start.getMinutes(),
                "end": event.end.getHours() * 60 + event.end.getMinutes()
            }))

    // Leaves the pass; what was sorted and written stays.
    signal closed

    function move(by: int, widen: bool) {
        if (wrap.pieces.length === 0) {
            return;
        }
        const next = Math.max(0, Math.min((widen ? wrap.reach : wrap.highlight) + by, wrap.pieces.length - 1));
        wrap.reach = next;
        if (!widen) {
            wrap.highlight = next;
        }
        list.positionViewAtIndex(next, ListView.Contain);
        timeline.scrollToMinute(wrap.pieces[next].start);
    }

    function selectMinute(minute: int) {
        for (let i = 0; i < wrap.pieces.length; ++i) {
            const p = wrap.pieces[i];
            if (minute >= p.start && minute < p.end) {
                wrap.highlight = i;
                wrap.reach = i;
                list.positionViewAtIndex(i, ListView.Contain);
                return;
            }
        }
    }

    function cutAtMinute(minute: int) {
        if (wrap.model.splitAt(minute)) {
            wrap.selectMinute(minute);
        }
    }

    function openCut() {
        if (wrap.pieces.length === 0 || wrap.highlight >= wrap.pieces.length) {
            return;
        }
        const p = wrap.pieces[wrap.highlight];
        if (p.end - p.start < 10) {
            return;
        }
        const mid = Math.round(((p.start + p.end) / 2) / 5) * 5;
        wrap.cutMinute = Math.max(p.start + 5, Math.min(p.end - 5, mid));
        wrap.cutting = true;
        cutInput.text = wrap.clock(wrap.cutMinute);
        cutInput.forceActiveFocus();
        cutInput.selectAll();
    }

    function stepCut(delta: int) {
        if (wrap.highlight >= wrap.pieces.length) {
            return;
        }
        const p = wrap.pieces[wrap.highlight];
        wrap.cutMinute = Math.max(p.start + 5, Math.min(p.end - 5, wrap.cutMinute + delta));
        cutInput.text = wrap.clock(wrap.cutMinute);
        cutInput.selectAll();
    }

    function applyCut() {
        const match = /^(\d{1,2}):(\d{2})$/.exec(cutInput.text.trim());
        const minute = match ? parseInt(match[1], 10) * 60 + parseInt(match[2], 10) : wrap.cutMinute;
        cutInput.focus = false;
        wrap.cutting = false;
        wrap.forceActiveFocus();
        wrap.cutAtMinute(minute);
    }

    function cancelCut() {
        cutInput.focus = false;
        wrap.cutting = false;
        wrap.forceActiveFocus();
    }

    function pieceLabel(data: var): string {
        if (data.kind === "away") {
            return "away";
        }
        if (data.kind === "phone") {
            return "📱 " + data.apps.join(" · ");
        }
        const main = [data.apps.join(" · "), data.title].filter(Boolean).join("   ");
        const phone = data.phoneApps && data.phoneApps.length > 0 ? `   📱 ${data.phoneApps.join(" · ")}` : "";
        return main + phone;
    }

    function selection(): var {
        const chosen = [];
        for (let i = wrap.first; i <= wrap.last; ++i) {
            chosen.push(i);
        }
        return chosen;
    }

    function sortInto(tray: int) {
        if (wrap.pieces.length > 0 && wrap.model.sort(wrap.selection(), tray)) {
            wrap.highlight = Math.min(wrap.last + 1, wrap.pieces.length - 1);
            wrap.reach = wrap.highlight;
        }
    }

    // The tray of a key: 1-9 for projects, the home row for areas; -1 for none.
    function trayOfKey(text: string): int {
        const key = text.toUpperCase();
        return key === "" ? -1 : wrap.trays.findIndex(tray => tray.key === key);
    }

    function go(step: int) {
        if (wrap.step === 2) {
            wrap.model.saveJournal(journal.text);
        }
        wrap.step = Math.max(0, Math.min(step, 2));
        if (wrap.step === 2) {
            journal.text = wrap.model.journal;
            journal.forceActiveFocus();
            journal.cursorPosition = journal.length;
        } else {
            wrap.forceActiveFocus();
        }
    }

    function finish() {
        wrap.model.saveJournal(journal.text);
        wrap.model.markWrappedUp(wrap.model.shown);
        wrap.closed();
    }

    function leave() {
        if (wrap.step === 2) {
            wrap.model.saveJournal(journal.text);
        }
        wrap.closed();
    }

    function clock(minutes: int): string {
        return `${String(Math.floor(minutes / 60)).padStart(2, "0")}:${String(minutes % 60).padStart(2, "0")}`;
    }

    function stripX(minutes: int, width: real): real {
        return width * (minutes - wrap.stripFrom) / Math.max(1, wrap.stripTo - wrap.stripFrom);
    }

    focus: true
    Component.onCompleted: forceActiveFocus()

    Keys.onPressed: event => {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        if (event.key === Qt.Key_Escape) {
            wrap.leave();
        } else if (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && shift)) {
            wrap.go(wrap.step - 1);
        } else if (event.key === Qt.Key_Tab || (wrap.step < 2 && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter))) {
            wrap.go(wrap.step + 1);
        } else if (wrap.step !== 0) {
            return;
        } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
            wrap.move(event.key === Qt.Key_Down ? 1 : -1, shift);
        } else if (ctrl && event.key === Qt.Key_Z) {
            wrap.model.undo();
        } else if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) {
            wrap.model.unsort(wrap.highlight);
        } else if (!ctrl && event.key === Qt.Key_X) {
            wrap.model.split(wrap.highlight);
        } else if (!ctrl && event.key === Qt.Key_C) {
            wrap.openCut();
        } else if (!ctrl && wrap.trayOfKey(event.text) >= 0) {
            wrap.sortInto(wrap.trayOfKey(event.text));
        } else {
            return;
        }
        event.accepted = true;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: wrap.style.unit * 0.8

        // The steps, the one on screen in the accent colour.
        Row {
            spacing: wrap.style.unit * 1.2

            Repeater {
                model: ["① SORT", "② LOOK", "③ WRITE"]

                Text {
                    required property int index
                    required property string modelData

                    text: modelData
                    color: index === wrap.step ? wrap.style.accent : wrap.style.dim
                    font.family: wrap.style.mono
                    font.pixelSize: wrap.style.unit * 0.6
                    font.letterSpacing: wrap.style.unit * 0.1

                    MouseArea {
                        anchors.fill: parent
                        onClicked: wrap.go(parent.index)
                    }
                }
            }

            Text {
                text: wrap.model.shown
                color: wrap.style.dim
                font.family: wrap.style.mono
                font.pixelSize: wrap.style.unit * 0.6
            }
        }

        // ① Sort: the day's timeline on the left, the pieces and trays on the right.
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: wrap.step === 0
            spacing: wrap.style.unit * 1.0

            // Left pane: the day's timeline, synced with the selected piece.
            ColumnLayout {
                Layout.fillHeight: true
                Layout.preferredWidth: wrap.width * 0.42
                Layout.minimumWidth: wrap.style.unit * 14
                spacing: wrap.style.unit * 0.3

                Item {
                    Layout.fillWidth: true
                    implicitHeight: wrap.style.unit * 0.9

                    Repeater {
                        model: timeline.laneHeaders

                        Text {
                            required property var modelData

                            x: modelData.x
                            width: modelData.width
                            text: modelData.label
                            elide: Text.ElideRight
                            color: wrap.style.dim
                            font.family: wrap.style.mono
                            font.pixelSize: wrap.style.unit * 0.5
                            font.letterSpacing: wrap.style.unit * 0.08
                        }
                    }
                }

                DayView {
                    id: timeline

                    objectName: "wrapUpTimeline"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    style: wrap.style
                    day: wrap.day
                    timed: wrap.timed
                    timer: wrap.timer
                    cuttable: true
                    highlightStart: wrap.selectedStart
                    highlightEnd: wrap.selectedEnd
                    onMinuteClicked: minute => wrap.selectMinute(minute)
                    onBlockClicked: (start, end, widen) => wrap.selectMinute(start)
                    onCutRequested: minute => wrap.cutAtMinute(minute)
                }
            }

            Rectangle {
                Layout.fillHeight: true
                implicitWidth: 1
                color: wrap.style.hair
            }

            // Right pane: the pieces, optional inline cut bar, and the bucket trays below.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: wrap.style.unit * 0.6

                Text {
                    visible: wrap.pieces.length === 0
                    text: "Nothing to sort on this day."
                    color: wrap.style.dim
                    font.family: wrap.style.geometric
                    font.pixelSize: wrap.style.unit * 0.8
                }

                ListView {
                    id: list

                    objectName: "pieceList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: wrap.style.unit * 0.25
                    boundsBehavior: Flickable.StopAtBounds
                    model: wrap.pieces

                    delegate: Rectangle {
                        id: piece

                        required property int index
                        required property var modelData
                        readonly property bool sorted: modelData.kind === "session"
                        readonly property bool chosen: index >= wrap.first && index <= wrap.last

                        objectName: "piece-" + index
                        width: ListView.view.width
                        implicitHeight: wrap.style.unit * 1.5
                        radius: wrap.style.unit * 0.3
                        color: sorted ? wrap.style.withAlpha(wrap.style.projectColour(modelData.hue), 0.22) : modelData.kind === "away" ? "transparent" : wrap.style.withAlpha(wrap.style.text, 0.05)
                        border.width: chosen ? 1 : modelData.kind === "away" ? 1 : 0
                        border.color: chosen ? wrap.style.accent : wrap.style.hair

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: wrap.style.unit * 0.6
                            anchors.rightMargin: wrap.style.unit * 0.6
                            spacing: wrap.style.unit * 0.8

                            Text {
                                text: `${wrap.clock(piece.modelData.start)}–${wrap.clock(piece.modelData.end)}`
                                color: wrap.style.mid
                                font.family: wrap.style.mono
                                font.pixelSize: wrap.style.unit * 0.6
                            }

                            Text {
                                Layout.fillWidth: true
                                text: wrap.pieceLabel(piece.modelData)
                                elide: Text.ElideRight
                                color: piece.modelData.kind === "away" ? wrap.style.dim : wrap.style.text
                                font.family: wrap.style.geometric
                                font.pixelSize: wrap.style.unit * 0.7
                            }

                            Text {
                                objectName: "tray"
                                visible: piece.sorted
                                text: piece.sorted ? (piece.modelData.area ? "@" : "+") + piece.modelData.tray : ""
                                color: piece.sorted ? wrap.style.projectColour(piece.modelData.hue) : wrap.style.dim
                                font.family: wrap.style.mono
                                font.pixelSize: wrap.style.unit * 0.6
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            drag.target: dragGhost
                            drag.onActiveChanged: wrap.dragging = drag.active
                            onPressed: mouse => {
                                wrap.highlight = piece.index;
                                wrap.reach = piece.index;
                                timeline.scrollToMinute(piece.modelData.start);
                                dragGhost.x = piece.x + mouse.x - dragGhost.width / 2;
                                dragGhost.y = piece.y + mouse.y - dragGhost.height / 2;
                            }
                            onReleased: {
                                if (wrap.dragging) {
                                    dragGhost.Drag.drop();
                                }
                            }
                        }
                    }

                    // What a drag carries onto a tray.
                    Rectangle {
                        id: dragGhost

                        width: wrap.style.unit * 4
                        height: wrap.style.unit * 1.2
                        radius: height / 2
                        visible: Drag.active
                        color: wrap.style.withAlpha(wrap.style.accent, 0.4)
                        Drag.active: wrap.dragging
                        Drag.keys: ["piece"]
                        Drag.hotSpot.x: width / 2
                        Drag.hotSpot.y: height / 2
                    }
                }

                // Inline cut time bar (opened with C): ←/→ by 15 min, Shift+←/→ by 5 min, Enter cuts.
                Rectangle {
                    visible: wrap.cutting
                    Layout.fillWidth: true
                    implicitHeight: wrap.style.unit * 1.6
                    radius: wrap.style.unit * 0.3
                    color: wrap.style.withAlpha(wrap.style.accent, 0.12)
                    border.width: 1
                    border.color: wrap.style.accent

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: wrap.style.unit * 0.6
                        anchors.rightMargin: wrap.style.unit * 0.6
                        spacing: wrap.style.unit * 0.6

                        Text {
                            text: "CUT AT"
                            color: wrap.style.accent
                            font.family: wrap.style.mono
                            font.pixelSize: wrap.style.unit * 0.55
                        }

                        TextInput {
                            id: cutInput

                            objectName: "cutInput"
                            Layout.preferredWidth: wrap.style.unit * 4
                            color: wrap.style.text
                            selectionColor: wrap.style.accent
                            font.family: wrap.style.mono
                            font.pixelSize: wrap.style.unit * 0.75

                            Keys.onPressed: event => {
                                const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
                                if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                                    wrap.applyCut();
                                } else if (event.key === Qt.Key_Escape) {
                                    wrap.cancelCut();
                                } else if (event.key === Qt.Key_Left) {
                                    wrap.stepCut(shift ? -5 : -15);
                                } else if (event.key === Qt.Key_Right) {
                                    wrap.stepCut(shift ? 5 : 15);
                                } else {
                                    return;
                                }
                                event.accepted = true;
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "← → ±15m   ⇧←→ ±5m   ↵ cut   esc cancel"
                            elide: Text.ElideRight
                            color: wrap.style.dim
                            font.family: wrap.style.mono
                            font.pixelSize: wrap.style.unit * 0.5
                        }
                    }
                }

                // The buckets: the projects, then the areas, each filled with its share of the day.
                Flow {
                    objectName: "trays"
                    Layout.fillWidth: true
                    spacing: wrap.style.unit * 0.9

                    Repeater {
                        model: wrap.trays

                        Bucket {
                            id: tray

                            required property int index
                            required property var modelData

                            objectName: "tray-" + modelData.name
                            style: wrap.style
                            name: (modelData.area ? "@" : "") + modelData.name
                            key: modelData.key
                            hue: modelData.hue
                            fill: modelData.fill
                            minutes: modelData.minutes
                            open: drop.containsDrag

                            DropArea {
                                id: drop

                                anchors.fill: parent
                                keys: ["piece"]
                                onDropped: wrap.sortInto(tray.index)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: wrap.sortInto(tray.index)
                            }
                        }
                    }
                }
            }
        }

        // ② Look: how much is sorted, where the day went, and the plan beside it.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: wrap.step === 1
            spacing: wrap.style.unit * 0.8

            RowLayout {
                Layout.fillWidth: true
                spacing: wrap.style.unit * 1.5

                // The ensō: it closes as the day is sorted.
                Ring {
                    objectName: "enso"
                    Layout.preferredWidth: wrap.style.unit * 5
                    Layout.preferredHeight: wrap.style.unit * 5
                    fraction: wrap.sortedShare
                    track: wrap.style.hair
                    colour: wrap.style.withAlpha(wrap.style.text, 0.75)
                    thickness: wrap.style.unit * 0.35
                }

                ColumnLayout {
                    spacing: wrap.style.unit * 0.3

                    Text {
                        objectName: "sortedShare"
                        text: `${wrap.style.duration(wrap.model.sortedMinutes * 60)} of ${wrap.style.duration(wrap.model.dayMinutes * 60)} sorted`
                        color: wrap.style.text
                        font.family: wrap.style.geometric
                        font.pixelSize: wrap.style.unit * 0.9
                    }

                    Text {
                        visible: wrap.model.longest.name !== undefined
                        text: wrap.model.longest.name !== undefined ? `longest: ${wrap.model.longest.name} ${wrap.style.duration(wrap.model.longest.minutes * 60)}` : ""
                        color: wrap.style.dim
                        font.family: wrap.style.mono
                        font.pixelSize: wrap.style.unit * 0.6
                    }
                }
            }

            // One bar per tray, largest first within projects and areas; a faint tick marks the
            // average of the 7 days before.
            Repeater {
                model: wrap.model.sums

                RowLayout {
                    id: sum

                    required property var modelData
                    readonly property int most: Math.max(1, ...wrap.model.sums.map(each => Math.max(each.minutes, each.average)))

                    Layout.fillWidth: true
                    spacing: wrap.style.unit * 0.6

                    Text {
                        Layout.preferredWidth: wrap.style.unit * 6
                        text: (sum.modelData.area ? "@" : "") + sum.modelData.name
                        elide: Text.ElideRight
                        color: wrap.style.text
                        font.family: wrap.style.geometric
                        font.pixelSize: wrap.style.unit * 0.7
                    }

                    Item {
                        Layout.fillWidth: true
                        implicitHeight: wrap.style.unit * 0.5

                        Rectangle {
                            width: parent.width * sum.modelData.minutes / sum.most
                            height: parent.height
                            radius: height / 2
                            color: wrap.style.projectColour(sum.modelData.hue)
                        }

                        Rectangle {
                            visible: sum.modelData.average > 0
                            x: parent.width * sum.modelData.average / sum.most
                            width: 1
                            height: parent.height + wrap.style.unit * 0.3
                            anchors.verticalCenter: parent.verticalCenter
                            color: wrap.style.dim
                        }
                    }

                    Text {
                        text: wrap.style.duration(sum.modelData.minutes * 60)
                        color: wrap.style.mid
                        font.family: wrap.style.mono
                        font.pixelSize: wrap.style.unit * 0.6
                    }
                }
            }

            // Plan and day: the calendar's events above, the sorted pieces below.
            Item {
                id: strips

                objectName: "planAndDay"
                Layout.fillWidth: true
                implicitHeight: wrap.style.unit * 1.4
                visible: wrap.stripTo > wrap.stripFrom

                Repeater {
                    model: wrap.eventMinutes

                    Rectangle {
                        required property var modelData

                        x: wrap.stripX(modelData.start, strips.width)
                        width: Math.max(1, wrap.stripX(modelData.end, strips.width) - x)
                        height: wrap.style.unit * 0.5
                        color: wrap.style.withAlpha(wrap.style.accent, 0.7)
                    }
                }

                Repeater {
                    model: wrap.pieces.filter(piece => piece.kind === "session")

                    Rectangle {
                        required property var modelData

                        x: wrap.stripX(modelData.start, strips.width)
                        y: wrap.style.unit * 0.7
                        width: Math.max(1, wrap.stripX(modelData.end, strips.width) - x)
                        height: wrap.style.unit * 0.5
                        color: wrap.style.projectColour(modelData.hue)
                    }
                }
            }

            Item {
                Layout.fillHeight: true
            }
        }

        // ③ Write: the journal, and the one thing for tomorrow.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: wrap.step === 2
            spacing: wrap.style.unit * 0.6

            Text {
                Layout.fillWidth: true
                text: wrap.model.question
                wrapMode: Text.Wrap
                color: wrap.style.text
                font.family: wrap.style.geometric
                font.pixelSize: wrap.style.unit * 1.1
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: wrap.style.unit * 0.4
                color: wrap.style.withAlpha(wrap.style.text, 0.04)

                Flickable {
                    id: page

                    anchors.fill: parent
                    anchors.margins: wrap.style.unit * 0.6
                    clip: true
                    contentHeight: journal.contentHeight
                    boundsBehavior: Flickable.StopAtBounds

                    TextEdit {
                        id: journal

                        objectName: "journal"
                        width: page.width
                        wrapMode: TextEdit.Wrap
                        color: wrap.style.text
                        selectionColor: wrap.style.accent
                        font.family: wrap.style.geometric
                        font.pixelSize: wrap.style.unit * 0.75
                        onCursorRectangleChanged: {
                            if (cursorRectangle.y + cursorRectangle.height > page.contentY + page.height) {
                                page.contentY = cursorRectangle.y + cursorRectangle.height - page.height;
                            }
                        }

                        Keys.onPressed: event => {
                            const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
                            const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                            if (ctrl && enter) {
                                wrap.finish();
                            } else if (event.key === Qt.Key_Tab) {
                                tomorrow.forceActiveFocus();
                            } else {
                                return;
                            }
                            event.accepted = true;
                        }
                    }
                }
            }

            Text {
                text: wrap.model.tomorrowPrompt
                color: wrap.style.dim
                font.family: wrap.style.mono
                font.pixelSize: wrap.style.unit * 0.6
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: wrap.style.unit * 1.9
                radius: wrap.style.unit * 0.4
                color: wrap.style.withAlpha(wrap.style.text, 0.06)

                TextInput {
                    id: tomorrow

                    objectName: "tomorrow"
                    anchors.fill: parent
                    anchors.leftMargin: wrap.style.unit * 0.6
                    anchors.rightMargin: wrap.style.unit * 0.6
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: wrap.style.text
                    selectionColor: wrap.style.accent
                    font.family: wrap.style.geometric
                    font.pixelSize: wrap.style.unit * 0.85

                    // Enter: into the journal under its heading, and a todo planned for the next
                    // day, so tomorrow's plan starts with it.
                    Keys.onPressed: event => {
                        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
                        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                        if (ctrl && enter) {
                            wrap.finish();
                        } else if (enter && tomorrow.text.trim() !== "") {
                            if (wrap.model.addTomorrow(tomorrow.text, journal.text)) {
                                wrap.todos.add(`${tomorrow.text.trim()} today:${wrap.model.nextDay}`);
                                journal.text = wrap.model.journal;
                                tomorrow.clear();
                            }
                        } else if (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && (event.modifiers & Qt.ShiftModifier))) {
                            journal.forceActiveFocus();
                        } else {
                            return;
                        }
                        event.accepted = true;
                    }
                }
            }

            Text {
                text: "⌃↵  done for the day"
                color: wrap.style.dim
                font.family: wrap.style.mono
                font.pixelSize: wrap.style.unit * 0.55
            }
        }
    }
}
