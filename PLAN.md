# Plan

Current work. Tick items as they land; see [ROADMAP.md](ROADMAP.md) for the
long term.

## Milestone 1: core and store

- [x] Repository skeleton: AGENTS.md, build presets, lint configs, docs.
- [x] Decide the todo file format:
      [docs/design/format.md](docs/design/format.md).
- [x] Install the build dependencies (see
      [docs/user-manual.md](docs/user-manual.md)).
- [x] `core`: split a file into lines and join it back, with the round-trip
      property test and the random-file generator.
- [x] `core`: find the todos, subtasks, sections and due dates in the lines.
- [x] `core`: edits (add, toggle, edit text, remove).
- [x] `store`: load, atomic save, update that starts from the file on disk,
      and the config file.

## Milestone 2: command line

- [x] Decide the command design: [docs/design/cli.md](docs/design/cli.md).
- [x] `topdo list` and `topdo path`.
- [x] `topdo add`, `done`, `undone`, `edit`, `rm`.

## Milestone 3: Plasma widget

- [x] Decide the widget design: [docs/design/widget.md](docs/design/widget.md).
- [x] Experiment: our own glass frame on a Plasma popup (works in
      plasmoidviewer; see docs/design/widget.md).
- [x] Check in the real top bar: the panel opens under the badge.
- [x] `core`: which todos the panel lists, and the badge's next todo.
- [x] `qml`: a list model over the store that watches the todo file.
- [x] The badge: next todo, open and late counts, at the screen's centre.
- [x] The overview: three columns, project and today as stubs.
- [x] The open todo column: input line, filtering, keys.
- [x] Install and placement through the dotfiles (clone of `main` once it exists).
- [x] The badge stays centred with a second screen left of the bar's.
- [x] Subtasks: `core` edit, `topdo add --under`, Shift+Enter in the panel.
- [x] Remove with Shift+Backspace too; Ctrl+Z puts removed todos back.
- [x] The todo file is a todo.txt file (docs/design/format.md), with a manual in the folder.
- [x] Check the badge centring and the new keys in the real top bar.

## Milestone 4: MCP server

- [x] Decide the design: [docs/design/mcp.md](docs/design/mcp.md).
- [x] `topdo mcp`: the six tools over stdio.

## Milestone 5: project and today

- [x] Decide the data sources: [docs/design/project-today.md](docs/design/project-today.md).
- [x] Project: `core` query for a project's milestones and steps; the column; choosing the project.
- [x] Today: install the calendar development packages (maintainer's approval).
- [x] Today: `src/calendar/` reads today's events from Akonadi; the column; the next event on the badge.
- [x] Check the project and today columns in the real top bar.

## Milestone 6: how the day really went

- [x] Decide the design: [docs/design/activity.md](docs/design/activity.md).
- [x] `src/activity/`: blocks from ActivityWatch's records, and the client.
- [x] Today, open: the day as planned and as it happened, and a summary.
- [x] A paper theme (pale yellow paper, blue-black ink), set by `theme=` in topdo.conf.
- [x] Check the open today column and the paper theme in the real top bar.

## Milestone 7: sync through Cloudflare

- [x] Decide the design: [docs/design/sync.md](docs/design/sync.md); no
      end-to-end encryption for now.
- [x] `core`: `merge3()` with its property tests.
- [x] `worker/`: the Worker and its tests.
- [x] Deploy the Worker with `wrangler` to the maintainer's account; an R2
      bucket and the token as a Worker secret.
- [x] `src/sync/`: the client and the base file; `topdo sync`.
- [x] The widget syncs at start, after edits and every minute; the badge
      shows when it is offline.
- [x] Two desktops (or a desktop and a script) editing at once lose nothing.

## Milestone 8: phone

- [x] Decide the design: [docs/design/phone.md](docs/design/phone.md).
- [x] Install the tools: Android SDK and NDK, JDK 17, Qt 6.12 for Android, `adb`.
- [x] Spike: core, store and sync build for Android into a first app (setup,
      list, add, tick, sync).
- [x] On the phone, against the deployed Worker: atomic save in the app's
      storage works, edits meet the desktop's.
- [x] `Style.qml` without Kirigami: colours and unit as properties.
- [x] The app: the three columns as tabs, the paper theme, sync; touch as phone.md decides.
- [x] Today on the phone: Android's calendar, the today column read with touch.
- [x] Activity on the phone from Android's usage access (phone.md, "Activity"):
      `usageSpans()`, `UsageReader`, `AndroidUsage`; the today column.
- [x] The home-screen badge (a Java `AppWidgetProvider`).
- [ ] Install on the phone and use it for a week.

## Milestone 9: friendlier todo and today columns

- [x] An edit keeps the todo list where it is scrolled.
- [x] Decide the designs: moving todos (format.md rule 15, widget.md
      "Moving todos"), the plan for today (format.md rule 8) and the done
      dots (project-today.md).
- [x] `core`: `moveTodo()` with its property tests.
- [x] The todo column: Alt+↑ ↓ ← → move the highlighted todo.
- [x] The todo column: drag a todo, outliner style.
- [x] Plan for today: `core` edit, Ctrl+T, the day's todos in the today column.
- [x] Done dots: `core` counts per day, the grid in the open today column.
- [x] Check dragging, the plan and the dots in the real top bar.

## Milestone 10: a clearer today column, folding, deadlines

- [x] ActivityWatch: up to two apps per slot, overlapping blocks side by side.
- [x] ActivityWatch: a colour per app, from the theme, the summary bars as legend.
- [x] ActivityWatch: a video in a player or an audible browser tab counts as present.
- [x] The today column at rest: the date and the time.
- [x] The todo column: fold groups and subtasks.
- [x] Deadlines: `ddl.txt` in the todo folder, entered in the panel, the
      nearest on the today column at rest.
- [x] Decide the date shorthands: [docs/design/input-line.md](docs/design/input-line.md).
- [x] Date shorthands (`due:fri`, `due:12-08`, `due:+3d`): `core`
      `expandDates()`, the input line and `topdo add`/`edit`.
- [x] Decide completion and the preview:
      [docs/design/completion.md](docs/design/completion.md).
- [x] `core`: `completions()` and `readInput()`, with property tests.
- [x] The input line: Tab completes `+projects` and `@contexts`; the
      preview line under it.
- [x] The deadline input: completion and the preview of its date.
- [x] Deploy the Worker again (`npx wrangler deploy` in `worker/`), so that
      ddl.txt syncs.
- [x] Check the today column, folding and deadlines in the real top bar.
- [x] The todo column: Page Up and Page Down move the highlight a page.
- [x] Decide weekly and monthly deadlines: deadlines.md, rule 4.
- [x] Deadlines: `rec:` steps in `core`; date shorthands in the deadline input.
- [x] Decide the key sheet: widget.md, "The key sheet".
- [x] `?` on an empty input shows every key, grouped (plain, Ctrl, Alt,
      Shift); the hint line keeps the most used ones.

## Milestone 11: the today column as a calendar

- [x] Decide the design: [docs/design/calendar.md](docs/design/calendar.md).
- [x] The strip at rest: ticks and start times.
- [x] `src/calendar/`: the folded timeline; location, calendar and colour of an event.
- [x] `TodayModel`: a shown day, the month's marks, the 7-day agenda.
- [x] The open column: Page Up, Page Down and Esc; the folded timeline.
- [x] The open column: the month and the agenda; events in their calendar's colour.
- [x] At rest: the next event of the coming days when today has none left.
- [x] Check the calendar in the real top bar, with Akonadi's colours.

## Milestone 12: the project column as a GTD system

- [x] Decide the design: [docs/design/gtd.md](docs/design/gtd.md) and
      format.md rules 18 to 20.
- [x] `core`: `@waiting`, `@someday`, `wait:`; the badge skips them; the toggle edits.
- [x] `core`: the GTD lists: inbox, next actions, stalled and someday projects.
- [x] `core`: a project's progress, done per week; renaming a project in todo.txt and ddl.txt.
- [x] `TodoModel` views; Ctrl+W and Ctrl+M in every todo list.
- [x] The open project column: the views, the project cards, editing a project.
- [x] Time per project from ActivityWatch; the column at rest.
- [x] The weekly review and its date.
- [x] Check the project column in the real top bar.

## Milestone 13: a timer per project

- [x] Decide the design: [docs/design/timer.md](docs/design/timer.md).
- [x] `core`: sessions of `time.txt`, start, stop, add, edit, remove, sums,
      with property tests.
- [x] `store`: `time.txt` in the todo folder; `topdo timer`.
- [x] Sync `time.txt`; the Worker learns the third file.
- [x] Deploy the Worker again (`npx wrangler deploy` in `worker/`), so that
      time.txt syncs.
- [x] `TimerModel`; the badge shows the running timer.
- [x] The project column: Ctrl+S on cards and todos; the time on the cards.
- [x] The today column: bands, the projects' summary, the TIME section,
      sessions from blocks.
- [x] A forgotten timer: away since, Ctrl+Enter.
- [x] `topdo mcp`: `timer_start`, `timer_stop`, `time_report`.
- [x] Check the timer in the real top bar.

## Milestone 14: repeating todos

- [x] Decide the design: [docs/design/recurring.md](docs/design/recurring.md)
      and format.md rules 21 to 23.
- [x] `core`: start dates and later todos; the badge and the GTD lists skip them.
- [x] `core`: `rec:` and the copy on tick, with property tests.
- [x] The todo column: the later row; the start date and repeat beside the title.
- [x] The manual in the todo folder explains `t:` and `rec:`.
- [x] Check repeating todos in the real top bar.

## Milestone 15: the project page

- [x] Decide the design: [docs/design/project-page.md](docs/design/project-page.md).
- [x] `core`: outcomes in `projects.txt`, with a property test; the store's path.
- [x] Sync `projects.txt` through the Worker, `topdo sync` and the widget.
- [x] The cards and an opened project's head share `ProjectSummary.qml`; Ctrl+I writes the outcome.
- [x] Deploy the Worker again, for `projects.txt`.
- [x] Check the project page in the real top bar.

## Milestone 16: wrap-up

- [x] Decide the design: [docs/design/wrapup.md](docs/design/wrapup.md).
- [x] `core`: `@area` sessions in `time.txt`; `setSessionTray`.
- [x] `core` and `store`: the night and the wrap-up day; `wrapup=`, `areas=`,
      `questions=` and `tomorrow=` in topdo.conf; the wrapped-up date.
- [x] `activity`: the day's pieces, with a property test.
- [x] `store`: a Markdown journal a day, saved with a merge.
- [x] `WrapUpModel`: the night, the pieces and trays, sorting with undo, the sums, the journal.
- [x] The widget: Ctrl+U, the three steps, the `☾` on the badge.
- [x] Sync the journal: `GET /journal/` in the Worker, a sync per file, in `topdo sync` and the widget.
- [x] Deploy the Worker again, for `journal/`.
- [x] Check wrap-up in the real top bar.

## Milestone 17: today's focus

- [x] Decide the design: [docs/design/today-focus.md](docs/design/today-focus.md).
- [x] `calendar`: `isNear()`, an event under way or within 3 hours.
- [x] The column at rest leads with a near event, the plan, the timer, a
      plan all done, an invitation to plan, or all clear.
- [x] The day strip draws the timer's sessions.
- [x] The open day drops an empty planned lane; the agenda leaves out
      empty days.
- [x] Good night from the wrap-up time to 05:00, from `WrapUpModel`.
- [x] Check the today column in the real top bar.

## Milestone 18: today's plan view and order

- [x] Decide the design: [docs/design/today-plan.md](docs/design/today-plan.md)
      and format.md rules 8 and 12.
- [x] `core`: parse `today:YYYY-MM-DD.N`, `plannedTodos()`, `nextTodo()` plan
      priority, `View::Kind::Today`, `reorderPlanned()`, with property tests.
- [x] `qml`: `TodoModel` `"today"` view, `plannedCount`, flat `move()`/`drop()`,
      auto-tagging on `add()`, primary project tags.
- [x] Widget & phone: `ALL · TODAY` bar, `Ctrl+Shift+T`, `KeySheet.qml`,
      phone hold-menu reorder.
- [x] CLI & MCP: `topdo list --today`, `list_todos(today)`, `plan_todos`,
      `reorder_today`.
- [ ] Check the TODAY view and the plan order in the real top bar.

## Milestone 19: todo selection and detail page

- [x] Decide the design: [docs/design/todo-detail.md](docs/design/todo-detail.md).
- [x] `TodoModel`: `detail()` for a todo's fields, parent and subtasks.
- [x] The todo column: click selects, the circle ticks, double-click or
      Ctrl+O opens the detail page.

## Milestone 20: interaction review

- [x] Decide the design: [docs/design/interaction.md](docs/design/interaction.md), with the layers of
      the panel, what Esc closes, keeping the state between openings, the
      pin, copying text and the key conflicts.
- [x] Refactor: the models give the preview line's parts (three copies
      in QML before); each column offers its hint line, so the panel
      no longer tracks the todo column's modes. `buildFields()` stays in
      `TodoDetail.qml`: it picks labels and colours, the view's work.
- [x] Esc closes the top layer; only the overview's Esc closes the panel.
- [x] Opening again within 5 minutes restores the column, page, highlight
      and typed text.
- [x] The pin: a button in the panel and a key; a pinned panel stays open
      when another window takes the focus.
- [x] Copy: Ctrl+C the highlighted todo's title, Ctrl+Shift+C its line;
      the detail page's text can be selected.
- [x] Shown done todos: only the recent ones, the older ones folded into
      one row (design in widget.md first).
- [ ] Check the interaction in the real top bar.

## Milestone 21: friendlier everyday use

- [x] `plasmoid/shots.sh`: a picture of each panel state, to compare a change.
- [x] Edits keep `id:`, `p:` and `today:` (format.md, rule 12); the edit box hides them.
- [x] The list shows priorities; the filter matches every word, `+word` a project.
- [x] Empty states: a project with only later todos, a project without
      outcome, the today column without ActivityWatch; shorter hints.
- [x] An edit keeps the list as it was; the detail page says each thing once.
- [ ] Decide undo: [docs/design/undo.md](docs/design/undo.md).
- [ ] Undo any edit of the panel.
- [x] Keys to set a priority.
- [x] Split the largest QML files: TodoRow, DeadlineBars, UsageSummary.
- [ ] Check in the real top bar.

## Milestone 22: the web, stage 1: the todo column

- [x] Install Emscripten 5.0.5 and Qt 6.12.0 for WebAssembly (web.md, "Tools").
- [x] Spike: the phone's Qt Quick app in a browser. Chinese input fails;
      see [docs/design/web.md](docs/design/web.md), "The spike".
- [x] Decide the TypeScript page: [docs/design/web.md](docs/design/web.md).
- [x] `core`: what the todo column's rows show, out of `TodoModel` (`listrows.h`).
- [x] `src/web/`: the bridge (`listView`, `applyEdit`, `merge`) with golden tests.
- [x] `core.wasm`: the bridge built with Emscripten (`web/core/`).
- [x] `web/`: the page: list, input line, tick, edit, remove; setup,
      IndexedDB, sync.
- [x] The Worker serves the page as static assets.
- [x] Try it in a browser against a local Worker (`wrangler dev`): usable (2026-12-09).
- [ ] Deploy the Worker with the page.
- [ ] Sync the page with the desktop through the deployed Worker.
