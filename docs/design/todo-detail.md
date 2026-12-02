# Todo selection and detail page

Status: Decided, 2026-11-30. Extends [widget.md](widget.md#todo).

Decision: in the todo list, hovering shows a faint tint without moving the
selection, clicking a row selects it, clicking the circle ticks it, and
double-clicking (or Ctrl+O) opens a structured detail page inside the column.
Main rejected option: a separate modal window or a new notes field in
`todo.txt`, which would break the single-slab panel or change the file format.

## Selection and clicking

On the desktop (`touch: false`), the mouse works predictably instead of ticking
a todo on any stray click:

- **Hover:** moving the pointer over a row tints it faintly. Hover does not
  move the persistent selection (`highlight`).
- **Click the row:** moves the persistent selection to that row. It does not
  tick the todo.
- **Click the circle:** ticks or unticks the todo (with a generous hit area
  around the circle).
- **Click ▸/▾ (or a folded group line):** folds or unfolds, as before.
- **Double-click the row** (outside the circle and chevron): opens the todo's
  detail page.
- **Drag:** pressing and moving a few pixels still drags the todo to reorder or
  nest it.
- **Keyboard:** Enter still ticks or unticks the highlighted todo (or adds on
  the add row). **Ctrl+O** opens the highlighted todo's detail page.
- **Touch (`touch: true`):** unchanged. Tapping the circle ticks, tapping the
  text edits in place, holding opens the menu.

## The detail page

Opening a todo replaces the list and input line inside `TodoOpen` (so it works
in both the Todo column and every list in the Project column). **Esc** or
clicking `← back` returns to the list with the selection still on that todo,
or, for a detail opened from another one (its parent or a subtask), to that
detail first ([interaction.md](interaction.md)).

```
┌──────────────────────────────────────────────────────────┐
│ ← back                                              # 3  │
│                                                          │
│ ○  Plan trip                                             │
│    +Holiday  @errands                                    │
│                                                          │
│ [ edit line, with +/@ completion and preview ...       ] │
│ ──────────────────────────────────────────────────────── │
│ PRIORITY   (A)           DUE        Sat 5 Dec            │
│ PLANNED    Fri 4 Dec     START      Mon 1 Dec            │
│ REPEAT     ↻ 1w          CREATED    2026-11-20           │
│ PARENT     # 1  Summer                                   │
│ ──────────────────────────────────────────────────────── │
│ ACTIONS                                                  │
│ [ for today ]  [ @waiting ]  [ @someday ]  [ ▶ timer ]  [ remove ] │
│ ──────────────────────────────────────────────────────── │
│ SUBTASKS (2)                                             │
│   ○  Book hotel                                  Sat     │
│   ●  Book flight                                         │
│ [ + add subtask ...                                    ] │
└──────────────────────────────────────────────────────────┘
```

- **Header:** a `← back` button, the todo's number (`# 3`), a clickable circle
  to toggle done, the large title (struck through when done), and its `+project`
  and `@context` tags.
- **Inline editor:** a `TodoInput` (with `+project`/`@context` completion)
  pre-filled with the todo's words without `id:`, `p:` and `today:`
  (`editText`; format.md, rule 12), and a preview of how Enter will read
  it once the text changes; before, the page above already says it. Enter
  saves via `TodoModel::setText()` (which expands date shorthands); Esc resets
  the edit if modified, or leaves the detail page if unchanged.
- **Structured fields:** priority, due date (in the due colour), planned date
  (another day's; a plan for today shows in its action only),
  start date, follow-up date (`wait:`), repeat (`rec:`), created date, completed
  date, and parent link (clicking the parent jumps to the parent's detail page).
  Empty fields are omitted so the page stays calm.
- **Action toggles:** clickable pills (also reachable by the same keys as the
  list: Ctrl+T today, Ctrl+W waiting, Ctrl+M someday, Ctrl+S timer, Ctrl+1 to
  Ctrl+3 and Ctrl+0 priority, Shift+Delete
  remove). Active toggles highlight in the accent colour. Removing the todo
  returns to the list, where Ctrl+Z still undoes it.
- **Subtasks:** lists every subtask (open and done, indented by depth). Clicking
  a subtask's circle ticks or unticks it; double-clicking a subtask opens that
  subtask's detail page. An input line below adds a new subtask directly.

## Where the logic lives

```
src/qml/todomodel.*               TodoModel::detail(number): returns a todo's
        |                         parsed fields, parent and subtasks as a map
plasmoid/.../TodoDetail.qml       the detail page view and handlers
plasmoid/.../TodoRow.qml          a row: says what was clicked, double-clicked, dragged
plasmoid/.../TodoOpen.qml         Ctrl+O, the highlight and detail state
```

No changes to `docs/design/format.md` or `src/core/`: every field already exists
in `Todo` and `TodoLine`, and every edit goes through the existing `TodoModel`
methods.

## Rejected options

| Option | Why not |
|---|---|
| Hover moves the persistent selection | A click to select would be undone as soon as the pointer moves |
| Separate popup window for todo details | Breaks the single-slab panel and complicates focus and Esc |
| Multi-line notes stored in `todo.txt` | Would require a format change; keep the detail page format-neutral first |
