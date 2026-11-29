import "../../plasmoid/package/contents/ui"
import QtQuick
import QtQuick.Layouts
import QtTest
import org.kde.kirigami as Kirigami
import io.github.wangji20.topdo
import topdo.test

// The badge's pill stays at the bar's centre while the widgets beside it change width;
// see docs/design/widget.md, "How it is built". The bar is a row like Plasma's: each widget
// sits in a container that the row moves and resizes.
Item {
    id: screen

    width: 1200
    height: 100

    TodoModel {
        id: todoModel

        path: "/nonexistent/topdo-test/todo.txt" // a missing file reads as an empty list
    }

    TimerModel {
        id: timerModel

        path: "/nonexistent/topdo-test/time.txt"
    }

    WrapUpModel {
        id: wrapUpModel

        configFile: "/nonexistent/topdo-test/topdo.conf"
        wrappedPath: Fixture.write("")
        timePath: "/nonexistent/topdo-test/time.txt"
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            id: appMenu

            implicitWidth: 200
            Layout.fillHeight: true
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: screen.width

            Badge {
                id: badge

                anchors.fill: parent
                todos: todoModel
                timer: timerModel
                wrapUp: wrapUpModel
            }
        }

        Rectangle {
            id: tray

            implicitWidth: 150
            Layout.fillHeight: true
        }
    }

    TestCase {
        function pillCentre() {
            const pill = findChild(badge, "pill");
            return pill.mapToItem(screen, pill.width / 2, 0).x;
        }

        function test_centredAtStart() {
            tryVerify(() => {
                return Math.abs(pillCentre() - screen.width / 2) < 1;
            }, 1000, `centre at ${pillCentre()}`);
        }

        function test_showsTheNextEvent() {
            const event = findChild(badge, "event");
            verify(!event.visible);
            badge.event = "15:00 Review";
            verify(event.visible);
            tryVerify(() => {
                return Math.abs(pillCentre() - screen.width / 2) < 1;
            }, 1000, "still centred");
            badge.event = "";
        }

        function test_showsTheRunningTimer() {
            const timer = findChild(badge, "timer");
            verify(!timer.visible);
            const now = new Date();
            const start = new Date(now.getTime() - (4 * 60 + 5) * 60000);
            timerModel.path = Fixture.write(`${Qt.formatDate(start, "yyyy-MM-dd")} ${Qt.formatTime(start, "HH:mm")}- +AidWalk\n`);
            timerModel.now = now;
            verify(timer.visible);
            compare(timer.text, "▶ AidWalk 4:05");
            compare(timer.color, Kirigami.Theme.negativeTextColor);
            timerModel.path = "/nonexistent/topdo-test/time.txt";
            verify(!timer.visible);
        }

        function test_aMoonInvitesTheWrapUpAtNight() {
            const moon = findChild(badge, "moon");
            wrapUpModel.now = new Date(2026, 10, 28, 21, 59);
            verify(!moon.visible);
            wrapUpModel.now = new Date(2026, 10, 29, 1, 0);
            verify(moon.visible, "after midnight, for the evening before");
            wrapUpModel.markWrappedUp("2026-11-28");
            verify(!moon.visible);
        }

        function test_showsOnlySyncTrouble() {
            const sync = findChild(badge, "sync");
            for (const quiet of ["off", "syncing", "synced"]) {
                badge.syncState = quiet;
                verify(!sync.visible, quiet);
            }
            badge.syncState = "offline";
            verify(sync.visible);
            compare(sync.text, "offline");
            badge.syncState = "failed";
            compare(sync.text, "sync failed");
            badge.syncState = "off";
        }

        function test_staysCentredWhenTheAppMenuShrinks() {
            appMenu.implicitWidth = 50;
            tryVerify(() => {
                return Math.abs(pillCentre() - screen.width / 2) < 1;
            }, 1000, `centre at ${pillCentre()}`);
            appMenu.implicitWidth = 300;
            tryVerify(() => {
                return Math.abs(pillCentre() - screen.width / 2) < 1;
            }, 1000, `centre at ${pillCentre()}`);
        }

        name: "Badge"
        when: windowShown
    }
}
