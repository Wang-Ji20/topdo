# The project column as a GTD system

Status: Decided, 2026-11-26. Replaces the open project column of
[project-today.md](project-today.md#project).

The project column shows one project's milestones and steps: a todo
list filtered by `+project`, read-only apart from ticking. This design
turns it into a working system after **GTD** (Getting Things Done, David
Allen's method): everything you have to do sits in one of a few lists,
each project always has a next action, and a weekly review keeps the
lists true. You can edit every list in place.

## GTD in todo.txt

GTD needs five lists. Each one is a rule over the todo file, so every
todo.txt app sees the same lists and nothing is stored twice.

| List | Holds | In todo.txt |
|---|---|---|
| **Inbox** | what you wrote down and haven't sorted yet | an open top-level todo with no `+project` and no `@context` |
| **Projects** | outcomes that take more than one step | `+Project`: its top-level todos are milestones, their subtasks steps (project-today.md) |
| **Next actions** | the one thing to do next, per project, and single tasks | see below |
| **Waiting for** | what someone else has to do | `@waiting`, with an optional follow-up date `wait:YYYY-MM-DD` |
| **Someday/Maybe** | what you might do, not now | `@someday` |

```
Reply from Prof. Li +AidWalk @waiting wait:2026-12-01
Learn Rust @someday
Run ablation +AidWalk @computer
Buy a lamp                              <- inbox: no project, no context
Call the bank @phone                    <- a single next action
```

`@waiting` and `@someday` are the todo.txt community's usual words for
these lists, so other apps can filter them too. The rules are in
[format.md](format.md#gtd-lists), rules 18 to 20. A later todo, one whose
start date `t:` hasn't come, is in none of the lists
([recurring.md](recurring.md)).

### Next actions

A todo is a **next action** if it is open, neither `@waiting` nor
`@someday`, and one of:

- in a project, the current milestone (its first open top-level todo
  that isn't `@waiting` or `@someday`) if it has no open steps; otherwise
  its first step that isn't `@waiting` or `@someday`, found the same way
  down that step's own subtasks;
- a top-level todo without a project that has a context, a single task
  that has been sorted, or its first such subtask, the same way.

If the current milestone has open steps and all of them wait, the
project has no next action.

A project with open todos but no next action, because everything left is
waiting, is **stalled**. The review lists stalled projects first.

A project whose open todos are all `@someday` is a **someday project**:
it shows under Someday/Maybe, not among the active projects.

## The column at rest

```
□ 02 PROJECT
THIS WEEK · 11 h 40
┌──────────────┬───────────┐
│ AidWalk      │ topdo     │
│              │     2h 30 │
│              ├─────┬─────┤
│              │Ths  │Blog │
│        4h 10 │1h20 │  —  │
└──────────────┴─────┴─────┘
───────────────────────────
INBOX 3 · NEXT 7 · WAITING 2 · SOMEDAY 1
review 8 days ago
```

- A squarified treemap fills the space above the footer, one tile per
  active project (up to 12, most weekly time first): tile area grows
  with this week's time (from the timer, or the ActivityWatch guess
  with `~`), with a floor weight so zero-time projects stay readable.
  Each timed tile is shaded in its project colour; a running timer
  highlights its border with `▶`. Clicking a tile opens the column
  straight into that project.
- Pinned to the bottom under a hairline: the sizes of the GTD lists
  (waiting todos past their follow-up date in the warning colour) and
  how long ago the last weekly review was (in the warning colour after
  7 days).

## The open column

A row of views across the top of the column; **Page Down** and **Page
Up** step through them, as they step the day in the today column.

```
 PROJECTS · NEXT · WAITING · SOMEDAY · INBOX · REVIEW
```

Every view except Projects and Review is a todo list that works like
the todo column: the input line filters or adds, and every key of the
todo column (Enter ticks, Ctrl+E edits, Shift+Enter adds a subtask,
Alt+arrows move, Shift+Delete removes, Ctrl+Z undoes) works the same.
They differ in which todos they list, how they group them, and what a
new todo gets:

| View | Lists | Grouped by | A new todo gets |
|---|---|---|---|
| Next | the next actions | context | nothing: type `@context` or `+Project` |
| Waiting | `@waiting` todos, past follow-up first | project | ` @waiting` |
| Someday | `@someday` todos, and someday projects | project | ` @someday` |
| Inbox | the inbox | none | nothing |
| a project | the project's todos, as the todo column groups them | milestone | ` +Project` (format.md rule 13) |

### Projects

One card per active project, the nearest deadline first, then by latest
progress:

```
 AidWalk                                   CVPR in 12 days
 ▕██████████████░░░░░▏ 23/31     8 left · 0.7 a day to make it
 ▁▂▅▃▇▆▄█  last progress 2 days ago        4 h 10 this week
 NEXT  Run ablation   @computer

 topdo                                                  —
 ▕███████░░░░░░░░░░░▏ 12/40              stalled: all waiting
 ...
```

- **Progress:** done todos of the project, at any depth, out of all.
- **Deadline:** the nearest open deadline that names the project, as
  the today column counts it. With a deadline, the pace it needs: the
  open todos divided by the days left, `0.7 a day`.
- **Progress over time:** a bar per week for the last 8 weeks, the
  number of the project's todos done that week (completion dates, as
  the done dots count them), and the days since the last one.
- **Time spent:** today, this week and in all, from the timer's
  sessions ([timer.md](timer.md#the-cards)). A project without a session
  shows a guess from ActivityWatch instead, `~4 h 10 this week, from
  window titles`: the active time of blocks whose window title contains
  the project's name, ignoring case (`CVPR2027_AidWalk - Overleaf`
  counts for `AidWalk`). Without either the line is left out.
- **Next action**, or `stalled` in the warning colour. A project whose
  open todos are all later shows `LATER` and the one that starts first,
  `Plan trip · Sun 6 Dec`, instead of an empty `NEXT`.

Keys on the cards:

| Key | Does |
|---|---|
| ↑ ↓ | moves the highlight |
| Enter | opens the project: its view, a todo list as in the table above |
| Esc | in a project, back to the cards |
| Ctrl+E | renames the project: the input line holds `+Name`; Enter writes the new name |
| Ctrl+D | sets a deadline: the input line holds ` +Name`; type `12-08 CVPR` before it, Enter adds it to `ddl.txt` |
| Ctrl+I | writes the project's outcome to `projects.txt` ([project-page.md](project-page.md)) |
| Ctrl+S | starts the timer on the project, or stops it ([timer.md](timer.md)) |
| typing, Enter | a new project: opens the empty view of that name; its first todo creates it |

A **rename** replaces the project word `+Old` with `+New` on every line
of `todo.txt`, `ddl.txt` and `projects.txt` that has it, done lines included, and
changes nothing else (format.md rule 12). A name that is already
another project merges the two.

### Clarifying

Two keys sort the highlighted todo, in every todo list of the panel
(the todo column included):

| Key | Does |
|---|---|
| Ctrl+W | adds or removes `@waiting` |
| Ctrl+M | adds or removes `@someday` ("maybe") |

Giving a todo a project or a context is an edit: Ctrl+E, then type
`+AidWalk` or `@phone`. A todo with either leaves the inbox.

### Weekly review

A checklist, one step at a time; Enter on a step opens its list, Esc
comes back:

```
 WEEKLY REVIEW                       last: 2026-11-18, 8 days ago
 1 ✓ Empty the inbox                 0 left
 2 ○ Every project has a next action 1 stalled: topdo
 3 ○ Follow up what you wait for     1 past its date
 4 ○ Look through Someday/Maybe      6 todos
   Mark the review done   Ctrl+Enter
```

- A step's tick is computed, not stored: step 1 is done when the inbox
  is empty, step 2 when no project is stalled, step 3 when nothing is
  past its follow-up date. Step 4 is ticked once its list was opened in
  this review.
- **Ctrl+Enter** marks the review done today. The date lives on this
  device in `~/.local/state/topdo/review`, beside the folds: it isn't
  part of the todo list, and other todo.txt apps have no use for it.

## Where the logic lives

- `core`: which list a todo is in, the next actions, stalled and
  someday projects, a project's progress and done todos per week, and
  the rename and `@waiting`/`@someday` edits. Pure functions, with
  property tests (a rename changes only lines with the old word).
- `store`: the review date.
- `qml`: `TodoModel` gains a view (all, inbox, next, waiting, someday,
  or one project), so every list reuses the todo column's QML and keys.
  `ProjectModel` offers the cards. Time per project comes from its own
  ActivityWatch query for the week so far, every 5 minutes: the window
  records whose title names the project.

## Rejected options

| Option | Why not |
|---|---|
| `status:waiting` and `status:someday` tags | Other todo.txt apps show tags as plain text; the community writes `@waiting` and `@someday` |
| An `@inbox` context for the inbox | You would have to type it on every capture; an unsorted todo is plainly one without a project or context |
| A separate file per list | Moving between lists would move lines between files; one file keeps every edit on one line |
| Store the review date in todo.txt | It isn't a todo; other apps would list it |
| Next action marked by hand (`@next`) | It goes stale as steps get done; the first open step can be computed |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| GTD lists as rules over todo.txt with `@waiting`, `@someday`, `wait:` | `status:` tags: other apps don't recognise them |
| Next action computed: the current milestone's first open step | `@next` by hand: goes stale |
| Every list is the todo column's list with another view | A separate editor per list: the keys would drift apart |
| Review date on the device | In todo.txt: not a todo |
