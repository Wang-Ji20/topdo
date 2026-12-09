# Architecture

topdo is a set of layers around one todo file. Stable layers sit at the top;
each layer may use only the layers above it.

```
docs/design/format.md   the todo file format: the contract
        |
src/core/               parse, edit and render a todo file; pure functions
        |
src/store/              read and write the file on disk, read the config
        |
        |   src/calendar/  today's events: pure day rules, read from Akonadi
        |   src/activity/  how the day went: blocks from ActivityWatch
        |   src/sync/      sync the todo file with the server on Cloudflare
        |       |
        +-- src/qml/    exposes the store, the calendar and the activity to QML
        +-- src/cli/    the `topdo` command (uses sync)
        +-- src/mcp/    `topdo mcp`: tools for AI assistants
        +-- src/web/    the web page's bridge into core: JSON in, JSON out
plasmoid/               the badge and popup in the top bar (QML)
```

`android/` builds the phone app from the same `core`, `store`,
`activity`, `calendar` (reading Android's calendar), `sync` and `qml`
(without KWin's blur); see [design/phone.md](design/phone.md).

Apart from the layers, `worker/` holds the sync server: a Cloudflare
Worker in JavaScript that stores one `todo.txt` in R2 and writes it only
over the version the writer last read. It knows nothing of the format;
the devices merge. See [design/sync.md](design/sync.md).

## Layers

**core** turns text into a `Document` and back, and applies edits to a
`Document`. It does no I/O and holds no state, so tests can call it
directly. Its central rule: rendering an unchanged document gives back
every line as it was written.

A `Document` is the file's text as a list of lines, without line endings.
Rendering joins them with `\n` and adds a final newline:

```
file:   "(A) a\r\nx 2026-11-20 b"
lines:  "(A) a", "x 2026-11-20 b"
file:   "(A) a\nx 2026-11-20 b\n"     (written back)
```

`findTodos` reads a `Document` line by line and returns a `TodoList`: the
sections (one per `+project`) and the todos, each todo pointing at its
line, its parent todo (by `id:`/`p:` tags), its section and its priority. It applies the line rules of
[design/format.md](design/format.md) and nothing more.

Edits are plain functions from a `Document` to the edited copy:

| Function | Changes |
|---|---|
| `setDone(document, todo, done, today)` | writes or removes `x <today> `; moves a priority to `pri:` and back |
| `merge3(base, local, remote)` | merges two edited copies line by line, keeping both versions of a line changed on both sides; see [design/sync.md](design/sync.md) |
| `setText(document, todo, text)` | the text after the priority and the dates |
| `removeTodo(document, todo)` | deletes the todo's line and its subtasks' lines |
| `restoreBlock(document, block)` | puts back lines that `todoBlock(document, todo)` named before a removal |
| `addTodo(document, text, project)` | appends the text, with ` +project` if given |
| `editTodos(document, numbers, edit)` | applies an edit to the todos that `topdo list` numbers name, highest first; fails on a number that names no todo |
| `addSubtask(document, todo, text)` | inserts `text p:ID` after the todo's last subtask, giving it an `id:` |
| `setPlanned(document, todo, day)` | writes or moves a `today:` tag, or with no day removes them |
| `moveTodo(document, todo, place)` | moves the todo's block of lines to a `Place`: a parent or a group, and a todo to go right before or right after; rewrites its `p:` tag or project. `movedLine` says where it lands |

`todo` is an index into what `findTodos` returns for the same
document.

Small functions in `query.h` decide what the widget shows:
`filterTodos` (the todos the panel lists for a filter text, each under its
parent), `shownTags` (the small tags beside a title), `nextTodo` (the
todo on the badge: late, then due today, then the first open one),
`depthOf` (how deep a subtask is nested), `dayTodos` (the todos the today
column lists: planned for today, then due today), `doneCounts` (todos done
per day, for the done dots), and `milestonesOf` and
`subtasksOf` (a project's milestones and their steps), `nudgedPlace` (the
`Place` an Alt+arrow key moves a todo to, among the shown todos), `dropPlace`
(the `Place` and level of a todo dragged over a row); `listLines` prints
the list as `topdo list` does, for the CLI and the MCP server. The rules for where each edit acts are in
[design/format.md](design/format.md), rules 12 to 16. The line rules that
both `findTodos` and the edits use live in one place, `todoline.h`.

`gtd.h` sorts the todos into the lists of GTD ([design/gtd.md](design/gtd.md)):
`inboxTodos`, `waitingTodos`, `somedayTodos`, `nextActionOf` (a project's
next action), `nextActions`, `isStalled` and `isSomedayProject` for a
project, and `progressOf` and `doneWeeksOf` for its card. `renameProject`
in `edits.h` renames a project on every line of a document, todo.txt or
ddl.txt. `isActionable` in `todos.h` says whether an open todo is one to
act on, neither `@waiting`, `@someday` nor later; `isLater` whether its
start date `t:` is still to come ([design/recurring.md](design/recurring.md)).
Both take today's date, so the lists change with the day while the
todos stay pure values.

`listrows.h` says what each row of the todo column shows, for the
panel's `TodoModel` and later the web page's bridge
([design/web.md](design/web.md)): `rowShown` (a row's title, tags,
priority, dates, depth and folding in a view), `viewNamed` (the view a
name such as `inbox` or `+Work` stands for) and `textIn` (the text a todo
added in a view is written as).

`recurring.h` holds the repeats of `rec:` tags
([design/recurring.md](design/recurring.md)): `parseRepeat`, `stepped` and
`nextDate` for the dates, and `repeatedLine`, the copy that `setDone`
writes right after a repeating todo's block when it ticks it.

`shorthand.h` turns date shorthands into dates
([design/input-line.md](design/input-line.md)): `shorthandDate` reads one
value, `expandDates` writes the dates into a todo's text before the
frontends add or edit it.

`completion.h` helps the panel's input line
([design/completion.md](design/completion.md)): `completions` finds the
`+project` and `@context` words a typed word can complete to, and
`readInput` reads a typed line as Enter would write it, for the preview.

`timelog.h` reads and edits `time.txt`, the timer's sessions
([design/timer.md](design/timer.md)): `findSessions`, `runningSession`,
`sessionPieces` (every session cut into its days, a running one up to
now), the sums `minutesIn` and `timePerProject`, `overlappingSessions`,
and the edits `startTimer`, `stopTimer`, `addSession`, `setSession` and
`removeSession`, and `setSessionTray`, which sorts a session into another
project or area. It takes `now` as an argument and never reads the clock.

`wrapup.h` holds wrap-up's clock rules ([design/wrapup.md](design/wrapup.md)):
`isNight`, `wrapUpDay` (a night belongs to the day it began on) and
`questionOf`, the journal's question of a day.

`outcomes.h` reads and edits `projects.txt`, one outcome line per project
([design/project-page.md](design/project-page.md)): `findOutcomes`,
`outcomeOf`, `unreadableOutcomeLines` and the edit `setOutcome`.
`renameProject` renames a project there too.

**store** owns the file on disk and the config file. It holds no state:

| Function | Does |
|---|---|
| `load(path)` | reads the todo file; a missing file reads as an empty document |
| `save(path, document)` | writes it atomically (`QSaveFile`), creating the folder; a new `todo.txt` also gets the `README.md` manual beside it |
| `update(path, change)` | `load`, apply an edit from core, `save` if it succeeded and changed anything |
| `configuredDir(configFile)` | the todo folder from `~/.config/topdo/topdo.conf` |
| `configuredTheme(configFile)` | the panel's theme from the same file: `plasma` or `paper` |
| `configuredWrapUpTime`, `configuredAreas`, `configuredQuestions`, `configuredTomorrowPrompt` | wrap-up's start, areas and journal prompts from the same file ([design/wrapup.md](design/wrapup.md)) |
| `journalDirPath(dir)`, `journalFilePath(journalDir, day)`, `saveJournal(path, base, edited)` | a day's journal, `journal/2026-11-28.md`; the save merges with what changed on disk since `base` (`merge3`). `journal.h` in core adds its heading and sections |
| `deadlineFilePath(dir)` | `ddl.txt` in the todo folder, read and written with `load`, `save` and `update` like the todo file; `deadlines.h` in core reads its lines and edits them (see [design/deadlines.md](design/deadlines.md)) |
| `timeFilePath(dir)` | `time.txt` in the todo folder, read and written the same way; `timelog.h` in core reads its sessions and edits them (see [design/timer.md](design/timer.md)) |
| `projectsFilePath(dir)` | `projects.txt` in the todo folder, read and written the same way; `outcomes.h` in core reads the outcomes and edits them (see [design/project-page.md](design/project-page.md)) |
| `loadReviewDate(path)`, `saveReviewDate(path, day)` | the day of the last weekly review in `~/.local/state/topdo/review` ([design/gtd.md](design/gtd.md)), and the same way the last day wrapped up in `defaultWrapUpFile()` |
| `loadFolds(path)`, `saveFolds(path, folds)` | the todo column's folds in `~/.local/state/topdo/folds`; `folds.h` in core parses and writes the file and applies folds to the rows (`foldedRows`) |

Because `update` reads the file again for every edit, an edit made
elsewhere in the meantime (a text editor, a sync tool) is kept, not
overwritten. Operations that can fail return `std::expected` with a message
that names the file.

**calendar** reads the day's events. `day.h` is pure, like core: an
`Event` value (with its location, calendar and the calendar's colour),
`happensOn`, `sortedDay`, `nextEvent`, `isNear`, `countdown`, and
`foldedTimeline`, which folds a day's empty hours (see
[design/calendar.md](design/calendar.md)). `Calendar` (on the desktop `akonadicalendar.cpp`) reads every
calendar in Akonadi, the KDE service that also syncs Google calendars,
read-only, and signals when they change. Only
the QML plugin uses this layer; core, store, the CLI and the MCP server
don't depend on it.

**activity** shows how the day really went, from ActivityWatch (see
[design/activity.md](design/activity.md)). `activity.h` is pure: the
browser buckets in the server's bucket list (`webBuckets`), the query
for a day (`dayQuery`), the server's answer as `Span`s (`parseReply`),
the phone's usage records as `Span`s (`usageSpans`, see
[design/phone.md](design/phone.md#activity-androids-usage-access)),
and the rules that turn spans into `ActivityBlock`s and `AppTime`s.
`ActivityWatch` asks the local server for its buckets, posts the query,
and signals when the answer arrives. On the phone `AndroidUsage` offers
the same calls and reads Android's usage records instead;
`activitysource.h` names whichever the platform has `ActivitySource`,
which the models hold. `wrapuppieces.h`, pure too and
built on core's `timelog.h`, cuts a day into wrap-up's pieces
(`wrapUpPieces`): the blocks merged, the long gaps between them, and the
sessions of `time.txt` ([design/wrapup.md](design/wrapup.md)). Like
calendar, only the QML plugin uses it.

**sync** syncs the todo file with the sync server (see
[design/sync.md](design/sync.md)). `SyncClient` fetches the server's file,
merges it with core's `merge3()` and the last agreed version, saves the
result through the store's `update()`, and sends it back over the version
it fetched, starting again if another device wrote in between.
`JournalSync` asks the server for its list of journal days and runs a
`SyncClient` for every day that changed on either side
([design/wrapup.md](design/wrapup.md#sync)).
`syncstate.h` keeps the last agreed version in `~/.local/state/topdo/`
and reads the token file. The CLI and the QML plugin use this layer.

**Frontends** translate between their world and the store, and hold no
logic of their own:

- `qml` is the QML module `io.github.wangji20.topdo` that the plasmoid
  imports. `TodoModel` lists the todos the panel shows (after
  `filterTodos`), with each todo's number, title, text, the text an edit shows, done state,
  depth, section, due date, tags, whether it is planned for today, and a
  later todo's start date and repeat as roles, and what the badge and
  the today column need as properties, among them `plans`, the planned
  todos of yesterday, today and tomorrow, for the column's good night. `showLater` shows the later todos
  and `showEarlierDone` the earlier done ones (`viewTodos` leaves them
  out otherwise, as its `Shown` says). A timer refreshes the list
  and the counts just after midnight, since later todos, plans and late
  counts follow the date. Its `add`, `setDone`, `setText`, `togglePlanned` and `remove` go through the
  store's `update`, taking todo numbers as `topdo list` shows them; a
  number that no longer names a todo changes nothing. `move` (the
  Alt+arrow keys) and `drop` (a drag; `dropDepth` for the drop line) move
  a todo and return the row it lands on. `fold`, `unfold` and
  `setGroupFolded` fold the list (see `folds.h`); `view` narrows it to
  one project or a GTD list (`View` in `gtd.h`), so the project column
  reuses the todo column's list; a folded group shows as
  one row whose `groupLine` role is set. An edit changes only the rows
  that differ, so the view keeps its scroll position. `DeadlineModel`
  lists `ddl.txt` the same way, nearest first, with the 3 nearest as a
  property for the today column at rest and every upcoming one, with its
  day, for the open column's month and agenda. `ProjectModel`
  offers the project column a card per active project (its outcome from
  `projects.txt`, which it watches and edits, progress, done
  per week, next action, the nearest deadline from `DeadlineModel` and
  the pace it needs, and, with `trackTime`, the time spent on it today and
  this week from the window titles ActivityWatch saw), the sizes of the
  GTD lists, and renaming a project in todo.txt and ddl.txt.
  `TimerModel` reads `time.txt`: the running session for the badge, the
  shown day's pieces as rows with the time per project, a project's
  minutes over a range of days, and `start`, `stop`, `toggle`, `add`,
  `change`, `remove` and `undo` through the store. Bound to today's
  ActivityWatch blocks, it offers where a forgotten timer should end
  (`awaySince`, `stopAtAway`). Its clock checks for a new minute every 10
  seconds.
  `TodayModel` offers today's events from `Calendar`, the next
  one, whether it is near, its countdown, and the first event of the
  coming days. For the open column it holds a shown day (today until stepped): its events,
  folded timeline, month and 7-day agenda, and its blocks and time per
  app from `ActivityWatch`; the timer's sessions of the shown day, bound
  from `TimerModel.busy`, make their hours busy too. A clock moves on, and asks ActivityWatch
  about today again, every 30 seconds.
  `WrapUpModel` holds the evening wrap-up ([design/wrapup.md](design/wrapup.md)):
  whether it is night, the wrap-up day, and whether that day is wrapped
  up, from core's `wrapup.h` and the store's wrap-up file; its clock
  moves on every 30 seconds. For the shown day it reads and watches
  `time.txt`, cuts the day into pieces from the blocks QML hands it
  (`TodayModel.activity`), offers the trays (the projects QML hands it,
  then the config file's areas), and `sort`, `unsort`, `split` and
  `undo` write sessions through the store. Undo remembers lines, not
  files, so an edit made elsewhere in between stays. It offers the shown
  day's journal with its question's section, and `saveJournal` and
  `addTomorrow` write it through the store's merging save. The today column's good night reads it,
  with a second `TimerModel` on the wrap-up day for that day's sum.
  `Config` offers the config file's `theme` to the panel's `Style`.
  `Sync` runs a `SyncClient` for one of the widget's files, or with
  `journal` a `JournalSync` for the journal's folder, at start, a few
  seconds after the file changes and every minute, and offers its state
  to the badge.
  `WindowEffects` asks KWin to blur behind the panel.
- `web` is the web page's bridge ([design/web.md](design/web.md)).
  `answer()` takes a JSON request and returns a JSON answer: `listView`
  (a view's rows, from `rowShown`), `applyEdit` (an edit of the file's
  text) and `merge`. It uses `core` alone, not the store: the page keeps
  the file in the browser and passes its text in. The golden files in
  `tests/data/web/` fix every answer.
- `cli` maps command-line arguments to store calls.
- `mcp` maps MCP tool calls (JSON-RPC over standard input and output) to
  store calls; see [design/mcp.md](design/mcp.md).

One executable holds both the CLI and the MCP server: `src/main.cpp`
hands `topdo mcp ...` to `runMcp` and every other command line to
`runCli`, so neither frontend includes the other.

The frontends never use each other, so each one can change without
touching the rest.

## How an edit flows

Ticking off a todo in the popup:

```
plasmoid  --click-->  qml model  --update(path, setDone)-->  store
store: read file -> core.parse -> core.setDone -> core.render -> atomic write
file changed on disk  -->  qml model reloads  -->  plasmoid redraws
```

The qml model watches the file, so edits from anywhere (the popup, the CLI,
a text editor) reach the popup the same way. It watches the folder as well
as the file: an atomic save, by topdo or by an editor, replaces the file,
which ends a watch on the old one.

The CLI and the MCP server follow the same path from `store` down.

Every layer above exists; see [../PLAN.md](../PLAN.md) for current work.
