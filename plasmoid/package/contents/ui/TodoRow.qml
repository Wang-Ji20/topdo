pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// One row of the todo list: its number, chevron, circle, priority, title and tags; on touch, the
// box that edits it in place. TodoOpen owns the list's state: the row shows what it is given and
// says what the pointer did through its signals.
Item {
    id: row

    required property Style style
    required property TodoModel todos
    // The list the row is in: the pointer and the drag are in its coordinates.
    required property ListView view
    property bool touch: false
    property bool highlighted: false
    // The title as shown, with the filter's words underlined.
    property string shownTitle: title
    // Whether the "for today" label shows: not in the today view, where every row is planned.
    property bool showPlanned: true
    // Whether a press and move drags the row; no drag while the list is filtered.
    property bool canDrag: true
    // The number of the todo being dragged, or -1.
    property int dragNumber: -1
    // Touch: the row is the box that edits its todo.
    property bool editingHere: false

    required property int index
    required property int number
    required property string title
    required property bool done
    required property int depth
    required property var due
    required property var start
    required property string repeat
    required property string priority
    required property list<string> tags
    required property bool planned
    required property bool groupLine
    required property bool foldable
    required property bool folded
    required property int hidden
    required property string editText
    readonly property var dueLabel: row.style.dueLabel(due)

    // Each, but pointerMoved and dragged, also selects the row.
    signal selected // a plain click
    signal ticked // a click on the circle
    signal held // touch: a long press, for the menu
    signal editWanted // touch: a tap on the text
    signal detailWanted // desktop: a double click
    signal edited(string text) // touch: Enter in the box
    signal editCancelled // touch: Back or Esc in the box
    signal pointerMoved(point at) // while pressed, in the view's coordinates
    signal dragStarted(real x) // x of the press in the view's content
    signal dragMoved
    signal dropped

    width: ListView.view.width
    height: (editingHere ? editor.implicitHeight : cells.implicitHeight) + row.style.unit * 0.75
    opacity: row.dragNumber === number ? 0.4 : 1

    Rectangle {
        objectName: "rowBackground"
        anchors.fill: parent
        radius: row.style.unit * 0.4
        color: row.highlighted ? row.style.withAlpha(row.style.accent, 0.16) : (rowArea.containsMouse && !row.touch && row.dragNumber < 0 ? row.style.withAlpha(row.style.text, 0.06) : "transparent")
    }

    RowLayout {
        id: cells

        visible: !row.editingHere
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: row.style.unit * 0.45
        anchors.rightMargin: row.style.unit * 0.45
        spacing: row.style.unit * 0.6

        Text {
            Layout.preferredWidth: row.style.unit * 1.2
            horizontalAlignment: Text.AlignRight
            opacity: row.groupLine ? 0 : 1
            text: row.number
            color: row.style.dim
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.55
        }

        // ▾ or ▸ before a todo with subtasks, or the line of a folded group; a click on it
        // folds or unfolds. Empty space before other todos, so the circles line up.
        Text {
            id: chevron

            objectName: "chevron"

            Layout.preferredWidth: row.style.unit * 0.6
            horizontalAlignment: Text.AlignHCenter
            opacity: row.foldable || row.groupLine ? 1 : 0
            text: row.folded ? "▸" : "▾"
            color: row.style.dim
            font.pixelSize: row.style.unit * 0.65
        }

        // Subtasks: indented, with a short line before the circle.
        Rectangle {
            visible: row.depth > 0
            Layout.leftMargin: (row.depth - 1) * row.style.unit * 1.1
            implicitWidth: row.style.unit * 0.55
            implicitHeight: 1
            color: row.style.dim
        }

        Rectangle {
            id: circle

            objectName: "circle"

            visible: !row.groupLine
            implicitWidth: row.style.unit * 0.55
            implicitHeight: implicitWidth
            radius: width / 2
            color: row.done ? row.style.mid : "transparent"
            border.width: 1.5
            border.color: row.style.mid
        }

        // The priority, small in the accent colour: it decides which todo the badge
        // shows next. Every todo keeps its place, so the titles line up.
        Text {
            objectName: "priority"

            visible: !row.groupLine
            Layout.preferredWidth: row.style.unit * 0.5
            text: row.priority
            color: row.style.accent
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.62
            font.bold: true
        }

        Text {
            objectName: "title"

            Layout.fillWidth: true
            textFormat: Text.StyledText
            text: row.groupLine ? `${row.hidden} todos` : row.shownTitle
            wrapMode: Text.Wrap
            color: row.done || row.groupLine ? row.style.dim : row.style.text
            font.strikeout: row.done
            font.family: row.style.geometric
            font.pixelSize: row.style.unit * 0.85
        }

        // Contexts and other projects, small: they belong to the todo but aren't its
        // title. The keys are in the panel's hint line, so nothing here changes with
        // the highlight and the title never reflows.
        Text {
            visible: row.tags.length > 0
            text: row.tags.join("  ")
            color: row.style.dim
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.55
        }

        Text {
            visible: row.folded && !row.groupLine
            text: `${row.hidden} hidden`
            color: row.style.dim
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.55
        }

        Text {
            visible: row.planned && row.showPlanned
            text: "for today" // "today" alone is the due label
            color: row.style.accent
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.55
        }

        Text {
            visible: text !== ""
            text: row.dueLabel.text
            color: row.dueLabel.colour
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.6
        }

        // A later todo's start date, "Sun 29 Nov", and a repeat, "↻ 1w".
        Text {
            objectName: "start"

            visible: text !== ""
            text: {
                const parts = [];
                if (row.start && !isNaN(row.start.getTime()))
                    parts.push(Qt.locale().toString(row.start, "ddd d MMM"));
                if (row.repeat !== "")
                    parts.push(`↻ ${row.repeat}`);
                return parts.join("  ");
            }
            color: row.style.dim
            font.family: row.style.mono
            font.pixelSize: row.style.unit * 0.55
        }
    }

    // Touch: the todo's whole line, wrapped, edited where it stands. Enter saves, Back or
    // Esc cancels. See docs/design/phone.md, "Touch".
    Rectangle {
        anchors.fill: editor
        anchors.margins: -row.style.unit * 0.3
        visible: row.editingHere
        radius: row.style.unit * 0.3
        color: row.style.withAlpha(row.style.accent, 0.08)
        border.width: 1
        border.color: row.style.withAlpha(row.style.accent, 0.5)
    }

    TextEdit {
        id: editor

        objectName: "editor"

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: row.style.unit * 0.75
        anchors.rightMargin: row.style.unit * 0.75
        visible: row.editingHere
        wrapMode: TextEdit.Wrap
        color: row.style.text
        selectionColor: row.style.accent
        font.family: row.style.geometric
        font.pixelSize: row.style.unit * 0.85
        onVisibleChanged: {
            if (visible) {
                text = row.editText;
                cursorPosition = length;
                forceActiveFocus(); // opens the soft keyboard
            }
        }
        Keys.onPressed: event => {
            const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
            if (!enter && event.key !== Qt.Key_Escape && event.key !== Qt.Key_Back) {
                return;
            }
            event.accepted = true;
            focus = false; // closes the soft keyboard; hiding the box alone doesn't
            if (enter) {
                row.edited(text);
            } else {
                row.editCancelled();
            }
        }
    }

    // Desktop: hover tints faintly without moving selection, click selects, clicking the
    // circle ticks, double-click opens the detail page, press and move drags.
    // Touch: see row.touch.
    MouseArea {
        id: rowArea

        property point pressedAt
        property bool dragged: false

        function onCircle(x: real, y: real): bool {
            if (row.groupLine) {
                return false;
            }
            const pad = row.style.unit * 0.35;
            const at = mapToItem(circle, x, y);
            return at.x >= -pad && at.x <= circle.width + pad && at.y >= -pad && at.y <= circle.height + pad;
        }

        anchors.fill: parent
        enabled: !row.editingHere // the box takes the taps
        hoverEnabled: true
        preventStealing: !row.touch
        onPressed: mouse => {
            pressedAt = Qt.point(mouse.x, mouse.y);
            dragged = false;
        }
        onPositionChanged: mouse => {
            if (!pressed) {
                return;
            }
            row.pointerMoved(mapToItem(row.view, mouse.x, mouse.y));
            const moved = Math.hypot(mouse.x - pressedAt.x, mouse.y - pressedAt.y);
            if (!row.touch && !dragged && !row.groupLine && row.canDrag && moved >= row.style.unit * 0.5) {
                dragged = true;
                const start = mapToItem(row.view.contentItem, pressedAt.x, pressedAt.y);
                row.dragStarted(start.x);
            }
            if (row.dragNumber >= 0) {
                row.dragMoved();
            }
        }
        onReleased: {
            if (row.dragNumber >= 0) {
                row.dropped();
            }
        }
        onPressAndHold: mouse => {
            if (!row.touch) {
                mouse.accepted = false; // a slow click still selects or ticks
                return;
            }
            if (!row.groupLine) {
                row.held();
            }
        }
        onClicked: mouse => {
            if (dragged) {
                return; // the end of a drag, or one Esc cancelled
            }
            const onChevron = mapToItem(chevron, mouse.x, mouse.y);
            if (row.foldable && chevron.contains(onChevron)) {
                row.folded ? row.todos.unfold(row.index) : row.todos.fold(row.index);
                row.selected();
            } else if (row.groupLine) {
                row.todos.unfold(row.index);
                row.selected();
            } else if (onCircle(mouse.x, mouse.y)) {
                row.ticked();
            } else if (row.touch) {
                row.editWanted(); // the row turns into its box
            } else {
                row.selected();
            }
        }
        onDoubleClicked: mouse => {
            if (row.touch || row.groupLine) {
                return;
            }
            const onChevron = mapToItem(chevron, mouse.x, mouse.y);
            if ((row.foldable && chevron.contains(onChevron)) || onCircle(mouse.x, mouse.y)) {
                return;
            }
            row.detailWanted();
        }
    }
}
