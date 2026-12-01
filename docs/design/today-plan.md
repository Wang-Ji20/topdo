# Today's plan: view and order

Status: Decided, 2026-12-01.

Todos planned for today (`today:YYYY-MM-DD`, [format.md](format.md) rule 8)
were scattered across project groups in the todo column and shown only in file
order. This design adds an explicit order to the `today:` tag, a dedicated
**TODAY** view in the todo column to work through and reorder them, badge
priority for the first open planned todo, and CLI/MCP support.

## Order in todo.txt

`today:YYYY-MM-DD.N` gives a planned todo an explicit position `N` (a whole
number from 1 to 999) in that day's plan. Plain `today:YYYY-MM-DD` stays valid
and has no explicit position.

```
Write discussion +AidWalk today:2026-12-01.1
Call the bank @phone today:2026-12-01.2
Fix sync bug +topdo today:2026-12-01.3
Buy milk today:2026-12-01
```

- **Ordering a day's plan:** todos with `.N` come first in ascending order of
  `N`; ties and todos without `.N` keep their file order. Open planned todos
  come before done planned todos in the TODAY view and in `dayTodos()`.
- **Planning (`Ctrl+T`):** appends ` today:<today>` (no `.N`), so the todo
  lands at the end of today's plan without adding noise when the user never
  reorders.
- **Unplanning (`Ctrl+T`):** removes every `today:` tag on the line, with or
  without `.N`.
- **Reordering:** never moves lines in `todo.txt` (which would disturb project
  groups and subtasks). Instead it writes `.1`, `.2`, ... onto today's planned
  todos in their new order, touching only the lines whose tag actually changes.
- **Expiration:** the order lives inside the dated `today:` tag, so tomorrow
  starts clean with no leftover order tags, and the order syncs across devices
  through `todo.txt`.

## The TODAY view

The todo column (`01 TODO`) gains a two-view bar above the input line:

```
  ALL  ·  TODAY 4
```

- **Switching:** click a tab or press **Ctrl+Shift+T** (symmetric with
  **Ctrl+T** for planning a todo).
- **Contents:** every todo planned for today, in plan order — open ones first,
  then done ones dimmed directly at the bottom (no hidden `done` fold row).
- **Flat list:** no project group headings and no subtask indentation, because
  execution order crosses projects. Each row shows its primary `+Project` tag
  beside its title (along with `@contexts` and any secondary projects) and
  omits the redundant `for today` pill.
- **Reordering:** **Alt+↑** and **Alt+↓** move the highlighted open todo up or
  down in today's order (`Alt+←` and `Alt+→` do nothing). Vertical mouse drag
  reorders open todos the same way. On the phone, the hold menu offers
  move-up and move-down actions.
- **Adding:** adding a todo while in the TODAY view appends ` today:<today>`
  unless the text already has a `today:` tag.
- **All other keys** (`Enter`, `Ctrl+E`, `Ctrl+O`, `Ctrl+T`, `Ctrl+S`,
  `Shift+Delete`, `Ctrl+Z`, typing to filter) work identically to the ALL view.

## Badge and today column

- **Badge (`nextTodo()`):** prefers the first open actionable todo planned for
  today (in plan order), then the earliest late or due-today actionable todo,
  then the first actionable todo.
- **Today column (`03 TODAY`):** its focal (when showing today's plan) and its
  `TODOS` section follow the same plan order, so moving a todo to #1 in the
  TODAY view immediately makes it the focal and the badge's next todo.

## CLI and MCP

- **`topdo list --today`**: prints today's planned todos in plan order (open
  ones first; with `--all`, done ones too). Numbers stay file-order numbers so
  `topdo done <n>` still works.
- **`topdo mcp`**: `list_todos` accepts an optional `today: true` boolean to
  list today's plan in order; `plan_todos` plans or unplans todos for a day;
  `reorder_today` moves a planned todo to a 1-based position in today's plan.

## Where the logic lives

- `src/core/`: `todoline` parses `today:YYYY-MM-DD[.N]`; `todos` stores
  `Todo::planOrder`; `query` provides `plannedTodos()` and updates
  `dayTodos()` and `nextTodo()`; `gtd` adds `View::Kind::Today`; `edits`
  provides `reorderPlanned()` with property tests.
- `src/qml/`: `TodoModel` supports `view == "today"`, `plannedCount`, flat
  reordering via `move()`/`drop()`, auto-tagging on `add()`, and primary
  project tags in `Today` view.
- `plasmoid/` and `android/`: `TodoOpen.qml` shows the `ALL · TODAY` bar and
  handles `Ctrl+Shift+T`; `KeySheet.qml` lists `⇧T`; `android/Main.qml` adds
  reorder actions to the touch menu.
- `src/cli/` and `src/mcp/`: `--today` option and MCP tools over `core`.

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| `today:YYYY-MM-DD.N` in `todo.txt` | A local state file (doesn't sync to the phone) or a separate `order:` tag (doesn't expire tomorrow) |
| `ALL · TODAY` view inside `01 TODO` | Embedding an editable list inside `03 TODAY` (focus conflicts with calendar/deadlines) or placing it in `02 PROJECT` (GTD, not daily plan) |
| Show done planned todos dimmed at the bottom | Hide them behind `▸ done · N` (a daily plan is short, and seeing completed items gives progress at a glance) |
| Badge prefers the first open planned todo | Keep due-date/file order only (the badge would disagree with the #1 task the user just ordered for today) |
