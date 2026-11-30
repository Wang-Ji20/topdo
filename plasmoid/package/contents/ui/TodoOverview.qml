pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The todo column at rest: the number of open todos large beside a 14-day completion trend
// sparkline; then recent completion stats (today, this week, streak); then the 26-week done-dot
// matrix. Nothing here is editable. See docs/design/widget.md.
ColumnLayout {
    id: overview

    objectName: "todoOverview"

    required property Style style
    required property TodoModel todos
    property bool active: false

    // Today in the done dots, whose days after today come last, as -1.
    readonly property int todayIndex: todos.doneWeeks.length - 1 - todos.doneWeeks.filter(count => count < 0).length
    readonly property int doneToday: todayIndex >= 0 && todayIndex < todos.doneWeeks.length ? Math.max(0, todos.doneWeeks[todayIndex]) : 0
    // Daily completed counts for the last 14 days (oldest first), for the trend sparkline.
    readonly property var recentDays: {
        const weeks = overview.todos.doneWeeks;
        const points = [];
        const start = Math.max(0, overview.todayIndex - 13);
        for (let i = start; i <= overview.todayIndex && i < weeks.length; ++i) {
            points.push(Math.max(0, weeks[i]));
        }
        return points;
    }
    readonly property int doneThisWeek: {
        const weeks = overview.todos.doneWeeks;
        if (overview.todayIndex < 0) {
            return 0;
        }
        const monday = Math.floor(overview.todayIndex / 7) * 7;
        let sum = 0;
        for (let i = monday; i <= overview.todayIndex; ++i) {
            if (weeks[i] > 0) {
                sum += weeks[i];
            }
        }
        return sum;
    }
    // Consecutive days with at least one done todo, ending today (or yesterday before today's first).
    readonly property int streak: {
        const weeks = overview.todos.doneWeeks;
        let end = overview.todayIndex;
        if (end >= 0 && weeks[end] === 0) {
            --end;
        }
        let days = 0;
        for (let i = end; i >= 0 && weeks[i] > 0; --i) {
            ++days;
        }
        return days;
    }

    spacing: style.unit * 0.85

    ColumnLabel {
        Layout.fillWidth: true
        style: overview.style
        number: 1
        name: "Todo"
        active: overview.active
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: overview.style.unit

        Text {
            text: overview.todos.openCount
            color: overview.style.text
            font.family: overview.style.geometric
            font.weight: Font.Light
            font.pixelSize: overview.style.unit * 4.2
        }

        // 14-day completion trend sparkline beside the open count.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: overview.style.unit * 0.15

            Canvas {
                id: sparkline

                readonly property var points: overview.recentDays
                readonly property color lineColour: overview.style.positive
                readonly property color dotColour: overview.style.accent
                readonly property color baseColour: overview.style.hair

                objectName: "trendSparkline"
                Layout.fillWidth: true
                implicitHeight: overview.style.unit * 2.5
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPointsChanged: requestPaint()
                onLineColourChanged: requestPaint()
                onDotColourChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const pts = sparkline.points;
                    if (!pts || pts.length < 2 || width <= 4 || height <= 4) {
                        return;
                    }
                    const padX = 3;
                    const padTop = 4;
                    const padBottom = 4;
                    const plotW = width - padX * 2;
                    const plotH = height - padTop - padBottom;
                    const maxVal = Math.max(1, ...pts);

                    // Baseline.
                    ctx.strokeStyle = sparkline.baseColour;
                    ctx.lineWidth = 1;
                    ctx.beginPath();
                    ctx.moveTo(padX, height - padBottom);
                    ctx.lineTo(width - padX, height - padBottom);
                    ctx.stroke();

                    const xOf = idx => padX + (idx / (pts.length - 1)) * plotW;
                    const yOf = val => padTop + (1 - val / maxVal) * plotH;

                    // Soft area fill under the trend line.
                    const fill = ctx.createLinearGradient(0, padTop, 0, height - padBottom);
                    fill.addColorStop(0, overview.style.withAlpha(sparkline.lineColour, 0.24));
                    fill.addColorStop(1, overview.style.withAlpha(sparkline.lineColour, 0.0));
                    ctx.fillStyle = fill;
                    ctx.beginPath();
                    ctx.moveTo(xOf(0), height - padBottom);
                    for (let i = 0; i < pts.length; ++i) {
                        ctx.lineTo(xOf(i), yOf(pts[i]));
                    }
                    ctx.lineTo(xOf(pts.length - 1), height - padBottom);
                    ctx.closePath();
                    ctx.fill();

                    // Trend polyline.
                    ctx.strokeStyle = sparkline.lineColour;
                    ctx.lineWidth = 1.6;
                    ctx.lineJoin = "round";
                    ctx.lineCap = "round";
                    ctx.beginPath();
                    for (let i = 0; i < pts.length; ++i) {
                        if (i === 0) {
                            ctx.moveTo(xOf(i), yOf(pts[i]));
                        } else {
                            ctx.lineTo(xOf(i), yOf(pts[i]));
                        }
                    }
                    ctx.stroke();

                    // Today's point at the right end.
                    const last = pts.length - 1;
                    ctx.fillStyle = sparkline.dotColour;
                    ctx.beginPath();
                    ctx.arc(xOf(last), yOf(pts[last]), 2.6, 0, Math.PI * 2);
                    ctx.fill();
                }
            }

            Text {
                Layout.alignment: Qt.AlignRight
                text: "14D TREND"
                color: overview.style.dim
                font.family: overview.style.mono
                font.pixelSize: overview.style.unit * 0.46
                font.letterSpacing: overview.style.unit * 0.08
            }
        }
    }

    Text {
        Layout.topMargin: -overview.style.unit * 0.55
        textFormat: Text.StyledText
        text: {
            const late = overview.todos.lateCount > 0 ? ` · <font color="${overview.style.late}">${overview.todos.lateCount} late</font>` : "";
            return `open${late}`;
        }
        color: overview.style.mid
        font.family: overview.style.mono
        font.pixelSize: overview.style.unit * 0.62
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: overview.style.hair
    }

    // Recent completion stats: today, this week, and the active streak.
    RowLayout {
        objectName: "todoStats"
        Layout.fillWidth: true
        spacing: overview.style.unit * 0.6

        Repeater {
            model: [
                {
                    "label": "TODAY",
                    "value": String(overview.doneToday),
                    "active": overview.doneToday > 0
                },
                {
                    "label": "WEEK",
                    "value": String(overview.doneThisWeek),
                    "active": overview.doneThisWeek > 0
                },
                {
                    "label": "STREAK",
                    "value": `${overview.streak}d`,
                    "active": overview.streak > 0
                }
            ]

            ColumnLayout {
                required property var modelData

                Layout.fillWidth: true
                Layout.preferredWidth: 1
                spacing: overview.style.unit * 0.1

                Text {
                    text: parent.modelData.label
                    color: overview.style.dim
                    font.family: overview.style.mono
                    font.pixelSize: overview.style.unit * 0.52
                    font.letterSpacing: overview.style.unit * 0.08
                }

                Text {
                    text: parent.modelData.value
                    color: parent.modelData.active ? overview.style.text : overview.style.dim
                    font.family: overview.style.geometric
                    font.weight: Font.Light
                    font.pixelSize: overview.style.unit * 1.45
                }
            }
        }
    }

    Item {
        Layout.fillHeight: true
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: overview.style.unit * 0.35

        Text {
            text: "DONE · 26 WEEKS"
            color: overview.style.dim
            font.family: overview.style.mono
            font.pixelSize: overview.style.unit * 0.52
            font.letterSpacing: overview.style.unit * 0.1
        }

        // The done dots: one column per week, Monday at the top, today ringed.
        Grid {
            id: dots

            readonly property real cell: Math.min(overview.style.unit * 0.72, Math.max(1, overview.width / 26))
            readonly property int todayIndex: overview.todayIndex

            // The shade of a day with `count` done todos: 1, 2–3, 4–5, 6 or more.
            function alphaOf(count: int): real {
                return count >= 6 ? 1 : count >= 4 ? 0.75 : count >= 2 ? 0.55 : 0.35;
            }

            objectName: "doneDots"
            rows: 7
            flow: Grid.TopToBottom

            Repeater {
                model: overview.todos.doneWeeks

                Item {
                    id: dot

                    required property int index
                    required property int modelData

                    width: dots.cell
                    height: dots.cell

                    Rectangle {
                        anchors.centerIn: parent
                        visible: dot.modelData >= 0
                        width: dots.cell * 0.72
                        height: width
                        radius: width / 2
                        color: dot.modelData > 0 ? overview.style.withAlpha(overview.style.positive, dots.alphaOf(dot.modelData)) : overview.style.hair
                        border.width: dot.index === dots.todayIndex ? 1.5 : 0
                        border.color: overview.style.accent
                    }
                }
            }
        }
    }
}
