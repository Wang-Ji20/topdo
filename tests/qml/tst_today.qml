import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The today column with a day of plain values instead of the KDE calendar.
// See docs/design/project-today.md.
Item {
    id: root

    function at(hour: int, minute: int): date {
        return new Date(2026, 10, 21, hour, minute);
    }

    width: 600
    height: 800

    PlasmaStyle {
        id: style
    }

    DeadlineModel {
        id: deadlineModel

        path: Fixture.write(`${Qt.formatDate(new Date(Date.now() + 3 * 86400000), "yyyy-MM-dd")} CVPR submission @paper\nsomeday\n`)
    }

    TodoModel {
        id: todoModel

        path: Fixture.write(`Call the bank due:${Qt.formatDate(new Date(), "yyyy-MM-dd")}\nBuy milk\nWrite report today:${Qt.formatDate(new Date(), "yyyy-MM-dd")}\nx ${Qt.formatDate(new Date(), "yyyy-MM-dd")} Pay rent\n`)
    }

    FakeDay {
        id: fakeDay

        // Busy: 09 to 11 (Standup, the blocks), 14 (now) and 15 (Review).
        stretches: [
            {
                "from": 8,
                "to": 12,
                "free": false
            },
            {
                "from": 12,
                "to": 14,
                "free": true
            },
            {
                "from": 14,
                "to": 16,
                "free": false
            },
            {
                "from": 16,
                "to": 22,
                "free": true
            }
        ]

        events: [
            {
                "title": "Holiday",
                "start": root.at(0, 0),
                "end": root.at(0, 0),
                "allDay": true
            },
            {
                "title": "Standup",
                "start": root.at(9, 30),
                "end": root.at(10, 0),
                "allDay": false
            },
            {
                "title": "Review",
                "start": root.at(15, 0),
                "end": root.at(15, 30),
                "allDay": false
            }
        ]
        monthName: "November 2026"
        month: [
            {
                "key": "2026-11-21",
                "day": 21,
                "inMonth": true,
                "today": true,
                "shown": true,
                "busy": true
            },
            {
                "key": "2026-11-22",
                "day": 22,
                "inMonth": true,
                "today": false,
                "shown": false,
                "busy": false
            }
        ]
        // Today, and the day of the CVPR deadline, 3 days from the real today.
        agenda: [
            {
                "key": "2026-11-21",
                "label": "Sat 21",
                "relative": "today",
                "events": [
                    {
                        "title": "Standup",
                        "start": root.at(9, 30),
                        "end": root.at(10, 0),
                        "allDay": false,
                        "location": "Room 2",
                        "calendar": "Work",
                        "colour": "#3366cc"
                    }
                ]
            },
            {
                "key": Qt.formatDate(new Date(Date.now() + 3 * 86400000), "yyyy-MM-dd"),
                "label": "Tue 24",
                "relative": "",
                "events": []
            }
        ]
        now: root.at(14, 32)
        next: 2
        countdown: "in 28 min"
        tracked: true
        activity: [
            {
                "app": "Konsole",
                "title": "topdo",
                "start": root.at(9, 0),
                "end": root.at(11, 20),
                "active": 7800,
                "lane": 0,
                "shared": true,
                "colour": 0
            },
            {
                "app": "Edge",
                "title": "docs",
                "start": root.at(10, 0),
                "end": root.at(10, 30),
                "active": 1200,
                "lane": 1,
                "shared": true,
                "colour": 1
            }
        ]
        apps: [
            {
                "app": "Konsole",
                "seconds": 7800,
                "colour": 0
            },
            {
                "app": "Edge",
                "seconds": 1200,
                "colour": 1
            }
        ]
        activeSeconds: 9000
    }

    TodayColumn {
        id: column

        anchors.fill: parent
        style: style
        todos: todoModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
    }

    WrapUpModel {
        id: wrapUpModel

        configFile: Fixture.write("wrapup=22:00\n")
        wrappedPath: Fixture.write("")
        now: new Date(2026, 10, 21, 12, 0) // set: no clock
    }

    TimerModel {
        id: timerModel

        path: Fixture.write("")
        day: "2026-11-21"
        now: root.at(14, 30)
    }

    TestCase {
        // Without a tracker the summary leaves out the time so far: the actual lane says why.
        function test_soFarOnlyWithATracker() {
            column.open = true;
            const soFar = findChild(column, "soFar");
            tryVerify(() => soFar.visible);
            verify(soFar.text.endsWith("at the computer"), soFar.text);
            column.day.tracked = false;
            verify(!soFar.visible);
            column.day.tracked = true;
            column.open = false;
        }

        function test_sortsTheEvents() {
            compare(column.next.title, "Review");
            compare(column.allDay.length, 1);
            compare(column.timed.length, 2);
        }

        function test_placesHoursInTheDay() {
            compare(column.hourOf(root.at(14, 30)), 14.5);
            compare(column.hourOf(new Date(2026, 10, 20, 22, 0)), 0, "yesterday starts the day");
        }

        function test_listsTheDaysTodos() {
            compare(todoModel.todayTodos.map(todo => todo.title), ["Write report", "Call the bank"], "planned first, then due");
        }

        function test_stripCoversTheWholeDay() {
            const strip = findChild(column, "strip");
            compare(strip.xOf(0), 0);
            compare(strip.xOf(12), strip.width / 2);
            compare(strip.xOf(24), strip.width);
        }

        function test_stripDrawsTheSessions() {
            const times = timerModel.path;
            timerModel.path = Fixture.write("2026-11-21 09:00-12:00 +AidWalk\n");
            const strip = findChild(column, "strip");
            const session = findChild(strip, "stripSession");
            verify(session !== null);
            compare(session.x, strip.xOf(9));
            compare(session.width, strip.xOf(12) - strip.xOf(9));
            const saved = fakeDay.events;
            fakeDay.events = [];
            verify(strip.visible, "a session alone keeps the strip");
            timerModel.path = Fixture.write("");
            verify(!strip.visible, "nothing to draw: no strip");
            fakeDay.events = saved;
            timerModel.path = times;
        }

        function test_stripLabelsTheStarts() {
            const strip = findChild(column, "strip");
            compare(strip.labelled.map(event => event.title), ["Standup", "Review"]);
            const saved = fakeDay.events;
            fakeDay.events = [saved[0], saved[1],
                {
                    "title": "Coffee",
                    "start": root.at(9, 45),
                    "end": root.at(10, 0),
                    "allDay": false
                },
                saved[2]];
            compare(strip.labelled.map(event => event.title), ["Standup", "Review"], "Coffee's label would run into Standup's");
            fakeDay.events = saved;
        }

        function test_drawsTheTimerAsBands() {
            timerModel.path = Fixture.write("2026-11-21 09:30-11:05 +AidWalk\n2026-11-21 14:10- +topdo sync bug\n");
            column.open = true;
            waitForRendering(column);
            const view = findChild(column, "dayView");
            const aidWalk = findChild(view, "band-AidWalk");
            verify(aidWalk !== null);
            compare(aidWalk.y, view.yOfHour(9.5) - style.unit * 0.15, "from its start");
            const topdo = findChild(view, "band-topdo");
            compare(findChild(topdo, "bandLabel").text, "topdo ▶", "running");
            compare(findChild(column, "projectsToday").text, "PROJECTS TODAY  1 h 55");
            column.open = false;
        }

        function test_addsAndRemovesSessionsInTheTimeSection() {
            timerModel.path = Fixture.write("2026-11-21 09:30-11:05 +AidWalk\n");
            column.open = true;
            waitForRendering(column);
            findChild(column, "deadlineInput").forceActiveFocus();
            keyClick(Qt.Key_Up); // into the TIME section, on its last session
            const input = findChild(column, "sessionInput");
            verify(input.activeFocus);
            for (const character of "10:00-10:30 +topdo") {
                keyClick(character);
            }
            keyClick(Qt.Key_Return);
            compare(input.text, "");
            compare(Fixture.read(timerModel.path), "2026-11-21 09:30-11:05 +AidWalk\n2026-11-21 10:00-10:30 +topdo\n");
            const times = findChild(findChild(column, "session-1"), "times");
            compare(times.color, style.late, "over the AidWalk session");
            findChild(column, "sessionList").highlight = 1;
            keyClick(Qt.Key_Delete, Qt.ShiftModifier);
            compare(Fixture.read(timerModel.path), "2026-11-21 09:30-11:05 +AidWalk\n");
            keyClick(Qt.Key_Z, Qt.ControlModifier);
            compare(timerModel.rowCount(), 2, "Ctrl+Z puts it back");
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            verify(findChild(column, "deadlineInput").activeFocus, "on down to the deadlines");
            column.open = false;
        }

        function test_aClickOnABlockTakesItsTimes() {
            timerModel.path = Fixture.write("");
            column.open = true;
            waitForRendering(column);
            const list = findChild(column, "sessionList");
            const input = findChild(column, "sessionInput");
            mouseClick(findChild(findChild(column, "dayView"), "block-Konsole"), 2, 2);
            compare(input.text, "09:00-11:20 +", "a real click on a block");
            list.takeTimes(600, 690, false);
            compare(input.text, "10:00-11:30 +");
            keyClick("t");
            list.takeTimes(570, 600, true);
            compare(input.text, "09:30-11:30 +t", "Shift widens and keeps the words");
            list.takeTimes(840, 870, false);
            compare(input.text, "14:00-14:30 +", "a plain click starts again");
            input.clear();
            column.open = false;
        }

        function test_ctrlEnterStopsAForgottenTimer() {
            timerModel.path = Fixture.write("2026-11-21 09:00- +AidWalk\n");
            timerModel.activity = [
                {
                    "end": root.at(12, 10)
                }
            ];
            timerModel.now = root.at(12, 45);
            column.open = true;
            waitForRendering(column);
            const offer = findChild(column, "awayOffer");
            verify(offer.visible);
            compare(offer.text, "away since 12:10 · ⌃↵ stops AidWalk at 12:10");
            findChild(column, "sessionInput").forceActiveFocus();
            keyClick(Qt.Key_Return, Qt.ControlModifier);
            compare(Fixture.read(timerModel.path), "2026-11-21 09:00-12:10 +AidWalk\n");
            verify(!offer.visible);
            timerModel.activity = null;
            timerModel.now = root.at(14, 30);
            column.open = false;
        }

        function test_aClickOnTheMonthShowsTheDay() {
            column.open = true;
            waitForRendering(column);
            const month = findChild(column, "month");
            const sunday = findChild(month, "day-2026-11-22");
            verify(findChild(findChild(month, "day-2026-11-21"), "eventDot").visible);
            verify(!findChild(sunday, "eventDot").visible);
            mouseClick(sunday);
            compare(fakeDay.shownKey, "2026-11-22");
            fakeDay.showToday();
            column.open = false;
        }

        function test_agendaLeavesOutEmptyDays() {
            column.open = true;
            const agenda = findChild(column, "agenda");
            const saved = fakeDay.agenda;
            fakeDay.agenda = [saved[0],
                {
                    "key": "2026-11-22",
                    "label": "Sun 22",
                    "relative": "tomorrow",
                    "events": []
                }
            ];
            verify(findChild(agenda, "agenda-2026-11-21").visible, "the shown day, always");
            verify(!findChild(agenda, "agenda-2026-11-22").visible, "an empty day is left out");
            verify(findChild(agenda, "agendaRestEmpty").visible);
            fakeDay.agenda = saved;
            verify(findChild(agenda, `agenda-${deadlineModel.upcoming[0].key}`).visible, "a day with a deadline");
            verify(!findChild(agenda, "agendaRestEmpty").visible);
            column.open = false;
        }

        function test_agendaListsEventsAndDeadlines() {
            column.open = true;
            const agenda = findChild(column, "agenda");
            const first = findChild(agenda, "agenda-2026-11-21");
            compare(findChild(first, "eventDetail").text, "Room 2 · Work");
            const key = deadlineModel.upcoming[0].key;
            compare(findChild(agenda, `agenda-${key}`).due.map(deadline => deadline.title), ["CVPR submission"]);
            column.open = false;
        }

        function test_writesDurations() {
            compare(column.style.duration(18 * 60), "18 min");
            compare(column.style.duration(3 * 3600 + 2 * 60), "3 h 02");
        }

        function test_foldsTheEmptyHours() {
            column.open = true;
            const view = findChild(column, "dayView");
            verify(view.visible);
            compare(view.yOf(root.at(9, 0)), view.hourHeight, "08 starts the timeline");
            compare(view.yOf(root.at(13, 0)), 4 * view.hourHeight + view.bandHeight / 2, "halfway through the 12-14 band");
            compare(view.yOf(root.at(14, 0)), 4 * view.hourHeight + view.bandHeight);
            compare(view.yOf(root.at(2, 0)), 0, "before the timeline: its top");
            compare(view.stretches.filter(stretch => stretch.free).length, 2);
            verify(view.yOf(root.at(22, 0)) <= view.contentHeight);
            column.open = false;
        }

        function test_pageKeysStepTheDay() {
            column.open = true;
            column.forceActiveFocus();
            keyClick(Qt.Key_PageDown);
            compare(fakeDay.shownKey, "2026-11-22");
            verify(!findChild(column, "nowLine").visible, "no now on another day");
            keyClick(Qt.Key_PageUp);
            keyClick(Qt.Key_PageUp);
            compare(fakeDay.shownKey, "2026-11-20");
            keyClick(Qt.Key_Escape);
            compare(fakeDay.shownKey, "2026-11-21");
            keyClick(Qt.Key_PageDown);
            column.open = false;
            compare(fakeDay.shownKey, "2026-11-21", "closed, the column shows today again");
        }

        function test_keysFromTheDeadlineInput() {
            column.open = true;
            const input = findChild(column, "deadlineInput");
            input.forceActiveFocus();
            keyClick(Qt.Key_PageDown);
            compare(fakeDay.shownKey, "2026-11-22");
            keyClick("x");
            keyClick(Qt.Key_Escape);
            compare(input.text, "", "Esc clears the input first");
            compare(fakeDay.shownKey, "2026-11-22");
            keyClick(Qt.Key_Escape);
            compare(fakeDay.shownKey, "2026-11-21", "then goes back to today");
            column.open = false;
        }

        // docs/design/completion.md, rule 15.
        function test_theDeadlineInputCompletesAndPreviews() {
            column.open = true;
            const input = findChild(column, "deadlineInput");
            input.forceActiveFocus();
            for (const character of "tom Exam @pa") {
                keyClick(character);
            }
            keyClick(Qt.Key_Tab);
            compare(input.text, "tom Exam @paper ", "the kinds of ddl.txt complete");
            const preview = findChild(column, "preview");
            verify(preview.text.startsWith("Exam") && preview.text.includes("tomorrow"), preview.text);
            input.text = "Exam";
            verify(preview.text.includes("needs a date and a title"), preview.text);
            keyClick(Qt.Key_Escape);
            column.open = false;
        }

        function test_showsTheDateAndTime() {
            const line = findChild(column, "dateLine");
            verify(line.visible);
            column.shownNow = new Date(2026, 10, 25, 9, 5);
            compare(line.children[1].text, "09:05");
            verify(line.children[0].text.includes("25"), line.children[0].text);
        }

        function test_showsTheNearestDeadlinesAtRest() {
            const nearest = findChild(column, "nearestDeadlines");
            verify(nearest.visible);
            compare(deadlineModel.nearest[0].title, "CVPR submission");
            compare(deadlineModel.nearest[0].days, 3);
            const block0 = findChild(nearest, "deadlineBlock-0");
            verify(block0 !== null);
            compare(findChild(block0, "deadlineCount").text, "3");
            compare(findChild(block0, "deadlinePrimary").text, "CVPR submission");
            compare(column.style.deadlineLabel(3, true).text, "3 days");
            compare(column.style.deadlineLabel(0, true).colour, column.style.late);
            compare(column.style.deadlineLabel(-2, true).text, "2 days late");
        }

        function test_addsTicksAndRemovesDeadlines() {
            column.open = true;
            const input = findChild(column, "deadlineInput");
            input.forceActiveFocus();
            for (const character of "12-08") {
                keyClick(character);
            }
            keyClick(Qt.Key_Return);
            verify(input.text === "12-08", "no title: nothing added, the text stays");
            for (const character of " Thesis") {
                keyClick(character);
            }
            keyClick(Qt.Key_Return);
            compare(input.text, "");
            verify(/-12-08 Thesis\n$/.test(Fixture.read(deadlineModel.path)), Fixture.read(deadlineModel.path));
            keyClick(Qt.Key_Down); // the nearest: CVPR submission
            keyClick(Qt.Key_Return);
            verify(/^x \d{4}-\d{2}-\d{2} CVPR/.test(Fixture.read(deadlineModel.path)), Fixture.read(deadlineModel.path));
            keyClick(Qt.Key_Return); // the highlight followed it down: unticks it
            verify(/^\d{4}-\d{2}-\d{2} CVPR/.test(Fixture.read(deadlineModel.path)), Fixture.read(deadlineModel.path));
            keyClick(Qt.Key_Down); // Thesis
            keyClick(Qt.Key_Delete, Qt.ShiftModifier);
            verify(!Fixture.read(deadlineModel.path).includes("Thesis"), Fixture.read(deadlineModel.path));
            column.open = false;
        }

        function test_appsHaveTheirOwnColours() {
            const style = column.style;
            verify(!Qt.colorEqual(style.appColour(0), style.appColour(1)));
            verify(!Qt.colorEqual(style.appColour(0), style.accent), "blocks stand apart from the planned events");
            compare(style.appColour(-1).a, 0.3, "an app without a block is grey");
        }

        function test_noPlannedLaneWithoutTimedEvents() {
            column.open = true;
            const view = findChild(column, "dayView");
            const half = view.laneWidth;
            verify(view.planned);
            fakeDay.shownEvents = [];
            verify(!view.planned);
            verify(view.laneWidth > 1.9 * half, "the actual lane takes the planned lane's room");
            compare(findChild(view, "block-Konsole").x, view.rulerWidth + style.unit * 0.8);
            fakeDay.shownEvents = Qt.binding(() => fakeDay.events);
            column.open = false;
        }

        function test_overlappingBlocksSitSideBySide() {
            column.open = true;
            const view = findChild(column, "dayView");
            const konsole = findChild(view, "block-Konsole");
            const edge = findChild(view, "block-Edge");
            verify(konsole.width < view.laneWidth / 2 + 1, "half the lane");
            compare(edge.width, konsole.width);
            verify(edge.x >= konsole.x + konsole.width, "Edge to the right of Konsole");
            column.open = false;
        }

        // Shows the todo file `text` and the time file `sessions` with no near event, and calls
        // `check`; then puts the fixture's files and the near event back.
        function withFocus(text: string, sessions: string, check: var) {
            const todos = todoModel.path;
            const times = timerModel.path;
            todoModel.path = Fixture.write(text);
            timerModel.path = Fixture.write(sessions);
            fakeDay.near = -1;
            check();
            fakeDay.near = 2;
            todoModel.path = todos;
            timerModel.path = times;
        }

        function test_leadsWithANearEvent() {
            compare(column.lead, "event");
            compare(findChild(column, "focal").text, "15:00");
            compare(findChild(column, "nextTitle").text, "Review");
            compare(findChild(column, "focusDetail").text, "in 28 min");
            verify(!findChild(column, "laterLine").visible, "the event is the focus");
        }

        function test_aFarEventGivesWayToThePlan() {
            fakeDay.near = -1;
            compare(column.lead, "plan");
            compare(findChild(column, "focal").text, "Write report", "planned, not only due");
            compare(findChild(column, "focusDetail").text, "○  0 of 1 done");
            compare(findChild(column, "laterLine").text, "next  15:00  Review");
            fakeDay.near = 2;
        }

        function test_theFirstEventOfTheComingDaysKeepsAQuietLine() {
            const saved = fakeDay.events;
            fakeDay.events = [];
            fakeDay.next = -1;
            fakeDay.later = {
                "title": "Dentist",
                "start": new Date(2026, 10, 22, 9, 0),
                "end": new Date(2026, 10, 22, 10, 0),
                "allDay": false,
                "day": "tomorrow",
                "dayLabel": "Sun"
            };
            compare(findChild(column, "laterLine").text, "next  Sun 09:00  Dentist");
            const times = timerModel.path;
            timerModel.path = Fixture.write("");
            verify(!findChild(column, "strip").visible, "no timed event or session today");
            timerModel.path = times;
            fakeDay.later = {};
            fakeDay.events = saved;
            fakeDay.next = 2;
            fakeDay.near = 2;
        }

        function test_thePlanComesBeforeTheTimer() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            withFocus(`Write report today:${today}\n`, "2026-11-21 14:10- +AidWalk\n", () => {
                compare(column.lead, "plan");
                compare(findChild(column, "runningLine").text, "▶ AidWalk 0:20");
            });
        }

        function test_showsTheTimerWithoutAnOpenPlan() {
            withFocus("Buy milk\n", "2026-11-21 14:10- +AidWalk sync bug\n", () => {
                compare(column.lead, "timer");
                compare(findChild(column, "focal").text, "0:20");
                compare(findChild(column, "nextTitle").text, "AidWalk · sync bug");
                compare(findChild(column, "focusDetail").text, "20 min today");
            });
        }

        function test_aPlanAllDone() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            withFocus(`Buy milk\nx ${today} Write report today:${today}\n`, "", () => {
                compare(column.lead, "done");
                compare(findChild(column, "focal").text, "all done");
                compare(findChild(column, "focal").color, style.positive);
            });
        }

        function test_invitesAPlan() {
            withFocus("Buy milk\n", "", () => {
                compare(column.lead, "invite");
                compare(findChild(column, "focal").text, "no plan yet");
                compare(findChild(column, "focusDetail").text, "1 opens the todos · Ctrl+T plans one");
            });
        }

        // The phone: the hints speak of taps, not keys. See docs/design/phone.md, "Touch".
        function test_touchHintsSpeakOfTaps() {
            column.touch = true;
            withFocus("Buy milk\n", "", () => {
                compare(findChild(column, "focusDetail").text, "hold a todo to plan it for today");
            });
            column.touch = false;
        }

        // On a narrow screen the open column stacks the day and the summary, in one scroll.
        function test_touchStacksTheOpenColumn() {
            column.open = true;
            column.touch = true;
            waitForRendering(column);
            const dayView = findChild(column, "dayView");
            const summaryView = findChild(column, "summaryView");
            verify(summaryView.mapToItem(column, 0, 0).y >= dayView.mapToItem(column, 0, dayView.height).y, "below the day");
            verify(summaryView.width > column.width * 0.9, "as wide as the column");
            verify(!summaryView.interactive, "the page scrolls, not the summary");
            column.touch = false;
            column.open = false;
        }

        // On a phone's width the shown day's row never widens the column, on another day either.
        function test_touchKeepsTheDayWithinAPhonesWidth() {
            const width = root.width;
            root.width = style.unit * 12; // narrower than any phone, whose fonts may be wider
            column.open = true;
            column.touch = true;
            fakeDay.stepDay(1);
            waitForRendering(column);
            const dayView = findChild(column, "dayView");
            verify(dayView.mapToItem(column, dayView.width, 0).x <= column.width + 1, `day view ${dayView.width} wide in ${column.width}`);
            fakeDay.showToday();
            column.touch = false;
            column.open = false;
            root.width = width;
        }

        function test_touchStepsTheShownDay() {
            column.open = true;
            column.touch = true;
            waitForRendering(column);
            const today = fakeDay.shownKey;
            const start = fakeDay.shownStart;
            const key = days => Qt.formatDate(new Date(start.getFullYear(), start.getMonth(), start.getDate() + days), "yyyy-MM-dd");
            mouseClick(findChild(column, "nextDay"));
            compare(fakeDay.shownKey, key(1));
            const next = findChild(column, "nextDay");
            verify(next.mapToItem(column, next.width, 0).x <= column.width + 1, "› stays on the screen beside today");
            mouseClick(findChild(column, "previousDay"));
            mouseClick(findChild(column, "previousDay"));
            compare(fakeDay.shownKey, key(-1));
            mouseClick(findChild(column, "backToToday"));
            compare(fakeDay.shownKey, today);
            column.touch = false;
            column.open = false;
        }

        // At `hour` of the real today, or of tomorrow from 24 on, so that the todo model's plans,
        // which follow the real date, belong to the night.
        function atNight(hour: int): date {
            const now = new Date();
            return new Date(now.getFullYear(), now.getMonth(), now.getDate(), hour, 30);
        }

        function test_saysGoodNight() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            const tomorrow = Qt.formatDate(new Date(Date.now() + 86400000), "yyyy-MM-dd");
            withFocus(`x ${today} Write report today:${today}\nRead paper today:${today}\nDraft intro today:${tomorrow}\n`, "", () => {
                column.wrapUp = wrapUpModel;
                column.nightMinutes = 70;
                wrapUpModel.now = root.at(21, 0); // a day long gone: not this night
                wrapUpModel.now = atNight(22);
                compare(column.lead, "night", "the open plan gives way at night");
                compare(findChild(column, "focal").text, "good night");
                compare(findChild(column, "focusDetail").text, "1 of 2 planned · 1 h 10 on projects");
                compare(findChild(column, "nightNext").text, "Ctrl+U wraps up the day");
                wrapUpModel.wrappedPath = Fixture.write(`${today}\n`);
                compare(findChild(column, "nightNext").text, "tomorrow  Draft intro");
                wrapUpModel.now = atNight(24 + 1);
                compare(wrapUpModel.day, today, "01:30 still belongs to the night before");
                compare(findChild(column, "focusDetail").text, "1 of 2 planned · 1 h 10 on projects");
                wrapUpModel.now = atNight(12);
                compare(column.lead, "plan", "noon: no night");
                wrapUpModel.wrappedPath = Fixture.write("");
                column.wrapUp = null;
                column.nightMinutes = 0;
            });
        }

        function test_allClear() {
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            withFocus(`x ${today} Pay rent\nWait for the visa @waiting\n`, "", () => {
                compare(column.lead, "clear");
                compare(findChild(column, "focal").text, "all clear");
                compare(findChild(column, "focusDetail").text, "1 done today");
            });
        }

        name: "Today"
        when: windowShown
    }
}
