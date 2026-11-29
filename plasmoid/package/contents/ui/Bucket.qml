import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

// A bucket that wrap-up sorts pieces into: a tapered pail with a handle, filled with its colour
// to `fill`, the share of the day sorted into it. Its key sits on the rim, its name and time
// below. See docs/design/wrapup.md, "① Sort".
Item {
    id: bucket

    required property Style style
    required property string name
    required property string key
    required property real hue
    required property real fill
    required property int minutes
    // Whether a dragged piece is over it.
    property bool open: false
    readonly property color colour: style.projectColour(hue)
    // The pail: its rim at `rim`, its sides narrowing by `taper` on each side to the bottom.
    readonly property real pailWidth: style.unit * 3.0
    readonly property real pailHeight: style.unit * 4.0
    readonly property real rim: style.unit * 1.3
    readonly property real taper: pailWidth * 0.15
    readonly property real lip: style.unit * 0.15
    readonly property color line: open ? colour : style.withAlpha(style.text, 0.5)
    // The fill as drawn: it follows `fill` slowly, as water settles.
    property real shownFill: Math.max(0, Math.min(fill, 1))
    readonly property real level: pailHeight - (pailHeight - rim) * shownFill
    readonly property real hoop: pailHeight - (pailHeight - rim) / 3

    // Where a side of the pail is at a height: the sides run straight from the rim to the bottom.
    function sideAt(y: real): real {
        return bucket.taper * (y - bucket.rim) / (bucket.pailHeight - bucket.rim);
    }

    implicitWidth: Math.max(pailWidth, label.implicitWidth)
    implicitHeight: pailHeight + label.implicitHeight + style.unit * 0.3

    Shape {
        id: pail

        x: (bucket.width - bucket.pailWidth) / 2
        width: bucket.pailWidth
        height: bucket.pailHeight
        preferredRendererType: Shape.CurveRenderer

        // What is in it, up to its level.
        ShapePath {
            strokeColor: "transparent"
            fillColor: bucket.style.withAlpha(bucket.colour, 0.75)
            startX: bucket.sideAt(bucket.level)
            startY: bucket.level

            PathLine {
                x: bucket.pailWidth - bucket.sideAt(bucket.level)
                y: bucket.level
            }

            PathLine {
                x: bucket.pailWidth - bucket.taper
                y: bucket.pailHeight
            }

            PathLine {
                x: bucket.taper
                y: bucket.pailHeight
            }
        }

        // The pail itself.
        ShapePath {
            strokeColor: bucket.line
            strokeWidth: bucket.open ? 2 : 1.2
            fillColor: bucket.style.withAlpha(bucket.colour, bucket.open ? 0.16 : 0.06)
            joinStyle: ShapePath.RoundJoin
            startX: 0
            startY: bucket.rim

            PathLine {
                x: bucket.pailWidth
                y: bucket.rim
            }

            PathLine {
                x: bucket.pailWidth - bucket.taper
                y: bucket.pailHeight
            }

            PathLine {
                x: bucket.taper
                y: bucket.pailHeight
            }

            PathLine {
                x: 0
                y: bucket.rim
            }
        }

        // A hoop around the pail, a third of the way up.
        ShapePath {
            strokeColor: bucket.style.withAlpha(bucket.line, 0.35)
            strokeWidth: 1
            fillColor: "transparent"
            startX: bucket.sideAt(bucket.hoop)
            startY: bucket.hoop

            PathLine {
                x: bucket.pailWidth - bucket.sideAt(bucket.hoop)
                y: bucket.hoop
            }
        }

        // The rim's lip, a little wider than the pail.
        ShapePath {
            strokeColor: bucket.line
            strokeWidth: bucket.lip * 2
            capStyle: ShapePath.RoundCap
            fillColor: "transparent"
            startX: -bucket.lip
            startY: bucket.rim

            PathLine {
                x: bucket.pailWidth + bucket.lip
                y: bucket.rim
            }
        }

        // The handle, from ear to ear over the rim.
        ShapePath {
            strokeColor: bucket.style.withAlpha(bucket.line, 0.8)
            strokeWidth: 1.5
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: bucket.pailWidth / 2
                centerY: bucket.rim + bucket.lip * 3
                radiusX: bucket.pailWidth / 2 - bucket.lip
                radiusY: bucket.rim * 0.9
                startAngle: 180
                sweepAngle: 180
            }
        }
    }

    // The key, under the handle's arch.
    Text {
        x: pail.x
        y: bucket.rim * 0.35
        width: bucket.pailWidth
        horizontalAlignment: Text.AlignHCenter
        text: bucket.key
        color: bucket.open ? bucket.colour : bucket.style.mid
        font.family: bucket.style.mono
        font.pixelSize: bucket.style.unit * 0.6
        font.bold: true
    }

    Column {
        id: label

        anchors.top: pail.bottom
        anchors.topMargin: bucket.style.unit * 0.3
        anchors.horizontalCenter: parent.horizontalCenter

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: bucket.name
            color: bucket.style.text
            font.family: bucket.style.geometric
            font.pixelSize: bucket.style.unit * 0.65
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: bucket.minutes > 0 ? bucket.style.duration(bucket.minutes * 60) : "—"
            color: bucket.style.dim
            font.family: bucket.style.mono
            font.pixelSize: bucket.style.unit * 0.55
        }
    }

    Behavior on shownFill {
        NumberAnimation {
            duration: Kirigami.Units.veryLongDuration
            easing.type: Easing.OutCubic
        }
    }
}
