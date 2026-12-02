pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// Every key of the open todo column, grouped by the modifier you hold: what ? shows in place of
// the list. Its rows follow the key table in docs/design/widget.md; see "The key sheet" there.
Item {
    id: sheet

    required property Style style

    readonly property var groups: [
        {
            name: "PLAIN",
            keys: [["typing", "filter, or write a todo"], ["↑ ↓", "pick"], ["⇞ ⇟", "a page"], ["↵", "tick; on the add row, add"], ["← →", "other column (empty input)"], ["⇥", "complete +/@, else next column"], ["esc", "clear, then back"], ["?", "this sheet"]]
        },
        {
            name: "CTRL",
            keys: [["↵", "add what you typed"], ["E", "edit"], ["O", "open detail"], ["C", "copy the title"], ["⇧C", "copy the line"], ["Z", "undo a remove"], ["1 2 3", "priority A B C"], ["0", "no priority"], ["T", "plan for today"], ["⇧T", "today's plan view"], ["W", "@waiting"], ["M", "@someday"], ["S", "timer on its project"], ["⇧S", "stop the timer"], ["H", "show done"], ["L", "show later"], ["U", "wrap up the day"], ["P", "pin the panel"], ["J K", "pick"], ["← →", "fold, unfold"]]
        },
        {
            name: "ALT",
            keys: [["↑ ↓", "move up, down"], ["← →", "move out, in"]]
        },
        {
            name: "SHIFT",
            keys: [["↵", "subtask"], ["⌦", "remove"], ["⌫", "remove (empty input)"], ["⇥", "previous column"]]
        }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: sheet.style.unit

        RowLayout {
            Layout.fillWidth: true
            spacing: sheet.style.unit * 1.5

            Repeater {
                model: sheet.groups

                ColumnLayout {
                    id: group

                    required property var modelData

                    Layout.alignment: Qt.AlignTop
                    Layout.fillWidth: true
                    spacing: sheet.style.unit * 0.35

                    Text {
                        text: group.modelData.name
                        color: sheet.style.dim
                        font.family: sheet.style.mono
                        font.pixelSize: sheet.style.unit * 0.55
                        font.letterSpacing: sheet.style.unit * 0.2
                    }

                    Repeater {
                        model: group.modelData.keys

                        RowLayout {
                            id: key

                            required property var modelData

                            spacing: sheet.style.unit * 0.5

                            Text {
                                Layout.preferredWidth: sheet.style.unit * 2.6
                                text: key.modelData[0]
                                color: sheet.style.accent
                                font.family: sheet.style.mono
                                font.pixelSize: sheet.style.unit * 0.65
                            }

                            Text {
                                Layout.fillWidth: true
                                text: key.modelData[1]
                                elide: Text.ElideRight
                                color: sheet.style.text
                                font.family: sheet.style.geometric
                                font.pixelSize: sheet.style.unit * 0.7
                            }
                        }
                    }
                }
            }
        }

        // The groups stay at the top, the note at the bottom.
        Item {
            Layout.fillHeight: true
        }

        Text {
            text: "any key closes"
            color: sheet.style.dim
            font.family: sheet.style.mono
            font.pixelSize: sheet.style.unit * 0.55
        }
    }
}
