pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// An input line and, under it, the preview line: while a "+project" or "@context" word is typed,
// the words it completes to, which Tab writes; otherwise how Enter will read the line. See
// docs/design/completion.md. It handles Tab, Shift+Tab and Esc while suggestions show, and hands
// every other key to its column through keyPressed().
FocusScope {
    id: box

    required property Style style
    // The phone: no Tab key, so no ⇥ before the suggestions.
    property bool touch: false
    property alias text: input.text
    property alias cursorPosition: input.cursorPosition
    readonly property int length: input.length
    readonly property string selectedText: input.selectedText
    property string placeholder
    // The text field's objectName, for tests.
    property string inputName: "input"
    // The input box: the todo column's is larger and darker than the deadlines'.
    property real boxRadius: style.unit * 0.55
    property real boxAlpha: 0.22
    property real fontSize: style.unit * 0.95
    property real inset: style.unit * 0.8 // left and right of the text
    property real padding: style.unit * 1.2 // above and below the text, together
    property color boxBorder: style.withAlpha(style.text, 0.08)
    // A mark before the text, such as the todo column's circle or square; nothing by default.
    property Component mark: null
    // A label after the text, such as "EDITING 3"; empty for none.
    property string label

    // What the column fills in: the words `word` completes to, and the preview of the text.
    property list<string> suggestions
    property string previewTitle
    property list<string> previewParts // small, after the title: the group, the dates
    property list<string> previewWarnings // in the late colour: "due:frii is not a date"

    // The "+project" or "@context" word the cursor stands at the end of, or empty.
    readonly property int wordStart: input.text.lastIndexOf(" ", input.cursorPosition - 1) + 1
    readonly property string word: {
        const word = input.text.slice(box.wordStart, input.cursorPosition);
        const atEnd = input.cursorPosition === input.length || input.text[input.cursorPosition] === " ";
        return atEnd && (word.startsWith("+") || word.startsWith("@")) ? word : "";
    }
    // Esc hides the suggestions until the next word: the start of the word they were hidden for.
    property int dismissedAt: -1
    // A completion Tab has written: where it starts, the list it steps through, and the index of
    // the suggestion in the text. Any key but Tab and Shift+Tab ends it.
    property var cycle: null
    readonly property list<string> shown: cycle !== null ? cycle.list : word !== "" && wordStart !== dismissedAt ? suggestions : []
    // The suggestion in the accent colour: the first before Tab, then the one in the text.
    readonly property int highlight: cycle !== null ? cycle.index : 0
    readonly property bool reads: previewTitle !== "" || previewParts.length > 0 || previewWarnings.length > 0

    signal keyPressed(KeyEvent event)

    function clear() {
        input.clear();
    }

    function focusInput() {
        input.forceActiveFocus();
    }

    // On the phone: closes the soft keyboard.
    function releaseFocus() {
        input.focus = false;
    }

    // Writes suggestion `index` of `list` in place of the word from `start`, `replaced` characters
    // long, with a space after it, and puts the cursor after the space.
    function write(list: list<string>, index: int, start: int, replaced: int) {
        // A copy, taken first: `list` may be `shown`, which changes with the text.
        const suggestions = [...list];
        const suggestion = suggestions[index];
        const after = input.text.slice(start + replaced);
        const space = after.startsWith(" ") ? "" : " ";
        input.text = input.text.slice(0, start) + suggestion + space + after;
        input.cursorPosition = start + suggestion.length + 1;
        box.cycle = {
            start: start,
            list: suggestions,
            index: index
        };
    }

    // Tab, Shift+Tab or a click: writes a suggestion of what shows.
    function take(index: int) {
        if (box.cycle !== null) {
            box.write(box.cycle.list, index, box.cycle.start, box.cycle.list[box.cycle.index].length);
        } else {
            box.write(box.shown, index, box.wordStart, box.word.length);
        }
    }

    function step(by: int) {
        const count = box.shown.length;
        const from = box.cycle !== null ? box.cycle.index : by > 0 ? -1 : 0;
        box.take((from + by + count) % count);
    }

    // The keys of completion: Tab and Shift+Tab step through the suggestions, Esc hides them.
    function completionKey(event: KeyEvent): bool {
        if (box.shown.length === 0) {
            return false;
        }
        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
            const back = event.key === Qt.Key_Backtab || (event.modifiers & Qt.ShiftModifier) !== 0;
            box.step(back ? -1 : 1);
            return true;
        }
        if (event.key === Qt.Key_Escape) {
            box.dismissedAt = box.cycle !== null ? box.cycle.start : box.wordStart;
            box.cycle = null;
            return true;
        }
        return false;
    }

    onWordChanged: {
        if (box.word === "") {
            box.dismissedAt = -1;
        }
    }

    implicitHeight: layout.implicitHeight

    ColumnLayout {
        id: layout

        anchors.left: parent.left
        anchors.right: parent.right
        spacing: box.style.unit * 0.3

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: prompt.implicitHeight + box.padding
            radius: box.boxRadius
            color: box.style.withAlpha("black", box.boxAlpha)
            border.color: box.boxBorder

            RowLayout {
                id: prompt

                anchors.fill: parent
                anchors.leftMargin: box.inset
                anchors.rightMargin: box.inset
                spacing: box.style.unit * 0.65

                Loader {
                    active: box.mark !== null
                    visible: active
                    sourceComponent: box.mark
                }

                TextInput {
                    id: input

                    objectName: box.inputName

                    Layout.fillWidth: true
                    focus: !box.touch // on the phone, a tap opens the keyboard
                    clip: true
                    color: box.style.text
                    selectionColor: box.style.accent
                    font.family: box.style.geometric
                    font.pixelSize: box.fontSize

                    Keys.onPressed: event => {
                        if (box.completionKey(event)) {
                            event.accepted = true;
                            return;
                        }
                        // Shift alone, on its way to Shift+Tab, keeps a completion going.
                        const modifier = [Qt.Key_Shift, Qt.Key_Control, Qt.Key_Alt, Qt.Key_Meta].includes(event.key);
                        if (!modifier) {
                            box.cycle = null;
                        }
                        box.keyPressed(event);
                    }

                    Text {
                        anchors.fill: parent
                        visible: input.text === ""
                        text: box.placeholder
                        color: box.style.dim
                        font: input.font
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Text {
                    objectName: "inputMode"

                    visible: box.label !== ""
                    text: box.label
                    color: box.style.dim
                    font.family: box.style.mono
                    font.pixelSize: box.style.unit * 0.55
                    font.letterSpacing: box.style.unit * 0.08
                }
            }
        }

        // The preview line: the suggestions, or how Enter will read the line. There only while it
        // shows something.
        Item {
            id: previewLine

            objectName: "previewLine"

            Layout.fillWidth: true
            Layout.leftMargin: box.inset
            visible: box.shown.length > 0 || box.reads
            implicitHeight: box.shown.length > 0 ? suggestionRow.implicitHeight : preview.implicitHeight

            Row {
                id: suggestionRow

                objectName: "suggestions"

                visible: box.shown.length > 0
                width: previewLine.width - more.implicitWidth
                clip: true
                spacing: box.style.unit * 0.7

                Text {
                    visible: !box.touch
                    text: "⇥"
                    color: box.style.dim
                    font.family: box.style.mono
                    font.pixelSize: box.style.unit * 0.6
                }

                Repeater {
                    model: box.shown

                    Text {
                        id: suggestion

                        required property string modelData
                        required property int index

                        text: modelData
                        color: index === box.highlight ? box.style.accent : box.style.dim
                        font.family: box.style.mono
                        font.pixelSize: box.style.unit * 0.6

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                box.take(suggestion.index);
                                input.forceActiveFocus();
                            }
                        }
                    }
                }
            }

            // More suggestions than fit.
            Text {
                id: more

                anchors.right: parent.right
                visible: suggestionRow.visible && suggestionRow.implicitWidth > suggestionRow.width
                text: "…"
                color: box.style.dim
                font.family: box.style.mono
                font.pixelSize: box.style.unit * 0.6
            }

            Text {
                id: preview

                objectName: "preview"

                width: parent.width
                visible: box.shown.length === 0 && box.reads
                elide: Text.ElideRight
                textFormat: Text.StyledText
                text: {
                    const escaped = s => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
                    const parts = [escaped(box.previewTitle)];
                    if (box.previewParts.length > 0) {
                        parts.push(`<font color="${box.style.dim}">${escaped(box.previewParts.join(" · "))}</font>`);
                    }
                    for (const warning of box.previewWarnings) {
                        parts.push(`<font color="${box.style.late}">${escaped(warning)}</font>`);
                    }
                    return parts.join("&nbsp;&nbsp;&nbsp;");
                }
                color: box.style.mid
                font.family: box.style.mono
                font.pixelSize: box.style.unit * 0.6
            }
        }
    }
}
