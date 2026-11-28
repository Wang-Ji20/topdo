import QtQuick
import QtQuick.Window
import io.github.wangji20.topdo
import "package/contents/ui"

// Shows the panel in a plain window, without Plasma, on the todo file given as the last argument;
// --open=N opens column N (0, 1 or 2) at start:
//   QML_IMPORT_PATH=build/dev/qml /usr/lib64/qt6/bin/qml plasmoid/preview.qml -- [--open=0] todo.txt
// There is no blur here; the background shapes only show that the glass is translucent.
Window {
    width: panel.implicitWidth + 80
    height: panel.height + 80
    visible: true
    color: "#15161a"
    title: "topdo preview"

    Rectangle {
        x: 60
        y: 120
        width: 360
        height: 360
        radius: 180
        color: "#3b4252"
    }

    Rectangle {
        x: parent.width - 420
        y: 30
        width: 300
        height: 300
        rotation: 12
        color: "#2e3440"
    }

    TimerModel {
        id: timerModel

        path: todoModel.path.replace(/[^/]*$/, "time.txt")
    }

    TodoModel {
        id: todoModel

        path: Qt.application.arguments[Qt.application.arguments.length - 1]
    }

    // ddl.txt beside the todo file given.
    DeadlineModel {
        id: deadlineModel

        path: todoModel.path.replace(/[^/]*$/, "ddl.txt")
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
    }

    // A day without a calendar: what TodayModel offers, as plain values.
    QtObject {
        id: fakeDay

        property var events: []
        property date now: new Date()
        property int next: -1
        property string countdown: ""
        property bool tracked: false
        property var activity: []
        property var apps: []
        property real activeSeconds: 0
    }

    Panel {
        id: panel

        x: 40
        y: 40
        width: implicitWidth
        height: implicitHeight
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
        fullHeight: 640
        onCloseRequested: Qt.quit()
        Component.onCompleted: {
            const open = Qt.application.arguments.find(argument => {
                return argument.startsWith("--open=");
            });
            if (open)
                panel.open(Number(open.slice("--open=".length)));
        }
    }
}
