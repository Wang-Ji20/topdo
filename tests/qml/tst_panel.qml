import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The panel's keys in the overview and with a column open; see docs/design/widget.md, "Panel".
Item {
    width: 1400
    height: 900

    DeadlineModel {
        id: deadlineModel

        path: "/nonexistent/topdo-test/ddl.txt"
    }

    TimerModel {
        id: timerModel

        path: "/nonexistent/topdo-test/time.txt"
    }

    TodoModel {
        id: todoModel

        path: "/nonexistent/topdo-test/todo.txt" // a missing file reads as an empty list
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
    }

    FakeDay {
        id: fakeDay
    }

    Panel {
        id: panel

        width: implicitWidth
        height: implicitHeight
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
        fullHeight: 800
    }

    SignalSpy {
        id: closed

        target: panel
        signalName: "closeRequested"
    }

    TestCase {
        function init() {
            panel.openColumn = -1;
            panel.focusColumn = 0;
            panel.forceActiveFocus();
            closed.clear();
        }

        // Open, a column takes the whole panel; at rest the three share it.
        function test_anOpenColumnTakesTheWholeWidth() {
            const project = findChild(panel, "projectColumn");
            verify(project.width < panel.width / 2);
            panel.open(1);
            verify(project.width > panel.width * 0.9, `width ${project.width} of ${panel.width}`);
            panel.open(-1);
            verify(project.width < panel.width / 2);
        }

        function test_arrowsAndTabPickColumns() {
            keyClick(Qt.Key_Right);
            compare(panel.focusColumn, 1);
            keyClick(Qt.Key_Tab);
            compare(panel.focusColumn, 2);
            keyClick(Qt.Key_Right);
            compare(panel.focusColumn, 0, "wraps around");
            keyClick(Qt.Key_Left);
            compare(panel.focusColumn, 2);
            keyClick(Qt.Key_Backtab);
            compare(panel.focusColumn, 1);
            compare(panel.openColumn, -1, "picking doesn't open");
        }

        function test_enterOpensThePickedColumn() {
            keyClick(Qt.Key_Right);
            keyClick(Qt.Key_Return);
            compare(panel.openColumn, 1);
        }

        function test_numbersOpenColumns() {
            keyClick(Qt.Key_3);
            compare(panel.openColumn, 2);
            compare(panel.focusColumn, 2);
            keyClick(Qt.Key_2);
            compare(panel.openColumn, 2, "the deadline input takes digits: dates start with them");
            keyClick(Qt.Key_Escape); // clears the input
            keyClick(Qt.Key_Escape); // back to the overview
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_1);
            compare(panel.openColumn, 1, "the project column's input takes digits too");
        }

        function test_arrowsMoveTheOpenColumn() {
            keyClick(Qt.Key_1);
            keyClick(Qt.Key_Left);
            compare(panel.openColumn, 2);
            keyClick(Qt.Key_Tab);
            compare(panel.openColumn, 0);
        }

        function test_escapeStepsBack() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Escape);
            compare(panel.openColumn, -1);
            compare(closed.count, 0);
            keyClick(Qt.Key_Escape);
            compare(closed.count, 1);
        }

        function test_anOpenColumnTakesTheFullHeight() {
            verify(panel.implicitHeight < panel.fullHeight);
            keyClick(Qt.Key_1);
            tryCompare(panel, "implicitHeight", panel.fullHeight);
        }

        function test_todoOverviewShowsStatsAndDoneDots() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            const yesterday = Qt.formatDate(new Date(Date.now() - 8.64e+07), "yyyy-MM-dd");
            todoModel.path = Fixture.write(`Buy milk\nx ${today} Pay rent\nx ${yesterday} Send invoice\n`);
            const overview = findChild(panel, "todoOverview");
            verify(overview !== null);
            compare(overview.doneToday, 1);
            compare(overview.streak, 2);
            const dots = findChild(overview, "doneDots");
            verify(dots !== null);
            compare(todoModel.doneWeeks.length, 26 * 7);
            compare(todoModel.doneWeeks[dots.todayIndex], 1);
            compare(dots.todayIndex % 7, (new Date().getDay() + 6) % 7, "Monday at the top");
        }

        name: "Panel"
        when: windowShown
    }
}
