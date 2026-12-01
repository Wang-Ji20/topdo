# The project timer: time.txt

Status: Decided, 2026-11-28.

topdo already guesses the time spent on a project from ActivityWatch:
the window titles that name it ([gtd.md](gtd.md#projects)). A guess
misses reading on paper, a meeting, or a window titled `Untitled`. The
**timer** lets you say it yourself: pick a project, press a key, and
topdo counts the time until you stop it. The badge shows the running
timer, the today column draws it behind the day's blocks, and the
project cards add it up.

## Example

`time.txt`, in the todo folder beside `todo.txt` and `ddl.txt`:

```
2026-11-28 09:30-11:05 +AidWalk
2026-11-28 11:20-12:00 +topdo sync bug
2026-11-28 13:00-13:45 +AidWalk reading group
2026-11-28 14:10- +AidWalk
```

The last line has no end: its timer runs. On the badge at 15:34:

```
┌──────────────────────────────────────────────────────┐
│ ● Write report · 5  |  ▶ AidWalk 1:24  |  15:00 Review │
└──────────────────────────────────────────────────────┘
```

## Rules

1. **One line is one session:** a date `YYYY-MM-DD`, a space, a start
   and an end `HH:MM-HH:MM`, a space, then `+Project` and an optional
   note. Times are local, as a wall clock shows them.
2. **A session without an end runs:** `2026-11-28 14:10- +AidWalk`. Its
   time counts up to now.
3. **A session stays within its day.** The end is at most `24:00` and
   after the start. A timer stopped after midnight writes two lines,
   `… 23:10-24:00` and the next day `00:00-00:40`, so every line sums on
   its own day.
4. **One timer runs at a time.** Starting a timer first ends every
   running session at now; stopping ends them all. If sync brings two
   running sessions from two devices, the earlier one counts as ended
   where the later one starts, until the next start or stop writes both
   ends.
5. **The tray is the first `+word` or `@word`:** a `+Project`, or an
   `@area` such as `@body` ([wrapup.md](wrapup.md)). The rest of the
   line is the note, shown beside the session. Other `+words` and
   `@words` stay in the note. An area has no card; the day's summary
   lists it after the projects.
6. **A line that doesn't fit rules 1 to 3 is kept as written**, counts
   nothing, and is listed under "unreadable" in the project column, so
   nothing in the file goes unseen. A blank line is kept.
7. **Order doesn't matter.** A new session goes at the end of the file;
   the panel sorts by date and time.
8. **Edits touch only their own line**, as in todo.txt (format.md, rule
   12). The file is UTF-8 with `\n` line endings and a final newline;
   writes are atomic and start from the file on disk.

A minute is fine enough for a day's record, and `14:10` reads at a
glance; seconds would make the file noisy.

## Starting and stopping

| Where | Key | Does |
|---|---|---|
| a project card | Ctrl+S | starts the timer on that project; on the running project, stops it |
| a todo, in any todo list | Ctrl+S | starts the timer on the todo's project, with the todo's title as the note; on that same session, stops it |
| anywhere in the panel | Ctrl+Shift+S | stops the running timer |
| the command line | `topdo timer start +AidWalk [note]` | starts |
| | `topdo timer stop` | stops |
| | `topdo timer add [YYYY-MM-DD] HH:MM-HH:MM +AidWalk [note]` | adds a session, today if no date is given |
| | `topdo timer` | prints the running session and its length, or nothing; exit status 1 if none runs |

As every `topdo` command, the edits print nothing when they succeed
([cli.md](cli.md)).
| an AI assistant | `timer_start`, `timer_stop`, `time_report` | see [mcp.md](mcp.md) |

A todo's project is its group's: a top-level todo's first `+project`,
and for a subtask its top-level todo's (format.md, rule 10). Its title is
its text without the `+projects`, `@contexts` and tags, as the panel
shows it. A todo without a project has no timer: Ctrl+S on it says so in
the hint line.

Ctrl+S is free in the panel (see widget.md) and reads as *start/stop*.
Ctrl+Space was rejected: input methods such as fcitx take it.

Because the running timer is a line in a synced file, it shows on every
device: start it on the desktop, stop it on the phone.

## The badge

While a timer runs, the badge gains a segment after the next todo and
its counts: a play mark, the project and the time since the start as
`h:mm`, in the project's colour. It updates every minute. `h:mm` keeps the segment
short and reads as a clock that ticks; elsewhere topdo writes lengths as
`1 h 24`.

A session that runs over 4 hours shows its time in the warning colour:
most likely the timer was forgotten. The badge never stops it on its own.

### A forgotten timer

The panel offers to end a running session where you left the computer:

- **Away since** is the end of the last ActivityWatch block (activity.md)
  that ends in the running session. With no block since the session
  started, it is the session's start. Only today's blocks count, so the
  offer shows while the today column shows today.
- When away since lies at least 30 minutes back, the TIME section shows
  `away since 12:10 · ⌃↵ stops AidWalk at 12:10` above the sessions, and
  the running project's card `away since 12:10 · ⌃↵ stops it there`.
- Ctrl+Enter there, in the TIME section's input line or on the cards,
  writes the end. A session that would end at its start is removed
  instead.
- Reading on paper is away from the keyboard and still work, so topdo
  only offers; it never ends a session on its own.
- Without ActivityWatch there is no offer.

## The today column

### The actual lane

A session is a **session band** in the actual lane: a rectangle across the
lane's full width, from its start to its end, filled with a wash of the
project's colour, paler than a block. The day's blocks from
ActivityWatch float on top of it, inset a little from its edges, so the
band reads as the background they belong to.

```
        PLANNED   ACTUAL
 09 ──            ┌ AidWalk ─────────┐
                  │ ▌Edge            │   <- blocks float on the band
 10 ──            │ ▌CVPR2027_…      │
                  │       ▌Konsole   │
 11 ──            └──────────────────┘
                    ▌Edge                 <- a block outside any session
 14 ──            ┌ AidWalk ▶ ───────┐
                  │ ▌Okular          │
 15 ── now ━━━━━━━┷━━━━━━━━━━━━━━━━━━┷━━
```

- The project's name sits at the band's top right, small, over the
  blocks; a running band carries `▶` and ends at the line at now. A
  stripe of the project's colour runs down the band's right edge, as an
  app's runs down a block's left edge.
- Bands never overlap one another when the file follows rule 4. Two
  sessions written by hand over the same time are drawn side by side,
  as overlapping blocks are (activity.md, rule 5), and both count.
- An hour with a session is busy for the folded timeline
  ([calendar.md](calendar.md#the-folded-timeline)), so a session away
  from the computer still shows.
- Past days show their sessions too; future days have none.

### The summary

A section under the time at the computer:

```
PROJECTS TODAY                    3 h 44
AidWalk     ██████████  2 h 59
topdo       ███            40 min
```

The bars use the projects' colours, so they are the bands' legend, as
the app bars are the blocks' legend.

### Adding a session by hand

A TIME section, right above the DEADLINES section of the open today
column, lists the shown day's sessions with an input line of its own, as
DEADLINES does ([deadlines.md](deadlines.md#in-the-panel)). ↑ on the
deadline input moves into it, on its last session; ↓ past its last
session moves back:

```
TIME
┌──────────────────────────────┐
│ 9:30-11:05 +AidWalk          │
└──────────────────────────────┘
  09:30–11:05  AidWalk                  1 h 35
  11:20–12:00  topdo  sync bug             40 min
▶ 14:10–       AidWalk                  1 h 24
```

- Type a start, an end and a project, then Enter: topdo adds the session
  to the **shown day**, so Page Up to yesterday, then type, fills in
  yesterday. `9:30` is written `09:30`. Without an end, `9:30- +AidWalk`
  starts a timer that has run since 9:30, for when you forgot to press.
- ↑ ↓ pick a session; Ctrl+E edits it in the input line; Shift+Delete
  removes it; Ctrl+Z puts the last removed one back.
- A session that overlaps another one shows its times in the warning
  colour: the day's sum counts that time twice.
- **From the blocks:** a click on a block in the actual lane puts its
  times into the input line, `10:00-11:30 +`; a Shift+click on another
  block widens them to cover both. Type the project, then Enter. A
  click on a band picks its session in the list.
- Or open `time.txt` in an editor: it is plain text by design.

## The project column

### A colour per project

A project's colour comes from its name: a hash of the name picks the
hue, the accent gives the saturation and lightness, as the app colours
take them (activity.md). The same project has the same colour on every
day and every device, on the badge, the bands, the bars and its card.
Two projects may share a hue; their names tell them apart.

### The cards

The time line of a card (gtd.md) now shows the timer's sessions:

```
 AidWalk                                   CVPR in 12 days
 ▕██████████████░░░░░▏ 23/31     8 left · 0.7 a day to make it
 ▁▂▅▃▇▆▄█  last progress 2 days ago
 ▶ 1:24   3 h 44 today · 11 h 20 this week · 86 h in all
 NEXT  Run ablation   @computer
```

- **Today, this week (Monday on), in all**: the sum of the project's
  sessions, the running one up to now.
- `▶ 1:24` when its timer runs.
- A project without sessions keeps the ActivityWatch line of gtd.md,
  marked as a guess: `~4 h 10 this week, from window titles`. Once a
  project has a session, the timer's numbers replace the guess: two
  numbers for one thing would only raise the question which is right.

### A project's view

The open project shows its card's summary above its todos, then its
time per week for the last 8 weeks, one bar each in the project's
colour, and its last 3 sessions with their notes, latest first: see
[project-page.md](project-page.md#the-header). An `@area` of the same
name doesn't count.
Sessions are edited in the today column's TIME section.

## Where the logic lives

```
docs/design/timer.md        this file: the time.txt format
        |
src/core/timelog.h          parse sessions from a Document; start, stop,
        |                   add, edit, remove as Document -> Document edits;
        |                   sums per project and day; the split at midnight
src/store/                  timeFilePath(dir); load, save, update as for ddl.txt
        |
        +-- src/qml/        TimerModel: the running session, the shown day's
        |                   sessions and sums; used by the badge, the today
        |                   and the project columns
        +-- src/cli/        topdo timer
        +-- src/mcp/        timer_start, timer_stop, time_report
src/sync/, worker/          time.txt as a third synced file
```

- `topdo mcp` gains three tools: `timer_start` (project, note),
  `timer_stop`, and `time_report` (from, to: dates), which answers the
  time per project and day in that range.
- `core` takes `now` as an argument and never reads the clock, so every
  edit is a pure function with property tests: an edit changes only its
  own line; start then stop leaves no running session; the sums equal
  the sum of the lines' lengths.
- `TimerModel` reads the clock once a minute, for the badge and the
  running band.
- `time.txt` syncs as `ddl.txt` does ([deadlines.md](deadlines.md#sync)):
  its own base file `time-base.txt` and resource `/time.txt`. The Worker
  learns a third file name and has to be deployed again.

## Rejected options

| Option | Why not |
|---|---|
| A tag on the todo, `spent:1h20` | Only a total: no start and end, so no band in the today column; every stop would rewrite a todo line |
| Sessions in todo.txt as todos | They aren't steps to act on; they would crowd the list and the badge's count |
| Write sessions into ActivityWatch | topdo reads ActivityWatch only (activity.md); its records stay on one computer and aren't text to fix by hand |
| Timewarrior and its data file | Another tool to install; UTC timestamps a person can't read at a glance |
| A running timer kept in `~/.local/state` | It would show on one device only, and the CLI and the panel could disagree |
| Sessions that cross midnight | Every sum per day would have to cut them; two lines are plainer |
| Stop the timer when ActivityWatch says away | Reading on paper is away from the keyboard and still work; topdo offers the stop instead |
| One colour (the accent) for every band | Fine for the bands, as only one runs at a time, but the summary bars and cards need a legend |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Sessions in their own file, `time.txt`, synced | A `spent:` tag on todos: a total without a timeline |
| A running session is a line without an end | State on the device: other devices wouldn't see it |
| A band behind the blocks in the actual lane | A third lane: the column is narrow, and the band shows which blocks belong to the session |
| The timer's sum replaces the window-title guess on a card | Both side by side: two numbers for one thing |
| Colour from a hash of the project's name | The first project of the day takes the first colour: a project would change colour from day to day |
