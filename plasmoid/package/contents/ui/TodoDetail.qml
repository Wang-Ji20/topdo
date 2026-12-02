pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The detail page of one todo: structured fields, inline edit, action toggles, and subtasks.
// Replaces the list inside TodoOpen; Esc or ← back returns. See docs/design/todo-detail.md.
FocusScope {
    id: detail

    objectName: "todoDetail"

    required property Style style
    required property TodoModel todos
    required property TimerModel timer
    required property int number
    property bool touch: false

    // Incremented on TodoModel.todosChanged so `info` refreshes after any edit.
    property int revision: 0
    // The todo's text as last loaded from the model, to detect unsaved edits in `editInput`.
    property string savedText: ""

    readonly property var info: detail.revision >= 0 ? detail.todos.detail(detail.number) : ({})
    readonly property bool valid: detail.info.number !== undefined
    readonly property var dueLabel: detail.style.dueLabel(detail.info.due)
    readonly property bool timerActive: detail.valid && detail.timer.running && detail.info.group !== "" && detail.timer.runningProject === detail.info.group && detail.timer.runningNote === detail.info.title
    // Whether the edit line holds text other than the todo's.
    readonly property bool edited: editInput.text !== detail.savedText
    readonly property var editReading: detail.valid ? detail.todos.preview(editInput.text, -1, detail.number) : ({})
    readonly property var subtaskReading: detail.valid ? detail.todos.preview(subtaskInput.text, detail.number, -1) : ({})
    readonly property var fields: detail.buildFields()

    signal closed
    signal opened(int todoNumber)
    signal told(string message)

    function syncText() {
        const next = detail.info.editText ?? "";
        if (editInput.text === detail.savedText || detail.savedText === "") {
            editInput.text = next;
        }
        detail.savedText = next;
    }

    function formatDate(value: var): string {
        if (!value || isNaN(value.getTime())) {
            return "";
        }
        return Qt.locale().toString(value, "ddd d MMM yyyy");
    }

    function buildFields(): var {
        if (!detail.valid) {
            return [];
        }
        const rows = [];
        if (detail.info.priority !== "") {
            rows.push({
                label: "PRIORITY",
                value: `(${detail.info.priority})`,
                colour: detail.style.accent,
                parentNumber: 0
            });
        }
        if (detail.dueLabel.text !== "") {
            rows.push({
                label: "DUE",
                value: `${detail.dueLabel.text} · ${detail.formatDate(detail.info.due)}`,
                colour: detail.dueLabel.colour,
                parentNumber: 0
            });
        }
        // Planned for today shows in the "for today" action below; another day only here.
        if (detail.info.planned && !isNaN(detail.info.planned.getTime()) && !detail.info.plannedToday) {
            rows.push({
                label: "PLANNED",
                value: detail.formatDate(detail.info.planned),
                colour: detail.style.text,
                parentNumber: 0
            });
        }
        if (detail.info.start && !isNaN(detail.info.start.getTime())) {
            rows.push({
                label: "START",
                value: detail.formatDate(detail.info.start),
                colour: detail.style.text,
                parentNumber: 0
            });
        }
        if (detail.info.followUp && !isNaN(detail.info.followUp.getTime())) {
            rows.push({
                label: "FOLLOW UP",
                value: detail.formatDate(detail.info.followUp),
                colour: detail.style.text,
                parentNumber: 0
            });
        }
        if (detail.info.repeat !== "") {
            rows.push({
                label: "REPEAT",
                value: `↻ ${detail.info.repeat}`,
                colour: detail.style.text,
                parentNumber: 0
            });
        }
        if (detail.info.created !== "") {
            rows.push({
                label: "CREATED",
                value: detail.info.created,
                colour: detail.style.dim,
                parentNumber: 0
            });
        }
        if (detail.info.completed && !isNaN(detail.info.completed.getTime())) {
            rows.push({
                label: "COMPLETED",
                value: detail.formatDate(detail.info.completed),
                colour: detail.style.positive,
                parentNumber: 0
            });
        }
        if (detail.info.parentNumber > 0) {
            rows.push({
                label: "PARENT",
                value: `#${detail.info.parentNumber}  ${detail.info.parentTitle}`,
                colour: detail.style.accent,
                parentNumber: detail.info.parentNumber
            });
        }
        return rows;
    }

    function toggleDone() {
        if (detail.valid) {
            detail.todos.setDone(detail.number, !detail.info.done);
        }
    }

    function saveEdit() {
        if (!detail.valid) {
            return;
        }
        const next = editInput.text.trim();
        if (next === "") {
            editInput.text = detail.savedText;
            return;
        }
        detail.savedText = ""; // accept the expanded text that setText writes
        detail.todos.setText(detail.number, next);
    }

    function addSubtask() {
        if (!detail.valid) {
            return;
        }
        const next = subtaskInput.text.trim();
        if (next === "") {
            return;
        }
        detail.todos.addSubtask(detail.number, next);
        subtaskInput.clear();
    }

    function toggleTimer() {
        if (!detail.valid) {
            return;
        }
        if (detail.info.group === "") {
            detail.told("no timer for a todo without a +project");
            return;
        }
        detail.timer.toggle(detail.info.group, detail.info.title);
    }

    function removeTodo() {
        if (detail.valid) {
            detail.todos.remove(detail.number);
        }
    }

    function handleCommonKey(event: KeyEvent): bool {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        if (ctrl && event.key === Qt.Key_T) {
            detail.todos.togglePlanned(detail.number);
        } else if (ctrl && event.key >= Qt.Key_0 && event.key <= Qt.Key_3) {
            detail.todos.setPriority(detail.number, event.key === Qt.Key_0 ? "" : "ABC"[event.key - Qt.Key_1]);
        } else if (ctrl && event.key === Qt.Key_W) {
            detail.todos.toggleWaiting(detail.number);
        } else if (ctrl && event.key === Qt.Key_M) {
            detail.todos.toggleSomeday(detail.number);
        } else if (ctrl && !shift && event.key === Qt.Key_S) {
            detail.toggleTimer();
        } else if (shift && event.key === Qt.Key_Delete) {
            detail.removeTodo();
        } else {
            return false;
        }
        event.accepted = true;
        return true;
    }

    Component.onCompleted: detail.syncText()
    onNumberChanged: {
        detail.savedText = "";
        detail.syncText();
        subtaskInput.clear();
    }

    // Keys from the page's read-only text, which leaves them alone: Esc steps back one layer
    // here instead of going on to the panel.
    Keys.onPressed: event => {
        if (detail.handleCommonKey(event)) {
            return;
        }
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
            detail.closed();
            event.accepted = true;
        }
    }

    Connections {
        target: detail.todos
        function onTodosChanged() {
            detail.revision += 1;
            if (!detail.valid) {
                detail.closed();
                return;
            }
            detail.syncText();
        }
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: body

            width: parent.width
            spacing: detail.style.unit * 0.85

            // Top bar: ← back on the left, todo number on the right.
            RowLayout {
                Layout.fillWidth: true
                spacing: detail.style.unit * 0.5

                Item {
                    objectName: "detailBack"
                    implicitWidth: backLabel.implicitWidth + detail.style.unit * 0.5
                    implicitHeight: backLabel.implicitHeight + detail.style.unit * 0.35

                    Rectangle {
                        anchors.fill: parent
                        radius: detail.style.unit * 0.3
                        color: backArea.containsMouse ? detail.style.withAlpha(detail.style.text, 0.08) : "transparent"
                    }

                    Text {
                        id: backLabel

                        anchors.centerIn: parent
                        text: "← back"
                        color: backArea.containsMouse ? detail.style.accent : detail.style.dim
                        font.family: detail.style.mono
                        font.pixelSize: detail.style.unit * 0.62
                    }

                    MouseArea {
                        id: backArea

                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: detail.closed()
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: detail.valid ? `# ${detail.info.number}` : ""
                    color: detail.style.dim
                    font.family: detail.style.mono
                    font.pixelSize: detail.style.unit * 0.6
                }
            }

            // Header: circle toggle, large title, and project/context tags.
            RowLayout {
                Layout.fillWidth: true
                spacing: detail.style.unit * 0.7

                Item {
                    objectName: "detailCircle"
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: detail.style.unit * 0.25
                    implicitWidth: detail.style.unit * 1.4
                    implicitHeight: detail.style.unit * 1.4

                    Rectangle {
                        anchors.centerIn: parent
                        width: detail.style.unit * 0.85
                        height: width
                        radius: width / 2
                        color: detail.valid && detail.info.done ? detail.style.mid : "transparent"
                        border.width: 2
                        border.color: circleArea.containsMouse ? detail.style.accent : detail.style.mid
                    }

                    MouseArea {
                        id: circleArea

                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: detail.toggleDone()
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: detail.style.unit * 0.3

                    // Read-only text the mouse can select, for Ctrl+C.
                    TextEdit {
                        objectName: "detailTitle"
                        Layout.fillWidth: true
                        text: detail.valid ? detail.info.title : ""
                        readOnly: true
                        selectByMouse: true
                        selectionColor: detail.style.accent
                        wrapMode: TextEdit.Wrap
                        color: detail.valid && detail.info.done ? detail.style.dim : detail.style.text
                        font.strikeout: detail.valid && detail.info.done
                        font.family: detail.style.geometric
                        font.pixelSize: detail.style.unit * 1.25
                    }

                    Flow {
                        Layout.fillWidth: true
                        visible: detail.valid && (detail.info.projects.length > 0 || detail.info.contexts.length > 0)
                        spacing: detail.style.unit * 0.45

                        Repeater {
                            model: detail.valid ? detail.info.projects : []

                            Text {
                                required property string modelData

                                text: modelData
                                color: detail.style.accent
                                font.family: detail.style.mono
                                font.pixelSize: detail.style.unit * 0.62
                            }
                        }

                        Repeater {
                            model: detail.valid ? detail.info.contexts : []

                            Text {
                                required property string modelData

                                text: modelData
                                color: detail.style.dim
                                font.family: detail.style.mono
                                font.pixelSize: detail.style.unit * 0.62
                            }
                        }
                    }
                }
            }

            // Inline editor for the todo's line text, with +project/@context completion and preview.
            TodoInput {
                id: editInput

                objectName: "detailEditInput"
                Layout.fillWidth: true
                focus: true
                style: detail.style
                touch: detail.touch
                placeholder: "edit todo text"
                label: detail.edited ? "EDITING · ↵ SAVE" : ""
                mark: Rectangle {
                    implicitWidth: detail.style.unit * 0.55
                    implicitHeight: implicitWidth
                    radius: 0
                    color: "transparent"
                    border.width: 2
                    border.color: detail.style.accent
                }
                suggestions: editInput.word === "" ? [] : detail.todos.completions(editInput.word)
                // The preview only once the text changes: before, the page above says it all.
                previewTitle: detail.edited ? detail.editReading.title ?? "" : ""
                previewParts: detail.edited ? detail.editReading.parts ?? [] : []
                previewWarnings: detail.edited ? (detail.editReading.notDates ?? []).map(word => `${word} is not a date`) : []
                onKeyPressed: event => {
                    if (detail.handleCommonKey(event)) {
                        return;
                    }
                    const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                    if (enter) {
                        detail.saveEdit();
                    } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                        if (editInput.text !== detail.savedText) {
                            editInput.text = detail.savedText;
                        } else {
                            detail.closed();
                        }
                    } else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                        // keep focus inside the detail page
                    } else {
                        return;
                    }
                    event.accepted = true;
                }
            }

            // Structured fields: shown only when present.
            Rectangle {
                Layout.fillWidth: true
                visible: detail.fields.length > 0
                implicitHeight: 1
                color: detail.style.hair
            }

            GridLayout {
                Layout.fillWidth: true
                visible: detail.fields.length > 0
                columns: 2
                columnSpacing: detail.style.unit * 1.2
                rowSpacing: detail.style.unit * 0.4

                Repeater {
                    model: detail.fields

                    RowLayout {
                        id: fieldRow

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: detail.style.unit * 0.55

                        Text {
                            Layout.preferredWidth: detail.style.unit * 4.8
                            text: fieldRow.modelData.label
                            color: detail.style.dim
                            font.family: detail.style.mono
                            font.pixelSize: detail.style.unit * 0.52
                            font.letterSpacing: detail.style.unit * 0.08
                        }

                        TextEdit {
                            Layout.fillWidth: true
                            text: fieldRow.modelData.value
                            readOnly: true
                            selectByMouse: true
                            selectionColor: detail.style.accent
                            wrapMode: TextEdit.Wrap
                            color: fieldRow.modelData.colour
                            font.family: detail.style.geometric
                            font.pixelSize: detail.style.unit * 0.72
                            font.underline: fieldRow.modelData.parentNumber > 0 && parentLink.containsMouse

                            MouseArea {
                                id: parentLink

                                anchors.fill: parent
                                enabled: fieldRow.modelData.parentNumber > 0
                                hoverEnabled: enabled
                                onClicked: detail.opened(fieldRow.modelData.parentNumber)
                            }
                        }
                    }
                }
            }

            // Action toggles: clickable pills for the todo's common operations.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: detail.style.hair
            }

            Flow {
                Layout.fillWidth: true
                spacing: detail.style.unit * 0.5

                // Static model so toggling a pill never recreates the delegates.
                Repeater {
                    model: ["planned", "waiting", "someday", "timer", "remove"]

                    Rectangle {
                        id: pill

                        required property string modelData
                        readonly property bool active: {
                            if (!detail.valid) {
                                return false;
                            }
                            if (modelData === "planned") {
                                return detail.info.plannedToday;
                            }
                            if (modelData === "waiting") {
                                return detail.info.waiting;
                            }
                            if (modelData === "someday") {
                                return detail.info.someday;
                            }
                            return modelData === "timer" && detail.timerActive;
                        }
                        readonly property bool danger: modelData === "remove"
                        readonly property string label: {
                            if (modelData === "planned") {
                                return "for today";
                            }
                            if (modelData === "waiting") {
                                return "@waiting";
                            }
                            if (modelData === "someday") {
                                return "@someday";
                            }
                            if (modelData === "timer") {
                                return detail.timerActive ? `■ ${detail.style.clock(detail.timer.runningMinutes)}` : "▶ timer";
                            }
                            return "remove";
                        }

                        objectName: "action" + modelData[0].toUpperCase() + modelData.slice(1)
                        implicitWidth: pillText.implicitWidth + detail.style.unit * 0.9
                        implicitHeight: pillText.implicitHeight + detail.style.unit * 0.45
                        radius: detail.style.unit * 0.35
                        color: {
                            if (pill.active) {
                                return detail.style.withAlpha(detail.style.accent, 0.2);
                            }
                            if (pillArea.containsMouse) {
                                return detail.style.withAlpha(pill.danger ? detail.style.late : detail.style.text, 0.1);
                            }
                            return detail.style.withAlpha(detail.style.text, 0.05);
                        }
                        border.width: 1
                        border.color: pill.active ? detail.style.withAlpha(detail.style.accent, 0.55) : detail.style.hair

                        Text {
                            id: pillText

                            anchors.centerIn: parent
                            text: pill.label
                            color: {
                                if (pill.active) {
                                    return detail.style.accent;
                                }
                                if (pill.danger && pillArea.containsMouse) {
                                    return detail.style.late;
                                }
                                return detail.style.text;
                            }
                            font.family: detail.style.mono
                            font.pixelSize: detail.style.unit * 0.58
                        }

                        MouseArea {
                            id: pillArea

                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: {
                                if (pill.modelData === "planned") {
                                    detail.todos.togglePlanned(detail.number);
                                } else if (pill.modelData === "waiting") {
                                    detail.todos.toggleWaiting(detail.number);
                                } else if (pill.modelData === "someday") {
                                    detail.todos.toggleSomeday(detail.number);
                                } else if (pill.modelData === "timer") {
                                    detail.toggleTimer();
                                } else if (pill.modelData === "remove") {
                                    detail.removeTodo();
                                }
                            }
                        }
                    }
                }
            }

            // Subtasks section.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: detail.style.hair
            }

            Text {
                text: detail.valid && detail.info.subtasks.length > 0 ? `SUBTASKS · ${detail.info.subtasks.length}` : "SUBTASKS"
                color: detail.style.dim
                font.family: detail.style.mono
                font.pixelSize: detail.style.unit * 0.55
                font.letterSpacing: detail.style.unit * 0.1
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: detail.valid && detail.info.subtasks.length > 0
                spacing: detail.style.unit * 0.2

                Repeater {
                    model: detail.valid ? detail.info.subtasks : []

                    Item {
                        id: subRow

                        required property var modelData
                        readonly property var subDue: detail.style.dueLabel(modelData.due)

                        objectName: "detailSubtask"
                        Layout.fillWidth: true
                        implicitHeight: subCells.implicitHeight + detail.style.unit * 0.5

                        Rectangle {
                            anchors.fill: parent
                            radius: detail.style.unit * 0.35
                            color: subArea.containsMouse ? detail.style.withAlpha(detail.style.text, 0.06) : "transparent"
                        }

                        RowLayout {
                            id: subCells

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: detail.style.unit * 0.4 + subRow.modelData.depth * detail.style.unit * 1.1
                            anchors.rightMargin: detail.style.unit * 0.4
                            spacing: detail.style.unit * 0.55

                            Rectangle {
                                id: subCircle

                                objectName: "subtaskCircle"
                                implicitWidth: detail.style.unit * 0.55
                                implicitHeight: implicitWidth
                                radius: width / 2
                                color: subRow.modelData.done ? detail.style.mid : "transparent"
                                border.width: 1.5
                                border.color: detail.style.mid
                            }

                            Text {
                                Layout.fillWidth: true
                                text: subRow.modelData.title
                                wrapMode: Text.Wrap
                                color: subRow.modelData.done ? detail.style.dim : detail.style.text
                                font.strikeout: subRow.modelData.done
                                font.family: detail.style.geometric
                                font.pixelSize: detail.style.unit * 0.8
                            }

                            Text {
                                visible: text !== ""
                                text: subRow.subDue.text
                                color: subRow.subDue.colour
                                font.family: detail.style.mono
                                font.pixelSize: detail.style.unit * 0.58
                            }
                        }

                        MouseArea {
                            id: subArea

                            function onSubCircle(x: real, y: real): bool {
                                const pad = detail.style.unit * 0.35;
                                const at = mapToItem(subCircle, x, y);
                                return at.x >= -pad && at.x <= subCircle.width + pad && at.y >= -pad && at.y <= subCircle.height + pad;
                            }

                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: mouse => {
                                if (onSubCircle(mouse.x, mouse.y)) {
                                    detail.todos.setDone(subRow.modelData.number, !subRow.modelData.done);
                                }
                            }
                            onDoubleClicked: mouse => {
                                if (!onSubCircle(mouse.x, mouse.y)) {
                                    detail.opened(subRow.modelData.number);
                                }
                            }
                        }
                    }
                }
            }

            TodoInput {
                id: subtaskInput

                objectName: "detailSubtaskInput"
                Layout.fillWidth: true
                style: detail.style
                touch: detail.touch
                placeholder: "add a subtask"
                mark: Rectangle {
                    implicitWidth: detail.style.unit * 0.55
                    implicitHeight: implicitWidth
                    radius: width / 2
                    color: "transparent"
                    border.width: 2
                    border.color: detail.style.accent
                }
                suggestions: subtaskInput.word === "" ? [] : detail.todos.completions(subtaskInput.word)
                previewTitle: detail.subtaskReading.title ?? ""
                previewParts: detail.subtaskReading.parts ?? []
                previewWarnings: (detail.subtaskReading.notDates ?? []).map(word => `${word} is not a date`)
                onKeyPressed: event => {
                    if (detail.handleCommonKey(event)) {
                        return;
                    }
                    const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                    if (enter) {
                        detail.addSubtask();
                    } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                        if (subtaskInput.text !== "") {
                            subtaskInput.clear();
                        } else {
                            detail.closed();
                        }
                    } else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                        // keep focus inside the detail page
                    } else {
                        return;
                    }
                    event.accepted = true;
                }
            }
        }
    }
}
