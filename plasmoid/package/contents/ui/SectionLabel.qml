import QtQuick
import QtQuick.Layouts

// A section's heading in the today column: small capitals, dim, a gap above.
Text {
    // Not "style": a Text has one, the outline of its letters.
    required property Style theme

    Layout.topMargin: theme.unit * 0.8
    color: theme.dim
    font.family: theme.mono
    font.pixelSize: theme.unit * 0.55
    font.letterSpacing: theme.unit * 0.1
}
