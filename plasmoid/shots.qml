import QtQuick
import QtQuick.Window
import io.github.wangji20.topdo
import "package/contents/ui"
import "../tests/qml"

// Saves a PNG of the panel in each of its main states, to compare a change before and after.
// Run it through plasmoid/shots.sh, which writes the example files it reads.
Window {
    id: win

    // The folder with todo.txt, ddl.txt and time.txt; the pictures go into its shots/ folder.
    readonly property string dir: Qt.application.arguments[Qt.application.arguments.length - 1]
    // Each state: its file name, and what puts the panel in it.
    readonly property var states: [["01-overview", () => {}], ["02-todo", () => panel.open(0)], ["03-todo-typing", () => input().text = "cvpr +Aid"], ["04-todo-done", () => {
                input().text = "";
                todoModel.showDone = true;
            }], ["05-key-sheet", () => {
                todoModel.showDone = false;
                todo().keysShown = true;
            }], ["06-detail", () => {
                todo().keysShown = false;
                todo().highlight = 3;
                todo().openDetail();
            }], ["07-edit", () => {
                todo().closeDetail();
                todo().highlight = 3;
                todo().startEditing();
            }], ["08-today-view", () => {
                todo().stopEditing(false);
                todo().setTodayView(true);
            }], ["09-project", () => {
                todo().setTodayView(false);
                panel.open(1);
            }], ["10-project-open", () => find(panel, "projectColumn").openProject("AidWalk")], ["11-today", () => panel.open(2)]]
    property int next: 0
    property string pending: ""

    function find(item: Item, name: string): var {
        if (item.objectName === name) {
            return item;
        }
        for (const child of item.children) {
            const found = find(child, name);
            if (found) {
                return found;
            }
        }
        return null;
    }

    function todo(): var {
        return find(panel, "todoOpen");
    }

    function input(): var {
        return find(panel, "input");
    }

    width: panel.width + 40
    height: panel.height + 40
    visible: true
    color: "#2b2f38"

    TimerModel {
        id: timerModel

        path: win.dir + "/time.txt"
    }

    TodoModel {
        id: todoModel

        path: win.dir + "/todo.txt"
        foldsPath: win.dir + "/folds"
    }

    DeadlineModel {
        id: deadlineModel

        path: win.dir + "/ddl.txt"
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
        deadlines: deadlineModel
    }

    FakeDay {
        id: fakeDay
    }

    Panel {
        id: panel

        x: 20
        y: 20
        width: implicitWidth
        height: implicitHeight
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
        fullHeight: 760
    }

    // One step per tick: a state, then its picture once the animations have settled.
    Timer {
        interval: 600
        running: true
        repeat: true
        onTriggered: {
            if (win.pending !== "") {
                const name = win.pending;
                panel.grabToImage(result => result.saveToFile(`${win.dir}/shots/${name}.png`));
                win.pending = "";
            } else if (win.next < win.states.length) {
                win.states[win.next][1]();
                win.pending = win.states[win.next][0];
                win.next += 1;
            } else {
                Qt.quit();
            }
        }
    }
}
