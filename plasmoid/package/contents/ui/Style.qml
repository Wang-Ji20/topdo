import QtQuick
import io.github.wangji20.topdo

// Colours, typefaces and sizes of the panel: the platform theme's, or paper and ink. See
// docs/design/widget.md, "Look" and "Themes". It needs neither Plasma nor Kirigami, so the phone
// app uses it too (docs/design/phone.md); PlasmaStyle fills in the platform values from Plasma.
// The web page copies the paper theme into web/src/index.css; change both together.
QtObject {
    id: style

    // "plasma" (the platform theme) or "paper", from topdo.conf; tests set it.
    property string theme: Config.theme
    readonly property bool paper: theme === "paper"
    // The platform theme's colours, used when the theme isn't paper. They default to paper and ink.
    property color platformText: "#1c2944"
    property color platformAccent: "#2d55a6"
    property color platformLate: "#a3372b"
    property color platformSoon: "#9c6b14"
    property color platformPositive: "#3b6e2e"
    property color platformBackground: paperColour
    // The grid unit, in pixels: the platform's, so sizes follow the display scale.
    required property real unit
    // Paper and ink have no equivalent in a platform theme, so the paper theme fixes its colours.
    readonly property color paperColour: "#f4ebcf"
    readonly property color text: paper ? "#1c2944" : platformText
    readonly property color mid: withAlpha(text, 0.8)
    readonly property color dim: withAlpha(text, 0.6)
    readonly property color hair: withAlpha(text, 0.14)
    readonly property color accent: paper ? "#2d55a6" : platformAccent
    readonly property color late: paper ? "#a3372b" : platformLate
    readonly property color soon: paper ? "#9c6b14" : platformSoon
    readonly property color positive: paper ? "#3b6e2e" : platformPositive
    // Graphite glass: the theme's background, a little lighter, mostly opaque. Paper is opaque.
    readonly property color glass: paper ? paperColour : withAlpha(Qt.lighter(platformBackground, 1.3), 0.88)
    readonly property string geometric: "Poppins"
    readonly property string mono: "JetBrains Mono"
    readonly property real radius: unit

    // The colour of the app at place `index` in the day (TodayModel's colour), or a grey for -1.
    // Hues step from the accent's by the golden angle, so neighbours differ most; saturation and
    // lightness are the accent's, kept readable, so the colours belong to the theme.
    function appColour(index: int): color {
        if (index < 0) {
            return withAlpha(text, 0.3);
        }
        const hue = (accent.hslHue + (index + 1) * 0.381966) % 1;
        const saturation = Math.max(0.45, Math.min(0.75, accent.hslSaturation));
        const lightness = Math.max(0.4, Math.min(0.6, accent.hslLightness));
        return Qt.hsla(hue, saturation, lightness, 1);
    }

    // A project's colour from its hue (TimerModel.hue()): the same on every day and device, with
    // the accent's saturation and lightness as the app colours have. See docs/design/timer.md.
    function projectColour(hue: real): color {
        const saturation = Math.max(0.45, Math.min(0.75, accent.hslSaturation));
        const lightness = Math.max(0.4, Math.min(0.6, accent.hslLightness));
        return Qt.hsla(hue, saturation, lightness, 1);
    }

    // "1:24": a running timer on the badge and the cards.
    function clock(minutes: int): string {
        return `${Math.floor(minutes / 60)}:${String(minutes % 60).padStart(2, "0")}`;
    }

    // "3 h 02", "18 min".
    function duration(seconds: real): string {
        const minutes = Math.round(seconds / 60);
        if (minutes < 60) {
            return `${minutes} min`;
        }
        return `${Math.floor(minutes / 60)} h ${String(minutes % 60).padStart(2, "0")}`;
    }

    function withAlpha(colour: color, alpha: real): color {
        return Qt.rgba(colour.r, colour.g, colour.b, alpha);
    }

    // The days left until a deadline, as the today column shows them: "13 days", "tomorrow",
    // "today", "2 days late"; within a week in the soon colour, from the day on in the late one.
    // A deadline that no longer counts down is plain. See docs/design/deadlines.md.
    function deadlineLabel(days: var, upcoming: bool): var {
        if (days === undefined || days === null) {
            return {
                text: "",
                colour: style.dim
            };
        }
        const text = days < 0 ? `${-days} days late` : days === 0 ? "today" : days === 1 ? "tomorrow" : `${days} days`;
        if (!upcoming) {
            return {
                text: text,
                colour: style.dim
            };
        }
        return {
            text: text,
            colour: days <= 0 ? style.late : days <= 7 ? style.soon : style.mid
        };
    }

    // A due date as the panel shows it: "yesterday", "today", "Saturday", "3 Dec", with its colour.
    function dueLabel(due: date): var {
        if (!due || isNaN(due.getTime())) {
            return {
                text: "",
                colour: style.dim
            };
        }
        const today = new Date();
        today.setHours(0, 0, 0, 0);
        const day = new Date(due);
        day.setHours(0, 0, 0, 0);
        const days = Math.round((day - today) / 86400000);
        if (days < -1) {
            return {
                text: `${-days} days late`,
                colour: style.late
            };
        }
        if (days === -1) {
            return {
                text: "yesterday",
                colour: style.late
            };
        }
        if (days === 0) {
            return {
                text: "today",
                colour: style.soon
            };
        }
        if (days === 1) {
            return {
                text: "tomorrow",
                colour: style.soon
            };
        }
        if (days < 7) {
            return {
                text: Qt.locale().dayName(day.getDay()),
                colour: style.mid
            };
        }
        return {
            text: day.toLocaleDateString(Qt.locale(), "d MMM"),
            colour: style.mid
        };
    }
}
