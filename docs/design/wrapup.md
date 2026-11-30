# Wrap-up: an evening look back at the day

Status: Decided, 2026-11-28.

The today column shows the day as it happened: ActivityWatch's blocks
and the timer's sessions ([activity.md](activity.md),
[timer.md](timer.md)). Nobody looks at it closely while the day runs.
**Wrap-up** is a quiet pass at the end of the day: sort the day into
the things it went to, see where it went, then write a few lines in a
journal. It should feel calm, not like a report card.

## The pass

A **night** runs from the **wrap-up time** (22:00 by default) to 05:00
the next morning, and belongs to the day it began on: at 01:00 on
Sunday, wrap-up still looks back on Saturday. That day is the
**wrap-up day**: the day before until 05:00, otherwise today.

- During a night, the badge gains a `☾` while the wrap-up day isn't
  wrapped up.
- Ctrl+U opens wrap-up at any hour, nothing opens on its own. While the
  today column shows today, wrap-up opens on the wrap-up day; on
  another day, on that day.

Wrap-up takes the whole open panel, in place of the columns, and shows
one step at a time. Tab or Enter goes to the next step, Shift+Tab back,
Esc leaves; what was sorted or written stays.

```
 ① Sort                                        ② Look                  ③ Write
┌────────────────────┬───────────────────────┐ ┌──────────────────┐    ┌──────────────────┐
│    PLAN  PC  PHONE │ 08:00–09:00 away      │ │        ◯         │    │ What was the best│
│ 08 ──              │ 09:00–10:30 VSCode    │ │ AidWalk ████ 3 h │    │ moment today?    │
│ 09 ──   ┌──┐       │ 10:30–11:15 Edge  ◂   │ │ people  ██ 1 h 20│    │ _                │
│ 10 ── ┌┐│VS│       │ 11:15–12:00 📱 WeChat │ │ drift   █   40 m │    │                  │
│ 11 ── └┘│Ed│  ┌──┐ │ ┄ 12:00–13:30 away ┄  │ │ longest  1 h 50  │    │ The one thing for│
│ 12 ──   └──┘  │We│ ├───────────────────────┤ └──────────────────┘    │ tomorrow?        │
│ ...           └──┘ │  ╭1╮  ╭2╮  ╭A╮  ╭S╮   │                         │ _                │
│                    │ \▓▓/ \░░/ \  / \▒▒/   │                         └──────────────────┘
│ (timeline synced   │ Aid  topdo body rest  │
│  with selection)   │ 3 h  40m   —    1 h   │
└────────────────────┴───────────────────────┘
```

### ① Sort

Step ① splits into two panes:

- **Left**, the day's timeline (`DayView`): the calendar's planned events, the
  PC's blocks, the phone's synced blocks (see [phone.md](phone.md#sync)), and
  the sorted `time.txt` sessions. Selecting a piece on the right highlights
  its time range on the left and scrolls it into view; clicking a block on
  the left selects its piece on the right; double-clicking the timeline cuts
  the piece at that minute.
- **Right**, the day's **pieces** above the **trays**, one per active project
  and one per area, drawn as **buckets**: a tapered pail with a lip, a hoop
  and a handle, its key under the handle. Sorting a piece into a bucket
  writes a session to `time.txt`, so the record of the day becomes true and
  the project cards' times with it.

A bucket fills with its colour to its share of the day: the minutes
sorted into it out of all the pieces' minutes. The level rises slowly,
as water settles. Under the bucket stand its name and its time. A
dragged piece over a bucket lights its outline.

**Pieces** come from the day's 15-minute slots ([activity.md](activity.md)),
the phone's synced blocks ([phone.md](phone.md)), the calendar's timed events
and the waking day (`day=08:00-23:00` by default):

1. Active blocks that **overlap** in time form one piece; abutting blocks of
   different apps stay separate pieces. A single app's continuous stretch
   longer than 2 hours splits where its dominant short window title changes
   (at slot boundaries).
2. The calendar's timed events cut active and away stretches at their start
   and end.
3. Phone blocks that fall outside PC activity form phone pieces (`📱`), so
   time on the phone doesn't disappear into `away`.
4. Within the waking day (`day=`, default `08:00` to `23:00`, capped at now
   on today), every gap of at least **15 minutes** without a block or session
   is an **away piece**, drawn hollow: morning before opening the laptop,
   dinner, a walk, a meeting. Outside the waking day (sleep hours), inactive
   time doesn't become an away piece, while active blocks and sessions still
   show.
5. A session already in `time.txt` cuts the pieces at its start and end. The
   part inside the session is sorted already and sits in its tray's colour.
6. Cuts (from `X`, `C`, or double-clicking the timeline) split any active,
   away or session piece at that minute.
7. A piece shorter than 5 minutes is left out: a session written to the
   minute leaves slivers of the 15-minute slots beside it.

**Trays:**

- the active projects, in the order of the project cards (gtd.md),
  under the keys **1** to **9**;
- the **areas** from the config file, in their order, under the home
  row keys **A S D F G H J K L**. The keys stay put from day to day,
  however the projects change.

**Keys:**

| Key | Does |
|---|---|
| ↑ ↓ | moves the highlight from piece to piece |
| Shift+↑ ↓ | widens the highlight over the next pieces |
| 1–9, A–L | sorts the highlighted pieces into that tray |
| X | splits the highlighted piece at its internal block starts, or in half (rounded to 15 min, or 5 min under 30 min) if it has none |
| C | opens an inline cut time on the highlighted piece (`←`/`→` by 15 min, `Shift+←`/`→` by 5 min, or type `HH:MM`, `Enter` cuts) |
| Delete | unsorts it: removes its session |
| Ctrl+Z | undoes the last sort, unsort or split |

With the mouse, drag a piece onto a tray, click a piece and then a tray, or
double-click the left timeline to cut at that time.

- A sort writes one line per contiguous stretch: selecting adjacent pieces
  and sorting them into the same tray writes one merged session line,
  `2026-11-28 10:00-11:30 +AidWalk` or `2026-11-28 19:00-20:10 @body`.
- Sorting a sorted piece again changes only the first `+word` or
  `@word` of its line. It never moves the times of a session the timer
  wrote.
- Cutting a sorted session splits its line in `time.txt` into two lines with
  the same tray.
- Nothing has to be sorted. What is left stays unsorted, and step ②
  says how much.

### ② Look

- One bar per tray, in its colour, largest first. A faint tick on each
  bar marks its average over the last 7 days. There are no targets and
  no scores.
- How much of the day is sorted, as an ensō (a brush circle) that closes
  as the share grows: `6 h 40 of 8 h sorted`.
- The longest piece sorted into one project.
- **Plan and day:** two thin strips across the hours the day used, the
  calendar's events above (in the accent colour, as the planned lane),
  the sorted pieces below (in their trays' colours). They show at a
  glance where the day kept to its plan and where it went elsewhere.

### ③ Write

A text area for the day's **journal**, under two prompts:

- a **question** that changes with the date: the config file's
  questions in turn, one a day (below);
- **The one thing for tomorrow.** Enter on this line also adds it to
  `todo.txt` as a todo planned for tomorrow (`today:` the next date,
  format.md rule 8), so tomorrow's plan starts with it.

**Ctrl+Enter** ends the pass: it saves the journal and marks the day
wrapped up. The `☾` goes away.

## The journal: one Markdown file a day

```
todo folder/
  todo.txt  ddl.txt  time.txt  projects.txt
  journal/
    2026-11-27.md
    2026-11-28.md
```

```markdown
# 2026-11-28 Saturday

## What was the best moment today?

The ablation finally ran through.

## The one thing for tomorrow

Write the discussion section.
```

1. **A file per day,** `journal/YYYY-MM-DD.md`. topdo creates it, with
   the date heading (`# 2026-11-28 Saturday`), the first time you write
   that day.
2. **topdo adds and never removes.** It appends the day's question as
   a `## ` heading below what is there, unless the file has it, and the
   one thing for tomorrow under its own heading. The file is yours to
   edit in any editor, at any length.
3. **A file that changed on disk** since the panel read it is merged
   line by line, as sync merges `todo.txt` (sync.md): both sides' lines
   are kept. Writes are atomic.
4. UTF-8, `\n` line endings, a final newline.

## time.txt: areas beside projects

`time.txt` rule 5 (timer.md) becomes: **the session's tray is its first
`+word` or `@word`.** A session with `@body` belongs to the area
`body`.

- An area session counts in the today column's summary, under the
  projects, and in wrap-up. It is not a project: it has no card, and
  the project cards don't count it.
- Any `@word` counts, whether or not the config file lists it, so no
  line goes unseen. The config file only decides which trays wrap-up
  shows.
- Wherever `time.txt` takes a `+Project` (the TIME section,
  `topdo timer add`, `topdo timer start`), it takes an `@area` too.
- An area's colour comes from its name, as a project's does.

## The config file

Five keys in `~/.config/topdo/topdo.conf`
([user-manual.md](../user-manual.md#configure-topdo)):

```ini
# When the badge starts offering the wrap-up, as HH:MM. Default 22:00.
wrapup=22:00
# The waking day to cover with away pieces, as HH:MM-HH:MM. Default 08:00-23:00.
day=08:00-23:00
# The areas, as trays in wrap-up, in this order. Words without spaces.
# Default: chores learning people body rest drift
areas=杂务 学习 人 身体 休息 漂
# The journal's questions, one a day in turn, separated by |.
# Default: What was the best moment today?|What surprised you?|What would you do differently?
questions=今天哪一刻最好？|今天什么让你意外？|如果重来，你会怎么做？
# The heading of the one thing for tomorrow. Default: The one thing for tomorrow
tomorrow=明天最想做成的一件事
```

- The panel has no settings dialog for them: the file is the interface,
  and the dotfiles carry it.
- At most nine areas get a key; more show as trays you can drag onto.
- The question of a day is the one at the day's number (days since
  1970-01-01) modulo the number of questions, so a day keeps its
  question when you open wrap-up again.
- **rest** and **drift** are apart on purpose: rest is time you chose
  to stop, drift is time that slipped away. Telling them apart is most
  of what an evening look back can teach.

## Sync

The journal syncs, as `todo.txt` does (sync.md), one file at a time:

- The Worker keeps the files under `journal/`, as on the device. `GET
  /journal/` lists them, one `name version` line each;
  `GET` and `PUT /journal/2026-11-28.md` work as for `/todo.txt`. Any
  other name under `journal/` is refused.
- A sync takes the list, and syncs every file that is on either side,
  with the same three-way line merge. A file whose server version and
  local text both equal its base is skipped, so a year of journals
  costs one request, not 365.
- Each file keeps its base in `~/.local/state/topdo/journal/`: its text
  as `2026-11-28-base.txt` and its version as `2026-11-28-version`.
- `topdo sync` syncs the journal after the other files; the widget at
  start, a few seconds after a day's file changes, and every minute.
- A Worker deployed before wrap-up answers 404 for `/journal/`; the sync
  says to deploy it again.
- The Worker has to be deployed again.

## The look

- The rest of the panel dims; wrap-up uses the theme's colours (Plasma
  or paper) and nothing louder.
- One step on screen at a time; steps cross-fade over
  `Kirigami.Units.longDuration`.
- No warning colours and no judging words. Drift is drawn like every
  other tray.

## Where the logic lives

```
src/core/timelog.h      the tray of a session: first +word or @word
src/core/merge.h        the line merge, reused for the journal
        |
src/store/              journalFilePath(dir, date); load, append, save with
        |               merge; the wrapped-up date in ~/.local/state/topdo/;
        |               configuredWrapUpTime, configuredAreas,
        |               configuredQuestions
src/activity/pieces.h   pieces from the day's slots and sessions (pure)
src/sync/, worker/      the journal folder as synced files
        |
src/qml/                WrapUpModel: pieces, trays, sort and unsort, the
        |               day's sums, the journal text
plasmoid/               WrapUp.qml with its three steps; the ☾ on the badge
```

- `pieces` takes the slots, the sessions and `now`, and never reads the
  clock. Property tests: the pieces never overlap; together with the
  inactive slots they cover the day up to now; a sort changes only its
  own line of `time.txt`.
- The wrapped-up date lives on the device, as the review date does
  (gtd.md): it isn't part of the record.

## Rejected options

| Option | Why not |
|---|---|
| Sorted time in a file of its own | It is the same thing as a session; two files would count the same hour twice |
| Areas as `+projects` | They would show as project cards and in the project lists |
| Areas added in the panel | A settings UI for a list that changes once a year; the config file does it |
| A one-line journal in `journal.txt` | A day doesn't fit in one line |
| Wrap-up opens on its own at 22:00 | It would interrupt; the `☾` invites instead |
| A score for the day | Turns a look back into an exam |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Sorting a piece writes a session to `time.txt` | A separate record of sorted time: the same hour twice |
| Areas as `@word` sessions, listed in the config file | `+words`: they would become projects |
| One Markdown file a day in `journal/` | One line a day in `journal.txt`: too short |
| Wrap-up time and areas in `topdo.conf` | Settings in the panel |
