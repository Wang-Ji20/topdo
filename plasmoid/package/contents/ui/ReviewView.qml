pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.github.wangji20.topdo

// The weekly review of the open project column: four steps, each ticked by what the lists say,
// not by hand. ↑ ↓ move the highlight, Enter opens the step's list (Esc there comes back),
// Ctrl+Enter marks the review done. See "Weekly review" in docs/design/gtd.md.
FocusScope {
    id: review

    objectName: "reviewView"

    required property Style style
    required property ProjectModel project
    // Whether Someday/Maybe was opened in this review: the fourth step's tick.
    required property bool somedaySeen
    property int highlight: 0
    // The steps: what to do, whether it is done, a detail, and the view that opens.
    readonly property var steps: [
        {
            "title": "Empty the inbox",
            "done": project.inboxCount === 0,
            "detail": `${project.inboxCount} left`,
            "view": 4
        },
        {
            "title": "Every project has a next action",
            "done": project.stalled.length === 0,
            "detail": project.stalled.length === 0 ? "all moving" : `${project.stalled.length} stalled: ${project.stalled.join(", ")}`,
            "view": 0
        },
        {
            "title": "Follow up what you wait for",
            "done": project.waitingPastCount === 0,
            "detail": project.waitingPastCount > 0 ? `${project.waitingPastCount} past its date` : `${project.waitingCount} waiting`,
            "view": 2
        },
        {
            "title": "Look through Someday/Maybe",
            "done": somedaySeen,
            "detail": project.somedayCount === 1 ? "1 todo" : `${project.somedayCount} todos`,
            "view": 3
        }
    ]

    // Asks the column to show a step's list.
    signal stepOpened(int view)
    // Ctrl+Enter: the review is done.
    signal reviewed

    function sinceLabel(): string {
        const days = review.project.reviewDays;
        if (days < 0) {
            return "no review yet";
        }
        const ago = days === 0 ? "today" : days === 1 ? "yesterday" : `${days} days ago`;
        return `last: ${review.project.lastReview}, ${ago}`;
    }

    Keys.onPressed: event => {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
        if (enter && ctrl) {
            review.project.markReviewed();
            review.reviewed();
        } else if (enter) {
            review.stepOpened(review.steps[review.highlight].view);
        } else if (event.key === Qt.Key_Down || (ctrl && event.key === Qt.Key_J)) {
            review.highlight = Math.min(review.highlight + 1, review.steps.length - 1);
        } else if (event.key === Qt.Key_Up || (ctrl && event.key === Qt.Key_K)) {
            review.highlight = Math.max(review.highlight - 1, 0);
        } else {
            return; // on to the column
        }
        event.accepted = true;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: review.style.unit * 0.5

        RowLayout {
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                text: "WEEKLY REVIEW"
                color: review.style.dim
                font.family: review.style.mono
                font.pixelSize: review.style.unit * 0.6
                font.letterSpacing: review.style.unit * 0.1
            }

            Text {
                objectName: "lastReview"
                text: review.sinceLabel()
                color: review.project.reviewDays < 0 || review.project.reviewDays > 7 ? review.style.late : review.style.mid
                font.family: review.style.mono
                font.pixelSize: review.style.unit * 0.6
            }
        }

        Repeater {
            model: review.steps

            Rectangle {
                id: step

                required property int index
                required property var modelData

                objectName: "step-" + index
                Layout.fillWidth: true
                implicitHeight: row.implicitHeight + review.style.unit * 0.8
                radius: review.style.unit * 0.4
                color: index === review.highlight ? review.style.withAlpha(review.style.accent, 0.14) : "transparent"

                RowLayout {
                    id: row

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: review.style.unit * 0.5
                    anchors.rightMargin: review.style.unit * 0.5
                    spacing: review.style.unit * 0.7

                    Text {
                        text: `${step.index + 1}`
                        color: review.style.dim
                        font.family: review.style.mono
                        font.pixelSize: review.style.unit * 0.6
                    }

                    Text {
                        Layout.preferredWidth: review.style.unit * 0.9
                        horizontalAlignment: Text.AlignHCenter
                        text: step.modelData.done ? "✓" : "○"
                        color: step.modelData.done ? review.style.positive : review.style.mid
                        font.pixelSize: review.style.unit * 0.85
                    }

                    Text {
                        Layout.fillWidth: true
                        text: step.modelData.title
                        color: step.modelData.done ? review.style.mid : review.style.text
                        font.family: review.style.geometric
                        font.pixelSize: review.style.unit * 0.9
                    }

                    Text {
                        text: step.modelData.detail
                        color: step.modelData.done ? review.style.dim : review.style.soon
                        font.family: review.style.mono
                        font.pixelSize: review.style.unit * 0.6
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        review.highlight = step.index;
                        review.stepOpened(step.modelData.view);
                    }
                }
            }
        }

        Text {
            Layout.topMargin: review.style.unit * 0.6
            text: "⌃↵  mark the review done"
            color: review.style.dim
            font.family: review.style.mono
            font.pixelSize: review.style.unit * 0.6
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
