# The today column as a calendar

Status: Decided, 2026-11-26.

The today column shows one day: today. Most days hold only a few timed
events, so the open column's 24-hour timeline is mostly empty space,
and there is no way to look at tomorrow or last Friday. This design
turns the column into a small calendar: any day can be shown, the
timeline folds its empty hours, and the space it frees holds a month
and the coming week.

It builds on [project-today.md](project-today.md) (the events from
Akonadi), [activity.md](activity.md) (the actual lane) and
[deadlines.md](deadlines.md).

## The open column

```
 PLANNED   ACTUAL           │  NOVEMBER 2026
 08 ┌───────┐ ▌VSCode       │  M  T  W  T  F  S  S
    │Standup│ ▌             │                    1
 09 └───────┘ ▌Edge         │  2  3  4  5  6  7  8
 ┄┄┄┄┄ 3 h free ┄┄┄┄┄       │  ·        ·
 12 ┌───────┐               │ 23 24 25 [26] 27 28 29
    │Group  │ ▌Zoom         │     ·  ·   ·   ◦
 13 └───────┘               │ 30
 ━●━━━━━━━━━━━━━ now ━━     │─────────────────────────
 ┄┄┄┄┄ free to 22 ┄┄┄┄┄     │ THU 26 · TODAY
                            │ 12:00  Group meeting
                            │        Room 2 · Work
                            │ FRI 27 · TOMORROW
                            │ 09:00  Dentist
                            │ ◇      CVPR draft
                            │ SAT 28  —
                            │ …
                            │ AT THE COMPUTER, TODOS, …
```

- **Left, the day:** the planned and actual lanes of activity.md, on a
  timeline that folds its empty hours (below). It fills the column's
  height without scrolling when it fits.
- **Right, top: the month** of the shown day. A dot under a day with
  events, a ring (◦) under a day with an open deadline; today in the
  accent colour, the shown day boxed. A click shows that day.
- **Right, below: the agenda,** the shown day and the 6 days after it.
  Per day a heading (`FRI 27 · TOMORROW`), its all-day events, timed
  events with start time, title, and a detail line (location, calendar),
  and its deadlines (◇). The shown day with nothing shows `—` on its
  heading; a later day with nothing is left out
  ([today-focus.md](today-focus.md#the-agenda)).
- **Under the agenda,** as today: time at the computer and the top apps,
  the day's todos, the deadlines list, the done dots. The right side
  scrolls.

## Showing another day

| Key | Does |
|---|---|
| Page Down | the next day |
| Page Up | the day before |
| Esc | back to today; on today, the usual step back (widget.md) |

A click on a day in the month does the same. The column shows the
chosen day until the column closes; it opens on today again.

- **Past days** show the actual lane from ActivityWatch for that day.
- **Future days** have no actual lane, no line at now, and no time at
  the computer.
- The day's todos (planned or due today) belong to today and show only
  on today.
- The column at rest always shows today.

## The folded timeline

The timeline shows one window of hours and folds the empty stretches
in it into thin bands, so a sparse day fits in the column.

1. **The window** runs from 08:00 to 22:00, widened to the whole hour
   before the first event or block that starts earlier, and after the
   last one that ends later. On today it also takes in now.
2. An hour is **busy** if an event, a block or a timer session
   ([timer.md](timer.md)) overlaps it, or now falls in it.
3. Two or more empty hours in a row fold into one **free band** of
   fixed height, `3 h free`. A single empty hour stays, so the times
   around a short break stay readable.
4. The unfolded hours share the height left; an hour is never shorter
   than its minimum (the hour height of activity.md), and the timeline
   scrolls if it needs more room.

```
hours   08 09 10 11 12 13 14 15 16 17 18 19 20 21
busy     ■  ■  .  .  .  ■  ■  .  ■  .  .  .  .  .
shown   [08 09][ 3 h free ][13 14][15][16][ 5 h free ]
```

`src/calendar/` computes the window and the bands as a pure function
of the busy intervals; QML only places them.

## Event details and colours

An event carries, besides its title and times:

- **location**, shown on the agenda's detail line;
- **calendar**, the name of the calendar it comes from;
- **colour**, the calendar's colour as Akonadi keeps it (the colour
  KOrganizer shows), or none.

The planned lane fills an event with its calendar's colour, pale, with
a stripe of it, as the actual lane does with apps. An event without a
colour takes the accent colour.

## The column at rest

The day strip gets a scale a reader can see at once:

```
       09:30       15:00
        ▬▬▬         ▬▬      ◯
 ├──┬──┼──┬──┼──┬──┼──┬──┤
 00    06    12    18    24
```

- A tick every 3 hours, taller every 6, with the labels of today.
- Each event's start time above its bar, left out where it would run
  into the label before it.
- The strip and the focal above it show an event only when it is
  near; see [today-focus.md](today-focus.md).

## Rejected options

| Option | Why not |
|---|---|
| A full 24-hour timeline beside the month | Leaves the empty hours as they are: most of the column stays blank |
| An agenda without a timeline | Loses the planned lane beside the actual one, the heart of activity.md |
| A week of seven timelines | Seven lanes in half a column are too narrow to read |
| Writing to the calendar (add an event) | topdo reads the calendar only (project-today.md); KOrganizer edits it |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Fold runs of 2 or more empty hours into a band | A full 24-hour timeline: mostly blank on a sparse day |
| Month and a 7-day agenda beside the day | Seven day timelines: too narrow |
| Page Up and Page Down step the day, as they step the project | ← and →: they switch columns |
| Esc goes back to today | Home: the deadline input takes it to move its cursor |
| Events coloured by their calendar | All in the accent: calendars look alike |
