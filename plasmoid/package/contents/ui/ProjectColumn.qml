pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The project column. At rest, one square per active project visualizing this week's time on it,
// and the sizes of the GTD lists pinned to the bottom. Open, a GTD system: Page Up and Page Down step
// through the views (the project cards, next actions, waiting, someday, the inbox, the weekly
// review), each but the cards and the review a list
// that works like the todo column; Enter on a card opens that project's list, Esc comes back.
// See docs/design/gtd.md and docs/design/project-today.md.
FocusScope {
    id: column

    objectName: "projectColumn"

    required property Style style
    required property TodoModel todos
    required property ProjectModel project
    required property DeadlineModel deadlines
    required property TimerModel timer
    property bool active: false
    property bool open: false
    // The phone: the views' lists read touch, see TodoOpen.touch.
    property bool touch: false
    // The open view: an index into `views`, and the project opened from the cards, or empty.
    property int view: 0
    property string opened: ""
    // The view to come back to with Esc from a list the review opened, or -1.
    property int returnTo: -1
    // Whether Someday/Maybe was opened since the last review: the review's fourth step.
    property bool somedaySeen: false
    // The review's steps not done yet.
    readonly property int reviewSteps: [project.inboxCount > 0, project.stalled.length > 0, project.waitingPastCount > 0, !somedaySeen].filter(Boolean).length
    readonly property var views: [
        {
            "label": "PROJECTS",
            "name": "",
            "count": column.project.cards.length
        },
        {
            "label": "NEXT",
            "name": "next",
            "count": column.project.nextCount
        },
        {
            "label": "WAITING",
            "name": "waiting",
            "count": column.project.waitingCount
        },
        {
            "label": "SOMEDAY",
            "name": "someday",
            "count": column.project.somedayCount
        },
        {
            "label": "INBOX",
            "name": "inbox",
            "count": column.project.inboxCount
        },
        {
            "label": "REVIEW",
            "name": "",
            "count": column.reviewSteps
        }
    ]
    // The view name the list's TodoModel takes; see TodoModel::view.
    readonly property string listView: opened !== "" ? "+" + opened : views[view].name
    readonly property bool showsCards: view === 0 && opened === ""
    readonly property bool showsReview: view === 5
    // Active projects with this week's time, most time first, for the overview squares.
    // The panel's hint line while the column is open.
    readonly property string hint: (opened !== "" ? "⌃I  outcome     " : "") + "⇞ ⇟  views     ↑ ↓  pick     ↵  open or tick     ⌃S  timer     ⌃E  rename or edit     ⌃D  deadline     ⌃W ⌃M  waiting someday     esc  back"
    readonly property var weekSquares: {
        const items = project.cards.map(card => {
            const times = timer.projectTimes[card.name] ?? null;
            const guess = times === null && card.weekSeconds !== undefined;
            const minutes = times !== null ? times.week : (guess ? Math.round(card.weekSeconds / 60) : 0);
            return {
                "name": card.name,
                "minutes": minutes,
                "guess": guess,
                "running": timer.running && timer.runningProject === card.name,
                "hue": timer.hue(card.name)
            };
        });
        items.sort((a, b) => b.minutes - a.minutes);
        return items;
    }
    readonly property int weekTotalMinutes: weekSquares.reduce((sum, item) => sum + item.minutes, 0)
    readonly property int weekMaxMinutes: Math.max(1, ...weekSquares.map(item => item.minutes))
    // The timer's time on the opened project, or null without a session.
    readonly property var openedTimes: timer.projectTimes[opened] ?? null
    // The opened project's card, or null for one without open todos.
    readonly property var openedCard: project.cards.find(card => card.name === opened) ?? null
    // Whether Ctrl+I is editing the opened project's outcome.
    property bool editingOutcome: false

    // A message for the panel's hint line.
    signal told(string message)
    // Touch (the phone): a row of a view's list was held; the app shows its menu for that list.
    signal held(TodoOpen list)
    // A project tile in the overview was clicked: the panel opens the column straight into it.
    signal projectPicked(string name)

    // Short weekly duration for a project tile: "4h 10", "45m", or "—".
    function squareDuration(minutes: int, guess: bool): string {
        if (minutes <= 0) {
            return "—";
        }
        const prefix = guess ? "~" : "";
        if (minutes < 60) {
            return `${prefix}${minutes}m`;
        }
        const hours = Math.floor(minutes / 60);
        const rem = minutes % 60;
        return rem > 0 ? `${prefix}${hours}h ${String(rem).padStart(2, "0")}` : `${prefix}${hours}h`;
    }

    // Worst aspect ratio of a squarified-treemap strip of scaled areas along a side of length `side`.
    function stripWorst(areas: var, side: real): real {
        let sum = 0;
        let maxArea = 0;
        let minArea = Infinity;
        for (let i = 0; i < areas.length; ++i) {
            const a = areas[i];
            sum += a;
            if (a > maxArea) {
                maxArea = a;
            }
            if (a < minArea) {
                minArea = a;
            }
        }
        if (sum <= 0 || minArea <= 0 || side <= 0) {
            return Infinity;
        }
        const side2 = side * side;
        const sum2 = sum * sum;
        return Math.max((side2 * maxArea) / sum2, sum2 / (side2 * minArea));
    }

    // Squarified treemap (Bruls et al.): fills `width × height` with one rectangle per project.
    // Reserves a guaranteed floor area for every tile so quiet projects always show their full
    // label, then distributes the remaining area in proportion to weekly time.
    function layoutTreemap(items: var, width: real, height: real): var {
        if (items.length === 0 || width <= 0 || height <= 0) {
            return [];
        }
        const totalArea = width * height;
        const totalMinutes = items.reduce((sum, item) => sum + item.minutes, 0);
        const minTileArea = column.style.unit * 4.4 * column.style.unit * 3.0;
        const minShare = Math.min(0.85 / items.length, Math.max(0.45 / items.length, minTileArea / totalArea));
        const floorArea = totalMinutes > 0 ? totalArea * minShare : totalArea / items.length;
        const extraArea = Math.max(0, totalArea - floorArea * items.length);
        const areas = items.map(item => totalMinutes > 0 ? floorArea + extraArea * (item.minutes / totalMinutes) : floorArea);

        const rects = [];
        let rx = 0;
        let ry = 0;
        let rw = width;
        let rh = height;
        let i = 0;

        while (i < items.length) {
            const vertical = rw >= rh;
            const side = vertical ? rh : rw;
            const row = [i];
            const rowAreas = [areas[i]];
            let best = stripWorst(rowAreas, side);
            ++i;
            while (i < items.length) {
                rowAreas.push(areas[i]);
                const nextWorst = stripWorst(rowAreas, side);
                if (nextWorst <= best) {
                    row.push(i);
                    best = nextWorst;
                    ++i;
                } else {
                    rowAreas.pop();
                    break;
                }
            }
            const rowSum = rowAreas.reduce((sum, a) => sum + a, 0);
            const thickness = side > 0 ? rowSum / side : 0;
            let offset = 0;
            for (let j = 0; j < row.length; ++j) {
                const len = thickness > 0 ? rowAreas[j] / thickness : 0;
                const item = items[row[j]];
                rects.push({
                    "name": item.name,
                    "minutes": item.minutes,
                    "guess": item.guess,
                    "running": item.running,
                    "hue": item.hue,
                    "x": vertical ? rx : rx + offset,
                    "y": vertical ? ry + offset : ry,
                    "w": vertical ? thickness : len,
                    "h": vertical ? len : thickness
                });
                offset += len;
            }
            if (vertical) {
                rx += thickness;
                rw -= thickness;
            } else {
                ry += thickness;
                rh -= thickness;
            }
        }
        return rects;
    }

    function stepView(by: int) {
        column.show((column.view + by + column.views.length) % column.views.length);
        column.returnTo = -1;
    }

    function show(view: int) {
        column.view = view;
        column.opened = "";
        if (view === 3) {
            column.somedaySeen = true;
        }
    }

    function openProject(name: string) {
        column.opened = name;
    }

    function editOutcome() {
        column.editingOutcome = true;
        outcomeInput.text = column.project.outcome(column.opened);
        outcomeInput.forceActiveFocus();
    }

    function endOutcome() {
        column.editingOutcome = false;
        (content.item as Item)?.forceActiveFocus();
    }

    onOpenedChanged: editingOutcome = false
    // The column stays loaded when it opens, so it takes the keys itself.
    onOpenChanged: {
        column.opened = "";
        column.view = 0;
        column.returnTo = -1;
        if (open) {
            column.forceActiveFocus();
        }
    }
    // Keys the cards and the list leave alone come up here.
    Keys.onPressed: event => {
        if (!column.open) {
            return;
        }
        if (event.key === Qt.Key_PageDown) {
            column.stepView(1);
        } else if (event.key === Qt.Key_PageUp) {
            column.stepView(-1);
        } else if (event.key === Qt.Key_I && (event.modifiers & Qt.ControlModifier) && column.opened !== "") {
            column.editOutcome();
        } else if ((event.key === Qt.Key_Escape || event.key === Qt.Key_Back) && column.opened !== "") {
            column.opened = ""; // back to the cards, before the panel's step back
        } else if ((event.key === Qt.Key_Escape || event.key === Qt.Key_Back) && column.returnTo >= 0) {
            column.show(column.returnTo); // back to the review
            column.returnTo = -1;
        } else {
            return; // on to the panel
        }
        event.accepted = true;
    }

    // The list of a view other than the cards; the todo file is the panel's.
    TodoModel {
        id: viewTodos

        path: column.todos.path
        foldsPath: column.todos.foldsPath
        view: column.listView
    }

    // At rest: one square per active project visualizing this week's time, with the GTD list
    // counts pinned to the bottom. See "The column at rest" in docs/design/gtd.md.
    ColumnLayout {
        anchors.fill: parent
        visible: !column.open
        spacing: column.style.unit * 0.65

        ColumnLabel {
            Layout.fillWidth: true
            style: column.style
            number: 2
            name: "Project"
            active: column.active
        }

        Text {
            objectName: "weekSummary"
            Layout.fillWidth: true
            visible: column.weekSquares.length > 0
            text: {
                const count = `${column.weekSquares.length} ${column.weekSquares.length === 1 ? "project" : "projects"}`;
                const extra = column.weekSquares.length > 12 ? ` (+${column.weekSquares.length - 12})` : "";
                if (column.weekTotalMinutes > 0) {
                    return `THIS WEEK · ${column.style.duration(column.weekTotalMinutes * 60)}${extra}`;
                }
                return `${count}${extra}`;
            }
            elide: Text.ElideRight
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.54
            font.letterSpacing: column.style.unit * 0.08
        }

        Text {
            Layout.fillWidth: true
            visible: column.weekSquares.length === 0
            text: "no project"
            color: column.style.dim
            font.family: column.style.geometric
            font.weight: Font.Light
            font.pixelSize: column.style.unit * 2.2
        }

        Text {
            Layout.fillWidth: true
            visible: column.weekSquares.length === 0
            text: "Add +Name to a todo to start a project."
            wrapMode: Text.Wrap
            color: column.style.dim
            font.family: column.style.mono
            font.pixelSize: column.style.unit * 0.62
        }

        Item {
            id: treemap

            readonly property real gap: column.style.unit * 0.35
            readonly property var tiles: column.layoutTreemap(column.weekSquares.slice(0, 12), width + gap, height + gap)

            objectName: "projectSquares"
            visible: column.weekSquares.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            Repeater {
                model: treemap.tiles

                Rectangle {
                    id: tile

                    required property var modelData
                    readonly property color colour: column.style.projectColour(modelData.hue)
                    readonly property real ratio: modelData.minutes > 0 ? modelData.minutes / column.weekMaxMinutes : 0
                    readonly property real minSide: Math.min(width, height)

                    objectName: "projectSquare-" + modelData.name
                    x: modelData.x
                    y: modelData.y
                    width: Math.max(0, modelData.w - treemap.gap)
                    height: Math.max(0, modelData.h - treemap.gap)
                    radius: column.style.unit * 0.35
                    color: modelData.minutes > 0 ? column.style.withAlpha(colour, (tileMouse.containsMouse ? 0.28 : 0.2) + 0.22 * ratio) : column.style.withAlpha(column.style.text, tileMouse.containsMouse ? 0.09 : 0.04)
                    border.width: modelData.running ? 1.5 : 1
                    border.color: modelData.running || tileMouse.containsMouse ? colour : modelData.minutes > 0 ? column.style.withAlpha(colour, 0.5) : column.style.hair
                    clip: true

                    MouseArea {
                        id: tileMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: column.projectPicked(tile.modelData.name)
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Math.max(column.style.unit * 0.25, Math.min(column.style.unit * 0.45, tile.minSide * 0.1))
                        spacing: column.style.unit * 0.1

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: column.style.unit * 0.2

                            Text {
                                visible: tile.modelData.running
                                text: "▶"
                                color: tile.colour
                                font.family: column.style.mono
                                font.pixelSize: column.style.unit * 0.48
                            }

                            Text {
                                Layout.fillWidth: true
                                text: tile.modelData.name
                                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                maximumLineCount: tile.height > column.style.unit * 5 ? 3 : 2
                                elide: Text.ElideRight
                                color: column.style.text
                                font.family: column.style.geometric
                                font.pixelSize: Math.max(column.style.unit * 0.56, Math.min(column.style.unit * 0.95, tile.minSide * 0.16))
                            }
                        }

                        Item {
                            Layout.fillHeight: true
                            Layout.minimumHeight: 0
                        }

                        Text {
                            objectName: "squareTime"
                            Layout.fillWidth: true
                            text: column.squareDuration(tile.modelData.minutes, tile.modelData.guess)
                            elide: Text.ElideRight
                            color: tile.modelData.minutes > 0 ? column.style.text : column.style.dim
                            font.family: column.style.mono
                            font.pixelSize: Math.max(column.style.unit * 0.5, Math.min(column.style.unit * 0.8, tile.minSide * 0.13))
                        }
                    }
                }
            }
        }

        Item {
            visible: column.weekSquares.length === 0
            Layout.fillHeight: true
        }

        // GTD list counts and review age, pinned tightly to the bottom.
        ColumnLayout {
            Layout.fillWidth: true
            spacing: column.style.unit * 0.3

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: column.style.hair
            }

            Flow {
                objectName: "listSizes"
                Layout.fillWidth: true
                spacing: column.style.unit * 0.65

                Repeater {
                    model: [["INBOX", column.project.inboxCount], ["NEXT", column.project.nextCount], ["WAITING", column.project.waitingCount], ["SOMEDAY", column.project.somedayCount]]

                    Text {
                        required property var modelData

                        text: `${modelData[0]} ${modelData[1]}`
                        color: column.style.dim
                        font.family: column.style.mono
                        font.pixelSize: column.style.unit * 0.54
                        font.letterSpacing: column.style.unit * 0.08
                    }
                }

                Text {
                    visible: column.project.waitingPastCount > 0
                    text: `${column.project.waitingPastCount} to follow up`
                    color: column.style.late
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.54
                }
            }

            Text {
                objectName: "reviewAge"
                text: column.project.reviewDays < 0 ? "no weekly review yet" : column.project.reviewDays === 0 ? "reviewed today" : `review ${column.project.reviewDays} days ago`
                color: column.project.reviewDays < 0 || column.project.reviewDays > 7 ? column.style.late : column.style.dim
                font.family: column.style.mono
                font.pixelSize: column.style.unit * 0.54
            }
        }
    }

    // Open: the views across the top, then the cards or a list.
    ColumnLayout {
        anchors.fill: parent
        visible: column.open
        spacing: column.style.unit * 0.8

        // The views; on a phone's narrow column they wrap onto a second line.
        Flow {
            objectName: "viewTabs"
            Layout.fillWidth: true
            spacing: column.style.unit * 1.2

            Repeater {
                model: column.views

                Text {
                    required property int index
                    required property var modelData

                    text: `${modelData.label} ${modelData.count}`
                    color: index === column.view ? column.style.accent : column.style.dim
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.6
                    font.letterSpacing: column.style.unit * 0.1
                    font.underline: index === column.view

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            column.show(parent.index);
                            column.returnTo = -1;
                        }
                    }
                }
            }
        }

        // An opened project's head: its name, then the card's summary with its outcome, or for a
        // project without open todos the name alone. See docs/design/project-page.md.
        Text {
            Layout.fillWidth: true
            visible: column.opened !== ""
            text: column.opened
            elide: Text.ElideRight
            color: column.style.text
            font.family: column.style.geometric
            font.pixelSize: column.style.unit * 1.6
        }

        // At most a third of the column, so the list keeps the rest.
        Loader {
            Layout.fillWidth: true
            Layout.maximumHeight: column.height / 3
            clip: true
            active: column.openedCard !== null
            visible: active && !column.editingOutcome

            sourceComponent: ColumnLayout {
                spacing: column.style.unit * 0.5

                ProjectSummary {
                    objectName: "projectHead"
                    Layout.fillWidth: true
                    style: column.style
                    timer: column.timer
                    card: column.openedCard
                    showsName: false
                    outcomePlaceholder: column.touch ? "no outcome yet" : "no outcome yet · ⌃I writes what done looks like"
                }

                // The timer's weeks and last sessions, for a project that has any.
                ProjectTime {
                    Layout.fillWidth: true
                    visible: column.openedTimes !== null
                    style: column.style
                    times: column.openedTimes
                    hue: column.timer.hue(column.opened)
                }
            }
        }

        // Ctrl+I: the outcome in a line of its own; Enter writes it, Esc keeps the old one.
        Rectangle {
            Layout.fillWidth: true
            visible: column.editingOutcome
            implicitHeight: column.style.unit * 1.9
            radius: column.style.unit * 0.4
            color: column.style.withAlpha(column.style.text, 0.06)

            TextInput {
                id: outcomeInput

                objectName: "outcomeInput"
                anchors.fill: parent
                anchors.leftMargin: column.style.unit * 0.6
                anchors.rightMargin: column.style.unit * 0.6
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: column.style.text
                selectionColor: column.style.accent
                font.family: column.style.geometric
                font.pixelSize: column.style.unit * 0.85

                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        column.project.setOutcome(column.opened, outcomeInput.text);
                        column.endOutcome();
                    } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                        column.endOutcome();
                    } else {
                        return;
                    }
                    event.accepted = true;
                }

                Text {
                    anchors.fill: parent
                    visible: outcomeInput.text === ""
                    verticalAlignment: Text.AlignVCenter
                    text: "what done looks like, in one line"
                    color: column.style.dim
                    font: outcomeInput.font
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: "outcome"
                    color: column.style.accent
                    font.family: column.style.mono
                    font.pixelSize: column.style.unit * 0.55
                }
            }
        }

        Loader {
            id: content

            Layout.fillWidth: true
            Layout.fillHeight: true
            focus: true
            active: column.open
            sourceComponent: column.showsCards ? cardsView : (column.showsReview ? reviewView : listOfView)
            onLoaded: (item as Item).forceActiveFocus()
        }
    }

    Component {
        id: cardsView

        ProjectCards {
            focus: true
            touch: column.touch
            style: column.style
            project: column.project
            deadlines: column.deadlines
            timer: column.timer
            onOpened: name => column.openProject(name)
        }
    }

    Component {
        id: reviewView

        ReviewView {
            focus: true
            style: column.style
            project: column.project
            somedaySeen: column.somedaySeen
            onStepOpened: view => {
                column.show(view);
                column.returnTo = 5;
            }
            onReviewed: column.somedaySeen = false
        }
    }

    Component {
        id: listOfView

        TodoOpen {
            id: viewList

            focus: true
            touch: column.touch
            pageKeys: false // Page Up and Page Down step the views
            style: column.style
            todos: viewTodos
            timer: column.timer
            onTold: message => column.told(message)
            onHeld: column.held(viewList)
        }
    }
}
