# The today column's focus: events only when they are near

Status: Decided, 2026-11-28. Changes "The column at rest" in
[calendar.md](calendar.md#the-column-at-rest) and the open column's
planned lane and agenda.

The today column is built around the calendar: its largest text, the
**focal**, is the time of the next event. Most days hold no timed event,
or one far off, so the focal says `—` or `Fri 09:00`. The day strip and
the planned lane stay empty, and the agenda lists seven days of `—`.
This design shows an event only when it is near and gives the space to
what the day is really made of: today's plan and the running timer.

## The focus

The column at rest shows one **today focus** under the date line, the first
of these that applies:

| # | When | Focal (large) | Under it |
|---|---|---|---|
| 1 | an event is **near**: under way, or starts within 3 hours | its start, `15:00` | its title, `in 28 min` |
| 2 | outside the night, today's plan (`today:` tags, format.md rule 8) has an open todo | the first open planned todo | `●●○○○  2 of 5 done` |
| 3 | a timer runs ([timer.md](timer.md)) | its time, `1:24` | `AidWalk · sync bug`, `3 h 44 today` |
| 4 | the **night**: from the wrap-up time until 05:00 | `good night` | the day in one line; then wrap-up or tomorrow |
| 5 | today has a plan, all of it done | `all done` | the plan's todos, then `Ctrl+T plans another` |
| 6 | no plan, and open todos exist | `no plan yet` | `1 opens the todos · Ctrl+T plans one` |
| 7 | no open todo left at all | `all clear` | `5 done today`, or nothing |

```
 3 · TODAY                 3 · TODAY                 3 · TODAY
 Saturday 28 November 14:32 Saturday 28 November 14:32 Saturday 28 November 14:32
 15:00                     Write discussion          1:24
 Review                    ●●○○○  2 of 5 done        AidWalk · sync bug
 in 28 min                 ▶ AidWalk 1:24            3 h 44 today
                           next  Mon 09:00 Dentist   next  Mon 09:00 Dentist
 DEADLINES                 DEADLINES                 DEADLINES
 CVPR draft     12 days    CVPR draft     12 days    CVPR draft     12 days
 ├──┬──┼──┬──┼──┬──┤      ├──┬──┼──┬──┼──┬──┤      ├──┬──┼──┬──┼──┬──┤
 00    06    12    18 24   00    06    12    18 24   00    06    12    18 24
   event near                today's plan              timer runs
```

- **Near is 3 hours.** Far enough to prepare for a meeting, near enough
  that a morning event doesn't sit in the column all day.
- **A later event keeps one quiet line**, `next  Mon 09:00 Dentist`,
  under the focus, as long as one comes in the next 6 days. It replaces
  today's large `Fri 09:00` focal.
- **All-day events** keep their one line, `all day · …`.
- **An event comes first:** a meeting in 20 minutes matters more than
  anything else on the column.
- **The plan comes before the timer.** The plan says what to do next;
  the timer only says what runs, and the badge shows it anyway. Under a
  plan, a running timer keeps one quiet line in its project's colour,
  `▶ AidWalk 1:24`.
- The plan's focal is the first open todo planned for today, in plan order
  ([today-plan.md](today-plan.md)); done ones count only in `2 of 5`.

### Done and not yet planned

- **A plan all done (row 5)** says so, in the positive (green) colour
  the done dots use: the work chosen in the morning is finished, and the
  column lets you see it. Under the focal, the plan's todos as a short
  list, `●` and dim, at most 5, then `+ 2 more`; then, dim, `Ctrl+T plans
  another`, for a day that still has room. No confetti and no praise:
  the list of what got done is the reward.
- **No plan yet (row 6)** invites one instead of leaving the space
  empty: a day goes better with two or three todos chosen in the
  morning. The column at rest takes no keys, so the invitation names
  the way there: `1` opens the todo column, where Ctrl+T plans the
  highlighted todo (widget.md). The focal is set in the dim colour, an
  offer, not a warning.
- **All clear (row 7)**: not a single open todo is left, waiting and
  someday aside, as the badge counts them (widget.md). Rare, so it may
  be said plainly; under it the number done today, as the done dots
  count it, when there is one.

```
 3 · TODAY                              3 · TODAY
 Saturday 28 November 09:12             Saturday 28 November 17:40
 no plan yet                            all done
 1 opens the todos · Ctrl+T plans one   ● Write discussion
 next  Mon 09:00 Dentist                ● Run ablation
                                        ● Call the bank
 DEADLINES                              Ctrl+T plans another
 CVPR draft     12 days
                                        DEADLINES
                                        CVPR draft     12 days
   no plan yet                            plan all done
```

### Good night

The **night** runs from the **wrap-up time** ([wrapup.md](wrapup.md),
22:00 by default) until 05:00 the next morning. The day is over: the
column stops asking for a plan and says good night (row 4). A near event and a running timer still come
first; a timer this late is most likely forgotten.

```
 3 · TODAY                             3 · TODAY
 Saturday 28 November 22:14            Saturday 28 November 22:41
 good night                            good night
 3 of 5 planned · 4 h 10 on projects   3 of 5 planned · 4 h 10 on projects
 Ctrl+U wraps up the day               tomorrow  Write discussion

   not wrapped up                        wrapped up
```

- The focal in the text colour, light, as every focal; no moon, since
  the badge's `☾` already invites the wrap-up.
- **The day in one line:** the plan as `3 of 5 planned`, the timer's
  sum as `4 h 10 on projects`; either part is left out when it is zero.
  No judgement on an unfinished plan: it says how the day went, not
  whether it was enough.
- **Before wrap-up:** `Ctrl+U wraps up the day`, dim.
- **The night belongs to the day it began on.** At 01:00 on Sunday,
  the line still sums Saturday, and wrap-up still means Saturday's. A
  day ends when you go to bed, not at midnight, and 05:00 is later than
  most bedtimes and earlier than most mornings.
- **After wrap-up:** the first todo planned for tomorrow, the one thing
  wrap-up's last step wrote, as `tomorrow  Write discussion`; without
  one, nothing.

## The day strip

The strip at rest shows the day as it went, not only as it was
planned: the events above the line, as now, and the timer's sessions
as thin bands below it, each in its project's colour.

```
       09:30       15:00
        ▬▬▬         ▬▬      ◯           <- events
 ├──┬──┼──┬──┼──┬──┼──┬──┤
        ▄▄▄▄▄ ▄▄  ▄▄▄                   <- sessions, project colours
 00    06    12    18    24
```

- A running session ends at the ring at now.
- The strip shows when today has a timed event or a session. Without
  either it is a scale with a ring on it and nothing to read, so it is
  left out.
- It reuses the timer's sessions of today (`TimerModel`), so it agrees
  with the bands of the open column.

## The open column

### The planned lane

The planned lane shows only when the shown day has a timed event.
Without one, the actual lane takes the day view's whole width, and its
blocks get room for their titles. The `PLANNED  ACTUAL` heading follows.
The split between the day view and the summary stays put, so Page Up
and Page Down never move the summary.

### The agenda

The agenda keeps the shown day's heading and lists only the days after
it that hold something: an event or a deadline. Empty days in between
are left out, not drawn as `—`.

```
 SAT 28 · TODAY   —
 MON 30
 09:00  Dentist
 ◇      CVPR draft
 FRI 4
 12:00  Group meeting
```

With nothing in the 6 days after the shown day, one line says
`nothing in the next 6 days`. The month above still shows the dots and
rings, so the empty days stay visible there.

### The focal

The focal over the open column follows the same rows as at rest.

## Where the logic lives

```
src/core/wrapup.h    isNight(now, wrapUpTime), wrapUpDay(now, wrapUpTime):
        |            the night and the day it began on (from wrap-up)
src/calendar/day.h   near(events, now): the event under way or starting
        |            within 3 hours, or none (pure, takes now)
src/qml/             TodayModel: `near` in place of `next` for the focal;
        |            `later` unchanged; the agenda leaves out empty days.
        |            WrapUpModel (from wrap-up): `night`, `day`, `wrappedUp`;
        |            TodoModel: `plans` of yesterday, today and tomorrow;
        |            a second TimerModel on the wrap-up day, for its sum
plasmoid/            TodayColumn.qml picks the focus row by a binding,
                     in the order of the table; the strip draws the
                     sessions; DayView drops the planned lane without
                     timed events
```

- The 3-hour rule is a rule of the calendar, so it lives in C++ with a
  test at 2:59 and 3:01 before the start, and during the event.
- The order of the rows is how the column presents them: a binding in
  QML, as the column's other choices are.
- The night is wrap-up's rule, so it lives with wrap-up and the today
  column reads it from `WrapUpModel`; the badge's `☾` uses the same one.
- The badge keeps the day's next event as it is: one short segment, at
  any distance.

## Rejected options

| Option | Why not |
|---|---|
| Hide the today column without a near event | The deadlines, the plan and the timer live there; the panel's three columns would change shape through the day |
| A suggestion from the project column (the nearest deadline's next action) | The project column already shows it at rest; the same todo twice |
| Time at the computer as the focus | A number to look at, not something to act on; it stays in the open column |
| Plan from the today column itself, with a list of todos to pick | A second place to plan, with its own keys, for what Ctrl+T already does in the todo column |
| A configurable window instead of 3 hours | No need yet; a constant is one line to change |
| Narrow the day view when the planned lane goes | The summary would jump as Page Up and Page Down cross days with and without events |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Event, then plan, then timer, then good night, plan done, an invitation to plan, all clear | Always the next event, however far: a `—` most days |
| The plan before the timer | The timer first: it says what runs, not what is next, and the badge shows it |
| Good night from the wrap-up time to 05:00 | Until midnight: after it the new day would ask for a plan before bed |
| The strip at rest draws the sessions | The strip only with events: empty on most days |
| Near means under way or within 3 hours | Within the day: a 17:00 event would fill the morning |
| Planned lane only with timed events | Always both lanes: half the day view empty |
| The agenda leaves out empty days | Seven headings with `—` |
