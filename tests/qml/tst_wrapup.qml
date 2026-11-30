import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The evening wrap-up, driven with keys through the whole panel, on real files.
// See docs/design/wrapup.md.
Item {
    id: root

    readonly property date evening: new Date(2026, 10, 28, 23, 0)

    function folderOf(path: string): string {
        return path.substring(0, path.lastIndexOf("/"));
    }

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

        path: "/nonexistent/topdo-test/todo.txt"
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
        deadlines: deadlineModel
        outcomesPath: "/nonexistent/topdo-test/projects.txt"
    }

    WrapUpModel {
        id: wrapUpModel

        configFile: "/nonexistent/topdo-test/topdo.conf"
        timePath: "/nonexistent/topdo-test/time.txt"
        blocks: fakeDay.activity
        projects: projectModel.cards.map(card => {
            return card.name;
        })
    }

    FakeDay {
        id: fakeDay

        now: root.evening
        activity: [
            {
                "app": "Edge",
                "title": "CVPR2027_AidWalk",
                "start": new Date(2026, 10, 28, 9, 0),
                "end": new Date(2026, 10, 28, 11, 0)
            },
            {
                "app": "Okular",
                "title": "paper.pdf",
                "start": new Date(2026, 10, 28, 12, 0),
                "end": new Date(2026, 10, 28, 12, 30)
            }
        ]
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
        wrapUp: wrapUpModel
        fullHeight: 800
    }

    TestCase {
        function init() {
            todoModel.path = Fixture.write("Paper +AidWalk\nRelease +topdo\n");
            const time = Fixture.write("");
            wrapUpModel.timePath = time;
            timerModel.path = time;
            wrapUpModel.wrappedPath = Fixture.write("");
            wrapUpModel.journalDir = root.folderOf(time) + "/journal";
            wrapUpModel.now = root.evening;
            fakeDay.showToday();
            panel.open(-1);
            panel.forceActiveFocus();
        }

        function wrapUp(): Item {
            return findChild(panel, "wrapUp");
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        function test_ctrlUOpensOnTheWrapUpDay() {
            wrapUpModel.now = new Date(2026, 10, 29, 1, 0);
            fakeDay.now = new Date(2026, 10, 29, 1, 0);
            fakeDay.showToday();
            keyClick(Qt.Key_U, Qt.ControlModifier);
            verify(panel.wrappingUp);
            compare(wrapUpModel.shown, "2026-11-28", "after midnight, the evening before");
            compare(fakeDay.shownKey, "2026-11-28", "the today column shows it too");
            fakeDay.now = root.evening;
            keyClick(Qt.Key_Escape);
            verify(!panel.wrappingUp);
        }

        function test_sortsWithTheTraysKeys() {
            keyClick(Qt.Key_U, Qt.ControlModifier);
            verify(wrapUp() !== null);
            compare(wrapUpModel.pieces.length, 5, "away 8-9, 9-11, away to 12, 12-12:30, away to 23");
            keyClick(Qt.Key_Down); // move to 9-11
            keyClick(Qt.Key_1); // into AidWalk
            const aidWalk = findChild(panel, "tray-AidWalk");
            compare(aidWalk.minutes, 120);
            compare(aidWalk.fill, 120 / (15 * 60), "two hours of the day's fifteen");
            keyClick(Qt.Key_Down, Qt.ShiftModifier); // the next two pieces
            keyClick(Qt.Key_A); // into the first area
            compare(Fixture.read(wrapUpModel.timePath), "2026-11-28 09:00-11:00 +AidWalk\n2026-11-28 11:00-12:30 @chores\n");
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(Fixture.read(wrapUpModel.timePath), "2026-11-28 09:00-11:00 +AidWalk\n");
        }

        function test_timelineAndCuttingWithXAndC() {
            keyClick(Qt.Key_U, Qt.ControlModifier);
            verify(findChild(panel, "wrapUpTimeline") !== null);
            compare(wrapUpModel.pieces[0].start, 8 * 60);
            compare(wrapUpModel.pieces[0].end, 9 * 60);
            keyClick(Qt.Key_X); // halves 08:00-09:00 -> 08:00-08:30 & 08:30-09:00
            compare(wrapUpModel.pieces[0].end, 8 * 60 + 30);
            keyClick(Qt.Key_C); // inline cut bar on 08:00-08:30
            const input = findChild(panel, "cutInput");
            verify(input !== null && input.activeFocus);
            keyClick(Qt.Key_Return); // cuts at midpoint 08:15
            compare(wrapUpModel.pieces[0].end, 8 * 60 + 15);
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(wrapUpModel.pieces[0].end, 8 * 60 + 30);
        }

        function test_aDraggedPieceLandsOnItsTray() {
            keyClick(Qt.Key_U, Qt.ControlModifier);
            const piece = findChild(panel, "piece-0");
            const tray = findChild(panel, "tray-topdo");
            verify(piece !== null && tray !== null);
            const to = tray.mapToItem(piece, tray.width / 2, tray.height / 2);
            mouseDrag(piece, piece.width / 2, piece.height / 2, to.x - piece.width / 2, to.y - piece.height / 2);
            tryCompare(wrapUpModel.pieces[0], "tray", "topdo");
        }

        function test_writesTheJournalAndEndsTheDay() {
            keyClick(Qt.Key_U, Qt.ControlModifier);
            keyClick(Qt.Key_Down); // 9-11
            keyClick(Qt.Key_1);
            keyClick(Qt.Key_Tab); // look
            compare(findChild(panel, "sortedShare").text, "2 h 00 of 15 h 00 sorted");
            keyClick(Qt.Key_Tab); // write
            const journal = findChild(panel, "journal");
            verify(journal.activeFocus);
            type("The ablation ran.");
            keyClick(Qt.Key_Tab); // the one thing for tomorrow
            type("Write the discussion");
            keyClick(Qt.Key_Return);
            verify(Fixture.read(todoModel.path).endsWith("Write the discussion today:2026-11-29\n"), Fixture.read(todoModel.path));
            keyClick(Qt.Key_Return, Qt.ControlModifier);
            verify(!panel.wrappingUp);
            verify(wrapUpModel.isWrappedUp("2026-11-28"));
            const written = Fixture.read(wrapUpModel.journalDir + "/2026-11-28.md");
            verify(written.startsWith("# 2026-11-28 Saturday\n"), written);
            verify(written.includes("The ablation ran."), written);
            verify(written.includes("Write the discussion"), written);
        }

        name: "WrapUp"
    }
}
