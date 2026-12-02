import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The project column as the phone shows it: touch: true, as narrow as a phone, a plain Style.
// See docs/design/phone.md, "Touch".
Item {
    id: root

    width: 400
    height: 800

    Style {
        id: style

        theme: "paper"
        unit: 18
    }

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

        path: "/nonexistent/topdo-test/todo.txt"
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
        deadlines: deadlineModel
        outcomesPath: "/nonexistent/topdo-test/projects.txt"
    }

    ProjectColumn {
        id: column

        anchors.fill: parent
        touch: true
        active: true
        open: true
        style: style
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
    }

    TestCase {
        when: windowShown

        function init() {
            todoModel.path = Fixture.write("Read the two papers on world models before the group meeting +ActionWorldModel\nWrite the rebuttal +Research\n");
            deadlineModel.path = Fixture.write("");
            projectModel.reviewPath = Fixture.write("");
            projectModel.outcomesPath = Fixture.write("+Research The CVPR paper accepted, with every reviewer's point answered\n");
            timerModel.path = Fixture.write("");
            column.opened = "";
            column.show(0);
            waitForRendering(column);
        }

        // Whether `item` ends within the column's width.
        function fits(item: Item): bool {
            return item.mapToItem(column, item.width, 0).x <= column.width + 1;
        }

        function test_viewTabsWrapOnANarrowScreen() {
            const tabs = findChild(column, "viewTabs");
            for (let i = 0; i < tabs.children.length; ++i) {
                const tab = tabs.children[i];
                if (tab.visible && tab.width > 0)
                    verify(fits(tab), `${tab.text} runs off the screen`);
            }
        }

        function test_cardsFitTheScreen() {
            const card = findChild(column, "card-Research");
            verify(card !== null);
            verify(fits(card));
        }

        function test_hintsSpeakOfTaps() {
            const placeholder = findChild(column, "cardsPlaceholder");
            verify(!placeholder.text.includes("↵"), placeholder.text);
            column.openProject("Research");
            waitForRendering(column);
            const outcome = findChild(findChild(column, "projectHead"), "outcome");
            verify(!outcome.text.includes("⌃"), outcome.text);
        }
    }
}
