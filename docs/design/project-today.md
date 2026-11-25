# The project and today columns

Status: Decided, 2026-11-21. Roadmap milestone 5.

The panel's second and third columns are stubs with sample data (see
[widget.md](widget.md)). This design decides where their data comes from
and what they show. It keeps the widget's shape: one focal element, one
"next" item, quiet details; open, a working view.

## Project

The open project column is now a GTD system: see [gtd.md](gtd.md),
which replaces the "open" row below.

### Decision: the project comes from the todo file

A project is a `+project` in `todo.txt` (see [format.md](format.md)). No
new file, no new source: the column is another view of the same list.

```
Paper +AidWalk id:1                      <- a milestone: a top-level todo
x 2026-11-20 Run baselines +AidWalk p:1     with subtasks
Write discussion +AidWalk p:1
x 2026-11-15 Data pipeline +AidWalk      <- a milestone without steps
Supplementary material +AidWalk id:2
```

| Element | Shows |
|---|---|
| focal | the project's name, `AidWalk` |
| next | the current milestone (the first open top-level todo of the project) and its first open subtask as the next step |
| details | one square per top-level todo of the project: filled when done, half for the current one |
| open | every milestone with "done" or "now", the current one's steps, and keys to tick them as in the todo column |

- Milestones are the project's top-level todos in file order; steps are
  their subtasks. Nothing new in the format.
- **The current project is chosen in the panel:** in the open column,
  Page Down and Page Up step through the projects of the file, in the
  order they first appear. The widget remembers the choice in its own
  Plasma settings (`contents/config/main.xml`); with no choice yet, or a
  project that no longer exists, it shows the first project.
- **Keys in the open column:** ↑ ↓ (or Ctrl+J/K) move the highlight over
  the rows, Enter or a click ticks or unticks the highlighted milestone or
  step. Other keys go on to the panel, as in the todo column.
- **Every top-level todo of the project is a milestone**, with or without
  subtasks.

### Rejected for now

- **A git repository** (name, last commit, a `PLAN.md` checklist): fits
  only projects kept in a repository with that layout. It can be added
  later as a detail line ("last commit 2 h ago") once a project names its
  repository.

## Today

### Decision: the day's events from the KDE calendar

KDE keeps calendars in Akonadi, the service behind KOrganizer and the
clock's agenda; it already syncs Google calendars. topdo reads today's
events from it, read-only, through the `akonadi-calendar` library (KDE
PIM). Events from every calendar in Akonadi appear, holidays and
birthdays included; the calendar's own selection of calendars starts
empty, so topdo doesn't use it.

| Element | Shows |
|---|---|
| date | the date and the time, `Wednesday 25 November 14:32`, small above the focal |
| focal | the time of the next event, `15:00` |
| next | its title and a countdown, `in 28 min` |
| details | the day as a strip from 00:00 to 24:00, events as bars, a circle at now |
| open | one row per event, past ones faded, the current one in the accent colour, a line at now; the day's todos and the done dots under the events |

- The badge gains the next event once this works (see widget.md).
- topdo never writes to the calendar.
- The calendar code lives in a new layer beside `store`: `src/calendar/`,
  used only by the QML plugin. `core` stays free of it; the CLI and MCP
  server don't link it.

### The day's todos

The open today column lists the todos for today under the events:

- the todos planned for today (`today:` tag, format.md rule 8), open
  and done, done ones struck through, so the plan shows its progress;
- then the open todos due today that aren't planned.

You plan a todo in the todo column with Ctrl+T ([widget.md](widget.md)).
A plan holds for one day: tomorrow's list starts empty, and the old tags
stay in the file, unseen, until the next Ctrl+T replaces the date.

### Done dots

A grid of dots, like the contribution graph on a GitHub profile, shows
how many todos you finished each day over the last 26 weeks:

```
     Mon  ▪ ▪ · ▪ ■ ▪ …
     Tue  · ▪ ▪ ■ ▪ ·
     …
     Sun  · · · ▪ · ◦      <- ◦ today, ringed in the accent colour
```

- One column per week, Monday at the top; the last column is this week.
  Days after today have no dot.
- A day's count is the number of done todos, at any depth, whose
  completion date (`x 2026-11-25 …`) is that day. Done todos written
  without a date don't count. The data is already in todo.txt, so the
  dots agree on every device that syncs the file.
- The shade: no dot fill for 0, then four steps of the theme's positive
  (green) colour for 1, 2–3, 4–5 and 6 or more.
- `core` counts the todos per day; the QML plugin offers the 26 × 7
  counts; QML only draws them.

### Options

| Source | For | Against |
|---|---|---|
| Akonadi (chosen) | every calendar KOrganizer shows, Google included, kept in sync by KDE | needs the `akonadi-calendar` and `kcalendarcore` development packages to build; Akonadi must run |
| `.ics` files on disk | simple; `kcalendarcore` alone | Google needs a separate sync tool to write the files |
| todo.txt only (todos due today) | no new dependency | not a schedule: no times, no meetings |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Project from a `+project` in todo.txt | A git repository: fits only projects kept in one, with a `PLAN.md` |
| Current project chosen in the panel, remembered | Set in `topdo.conf`: switching means editing a file |
| Every top-level todo is a milestone | Only those with subtasks: a milestone would appear only once it has steps |
| Today from Akonadi | `.ics` files: Google needs a separate sync tool |
| Done dots count todos done per day, from todo.txt | Active time from ActivityWatch: only on this desktop, and only as far back as its records |

## Before building

- Today needs the development packages for `akonadi-calendar` and
  `kcalendarcore` (openSUSE: `akonadi-calendar-devel`,
  `kf6-kcalendarcore-devel`). They go into the dependency list in
  [user-manual.md](../user-manual.md) with the first commit that uses them.
