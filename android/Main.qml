pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import io.github.wangji20.topdo
import topdo.app

// The phone app, first version: set up sync once, then the open todos with an input line, synced
// like the desktop widget. Paper and ink, as the paper theme. See docs/design/phone.md.
ApplicationWindow {
    id: window

    readonly property color paper: "#f4ebcf"
    readonly property color ink: "#1c2944"
    readonly property color accent: "#2d55a6"

    visible: true
    title: "topdo"
    color: paper

    PhoneSetup {
        id: setup
    }

    Loader {
        anchors.fill: parent
        sourceComponent: setup.configured ? list : setupForm
    }

    Component {
        id: setupForm

        ColumnLayout {
            spacing: 12

            Label {
                Layout.fillWidth: true
                Layout.margins: 24
                wrapMode: Text.WordWrap
                color: window.ink
                text: "Connect topdo to your sync server. The address and token are the ones you set up with wrangler (see the user manual)."
            }

            TextField {
                id: server

                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                placeholderText: "https://topdo.<account>.workers.dev"
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
            }

            TextField {
                id: token

                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                placeholderText: "token"
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }

            Label {
                id: problem

                Layout.fillWidth: true
                Layout.leftMargin: 24
                wrapMode: Text.WordWrap
                color: "#a3372b"
            }

            Button {
                Layout.leftMargin: 24
                text: "Connect"
                onClicked: problem.text = setup.save(server.text.trim(), token.text)
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }

    Component {
        id: list

        ColumnLayout {
            spacing: 0

            TodoModel {
                id: todos
            }

            Sync {
                id: sync

                path: todos.path
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 16

                Label {
                    Layout.fillWidth: true
                    text: `${todos.openCount} open`
                    color: window.ink
                    font.pixelSize: 28
                }

                Label {
                    text: sync.state === "failed" ? "sync failed" : sync.state
                    color: sync.state === "failed" ? "#a3372b" : window.ink
                    opacity: 0.7
                }

                Button {
                    text: "Sync"
                    onClicked: sync.syncNow()
                }
            }

            TextField {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                placeholderText: "Add a todo"
                onAccepted: {
                    if (text.trim() !== "") {
                        todos.add(text.trim());
                        text = "";
                    }
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: 8
                clip: true
                model: todos

                delegate: ItemDelegate {
                    id: row

                    required property int number
                    required property string title
                    required property bool done
                    required property int depth

                    width: ListView.view.width
                    leftPadding: 16 + row.depth * 24
                    onClicked: todos.setDone(row.number, !row.done)

                    contentItem: Label {
                        text: (row.done ? "●  " : "○  ") + row.title
                        color: window.ink
                        opacity: row.done ? 0.5 : 1
                        elide: Text.ElideRight
                        font.pixelSize: 18
                    }
                }
            }
        }
    }
}
