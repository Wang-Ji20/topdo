# The Plasma widget

Status: Decided, 2026-11-19.

The widget is a top-bar badge, in the middle of the bar, and a panel that opens
under it. The panel is one slab of glass divided into three columns:
**todo**, **project** and **today**. It opens as a calm overview; a column
you open widens into its working view, and only then does editing appear.
Opened again within 5 minutes of closing, it shows what it showed
([interaction.md](interaction.md)).
The look is glass and metal with a Bauhaus geometry: few elements, set
large, built from circle, square and line.

## Badge

```
            ┌───────────────────────────────────────┐
  Konsole   │ ● Write report · 5  |  15:00 Review   │   wifi  Thu 19 Nov 14:32
            └───────────────────────────────────────┘
```

- A pill with a metal edge: a ring in the highlight colour, the next todo
  (see below), the number of open top-level todos, and, if any, the
  number of late todos in the theme's warning colour, then, after a
  hairline, the day's next event (`15:00 Review`) if there is one.
- While a timer runs, a segment after the counts: `▶ AidWalk 1:24`, the
  project and the time since the start, in the project's colour, in the
  warning colour after 4 hours ([timer.md](timer.md#the-badge)).
- At night, while the day isn't wrapped up, a `☾`: Ctrl+U in the panel
  wraps it up ([wrapup.md](wrapup.md)).
- With a sync server set up ([sync.md](sync.md)), the badge says
  `offline` when the server can't be reached and `sync failed` in the
  warning colour when it refused; otherwise sync stays out of sight.
- The next todo is the most urgent one: the first open actionable todo
  planned for today (in plan order, [today-plan.md](today-plan.md)), else the
  earliest late or due-today todo, otherwise the first open todo (`nextTodo()`
  in core).
- The counts and the next todo leave out `@waiting` and `@someday`
  todos ([gtd.md](gtd.md)), and later ones, whose start date `t:` is
  still to come ([recurring.md](recurring.md)): they aren't yours to act
  on now.
- It sits at the exact centre of the screen, whatever the width of the app
  menu on the left and the tray on the right.
- A click, or a global shortcut (Meta+Space; Meta+T is KWin's tiles editor), opens and closes the panel.

## Panel: overview

```
╭─────────────────────────────────────────────────────────────────────╮
│ ■ 01 TODO          │ □ 02 PROJECT        │ □ 03 TODAY              │
│                    │                     │                         │
│  ◔  5              │ THIS WEEK · 11h 40  │  15:00                  │
│ open · 2 done      │ ┌─────┐┌─────┐┌────┐│  Review                 │
│ ────────────────── │ │AidWk││topdo││Ths ││  in 28 min · with Mia   │
│ TODAY  WEEK  STRK  │ │█████││████ ││██  ││                         │
│   3     14    5d   │ └─────┘└─────┘└────┘│  DEADLINES              │
│                    │                     │  ┃ ● AidWalk · CVPR 12d │
│ DONE · 26 WEEKS    │                     │  ┃ ● Thesis · Draft  3d │
│ · ● · ● · ● · ● ◉  │ ─────────────────── │  ┃ TOEFL            25d │
│ · · ● · ● · · ● ·  │ INBOX 3 · NEXT 7    │                         │
│ ● · · ● · ● · ● ·  │ review 2 days ago   │  ━━ ━ ━━━  ●━  ━  ━━    │
├─────────────────────────────────────────────────────────────────────┤
│ ← → pick   1 2 3 open   ↵ open   esc close                         │
╰─────────────────────────────────────────────────────────────────────╯
```

- **Todo:** the number of open todos large beside a 14-day completion
  trend sparkline, then recent completion stats (today, this week,
  active streak), then the 26-week done-dot matrix with today ringed.
- **Project:** a squarified treemap filling the column above the footer,
  one tile per active project whose area grows with this week's time in
  the project's colour (with a floor size so quiet projects stay
  readable); the GTD list counts and weekly review age sit pinned at the
  bottom ([gtd.md](gtd.md)).
- **Today:** the column's focus (a near event, today's plan or the
  timer, [today-focus.md](today-focus.md)), then up to 3 deadline blocks
  with a large countdown and their project ([deadlines.md](deadlines.md)),
  then the day as a strip from 00:00 to 24:00 with a circle at now.
- Nothing is editable here. **← →**, **Tab** or **1 2 3** pick a column
  (every open column has an input line, so there digits go into the
  input and only Tab and ← → switch);
  **Enter** or a click opens it. In an open column, **Tab** always moves to
  the next one, as in rofi; **← →** do too, except while the todo input
  holds text and needs them for its cursor.

## Panel: an expanded card

The open column takes the whole width of the panel, and the panel grows
to the full height of the screen. A row of tabs at the top, the three
column labels, shows that the other columns are there; a click on a tab,
Tab or ← → open another. **Esc** steps back: it clears the input, then returns to the
overview, then closes the panel.

### Todo

```
┌─ TODO ──────────────────────────────────────── 5 open ─┐
│ ┌───────────────────────────────────────────────────┐ │
│ │ todo  type to filter, or a new todo               │ │
│ └───────────────────────────────────────────────────┘ │
│  1 ▢ Call the bank                    @phone     Sat  │
│  2 ▢ Buy milk                                         │  <- highlighted row
│    HOLIDAY                                            │
│  3 ▢ Plan trip                                        │
│  5 ▢ └ Book hotel                           yesterday │
│    ▸ done · 2                                         │
└───────────────────────────────────────────────────────┘
```

- The input line appears and has the focus. Typing filters the list,
  case-insensitive: every typed word must appear in a todo's title, a
  project or a context, and `+word` or `@word` only in a project or a
  context, so `cvpr +aid` finds the CVPR todos of AidWalk. It also adds a
  last row,
  `add "what you typed"`.
- Numbers, the same as `topdo list`, appear only here.
- Before the title, small in the accent colour: an open todo's
  priority letter, `A`, which decides what the badge shows next. Beside
  the title, small: the todo's contexts and any project other
  than its group (format.md, rule 9). A row looks the same highlighted
  or not, so the title never reflows; the keys are in the hint line at
  the bottom of the panel.
- Subtasks sit right under their parent, in the parent's group, however
  the lines are ordered in the file (format.md, rule 10).
- Undo covers removals only, from the panel, for as long as Plasma runs.
  The lines go back at their old line number; if the file changed above
  them since, they may land in another place, but no line is lost.
- Done todos: a row at the end of the list, `▸ 26 done`, counts them; a
  click on it, or Ctrl+H, shows them in their places. Only those done in
  the last 14 days, so a project shows what it got done lately without
  years of ticks. The older ones fold into a second row, `▸ 19 done
  earlier`, which a click opens. Typed text finds every done todo, early
  or late. A done todo without a completion date counts as earlier. 14
  days is fixed, not a setting.
- While it edits a todo or writes a new subtask, the input line doesn't
  filter, and Tab doesn't switch columns. The edit shows the todo's words
  without its `id:`, `p:` and `today:` tags, which the save keeps
  (format.md, rule 12); Ctrl+T plans and unplans.
- Enter writes date shorthands as dates: `due:fri` becomes the coming
  Friday's date. See [input-line.md](input-line.md).
- Under the input line, the preview line: while you type a `+project`
  or `@context` word, the words it can complete to, which Tab writes;
  otherwise how Enter will read the line, its group and dates. See
  [completion.md](completion.md).
- A todo planned for today (format.md, rule 8) shows a small `for today`
  in the accent colour beside its tags; `today` alone is the due label. Ctrl+T plans or unplans the
  highlighted todo. A two-view bar (`ALL · TODAY`) above the input line, or
  Ctrl+Shift+T, switches to today's plan as a flat reorderable list
  ([today-plan.md](today-plan.md)).
- An edit keeps the list where it is scrolled: the model changes only
  the rows that differ, never resets.

#### Folding

A long list folds: a todo's subtasks, or a whole group.

```
  ▾ HOLIDAY
  3 ▸ ○ Plan trip                  3 hidden
  ▸ WORK
    ▸ 6 todos
```

- **Ctrl+←** folds the highlighted todo's subtasks; on a todo without
  subtasks, or one already folded, it folds the todo's group.
  **Ctrl+→** unfolds the highlighted todo, or the group of a group
  line. With the mouse, click the ▸/▾ beside a todo or a group's
  heading. Enter on a group line unfolds it.
- A folded todo shows how many todos it hides. A folded group keeps its
  heading and one line, `▸ 6 todos`, so there is always something to
  click to unfold it.
- While something is typed, the list ignores folds: every match shows.
- Folds are remembered on this computer, in
  `~/.local/state/topdo/folds`: a fold is how you look at the list, not
  part of it, so it never goes into todo.txt and doesn't sync. A todo is
  named there by its `id:` (a todo with subtasks has one), a group by
  its project. Rejected: a tag in todo.txt, which would change the file
  each time you fold.

#### Moving todos

The list is an outline: a todo can move up and down among its siblings
and in and out a level, by keys or by dragging. The edit is rule 15 of
format.md; its subtasks, done ones included, move with it. Moving works
only with an empty input: a filtered list doesn't show the levels.

| Key | Moves the highlighted todo |
|---|---|
| Alt+↑ | before its previous sibling |
| Alt+↓ | after its next sibling |
| Alt+→ | in: it becomes the last subtask of its previous sibling |
| Alt+← | out: it becomes the sibling right after its parent |

Siblings are the shown todos with the same parent in the same group.
Where a key has nowhere to go (Alt+↑ on a first sibling), nothing
happens. The highlight follows the todo.

Dragging, outliner style:

```
  3 ○ Plan trip
  5 ○ └ Book hotel
       ┄┄┄┄┄┄┄┄┄┄┄┄    <- the drop line, indented to the level it lands at
  6 ○ Pack           <- dragged: up or down picks the gap, right or left the level
```

- A press and a move of a few pixels starts a drag. Clicking the circle
  ticks or unticks; clicking the row selects it without ticking;
  double-clicking opens its detail page ([todo-detail.md](todo-detail.md)).
  The dragged row fades; a line in the accent colour shows where the todo
  lands, indented to its level.
- **Up and down pick the gap** between two rows: the upper half of a row
  means the gap above it, the lower half the gap below.
- **Right and left pick the level**, one level per indent of the list,
  counted from the level the drag started at. The level is kept between
  the level of the row below the gap and one deeper than the row above
  it, so the drop never tears another todo from its parent.
- At the top level, the todo joins the group of the row under the
  pointer, and takes that group's project (format.md, rule 15).
- Esc during a drag cancels it.
- Near the top or bottom edge of the list, a drag scrolls it.

| Key | Does |
|---|---|
| typing | filters the list |
| ↑ ↓, Ctrl+J/K | moves the highlight |
| Page Up, Page Down | moves the highlight a page, as many rows as the list shows less one; in the project column they step the views instead |
| Enter | ticks or unticks the highlighted todo; on the add row, adds |
| Ctrl+Enter | adds what you typed, whatever is highlighted |
| Shift+Enter | starts a subtask of the highlighted todo in the input line; Enter adds it, Esc cancels |
| Ctrl+E | edits the highlighted todo in the input line; Enter saves, Esc cancels |
| Ctrl+O | opens the highlighted todo's detail page ([todo-detail.md](todo-detail.md)); Esc returns |
| Shift+Delete | removes the highlighted todo with its subtasks |
| Shift+Backspace | the same, with an empty input; with text typed, deletes a character |
| Ctrl+Z | with the input empty, puts the last removed todo back, with its subtasks and notes; again for the one before. With text typed, it undoes the typing |
| Ctrl+H | shows or hides done todos |
| Ctrl+L | shows or hides later todos, whose start date `t:` is still to come ([recurring.md](recurring.md)) |
| Ctrl+T | plans the highlighted todo for today, or unplans it |
| Ctrl+Shift+T | switches between the ALL and TODAY views in the todo column ([today-plan.md](today-plan.md)) |
| Ctrl+1 Ctrl+2 Ctrl+3 | sets the priority to A, B or C; Ctrl+0 clears it (format.md, rule 12) |
| Ctrl+W | adds or removes `@waiting` ([gtd.md](gtd.md)) |
| Ctrl+M | adds or removes `@someday` ("maybe") |
| Ctrl+S | starts the timer on the highlighted todo's project, or stops it ([timer.md](timer.md)) |
| Ctrl+Shift+S | stops the running timer, in any column |
| Ctrl+U | wraps up the day, in any column ([wrapup.md](wrapup.md)) |
| Ctrl+C | copies the highlighted todo's title; with text selected in the input, the selection ([interaction.md](interaction.md)) |
| Ctrl+Shift+C | copies the highlighted todo's whole line, as in the file |
| Ctrl+P | pins the panel, or unpins it, in any column ([interaction.md](interaction.md)) |
| Alt+↑ ↓ ← → | moves the highlighted todo; see "Moving todos" |
| Ctrl+← → | folds or unfolds; see "Folding" |
| Tab, Shift+Tab | while suggestions show, completes a `+project` or `@context` word ([completion.md](completion.md)); otherwise opens the next or previous column |
| ← → | with an empty input, opens the previous or next column; otherwise moves the cursor |
| ? | with an empty input, shows every key; see "The key sheet" |

#### The key sheet

The hint line has room for a dozen keys; the column has more than
twenty. `?` on an empty input shows them all in place of the list,
grouped by the modifier you hold:

```
 PLAIN                CTRL                    ALT                SHIFT
 ↑ ↓   pick           ↵    add                ↑ ↓  move up/down  ↵   subtask
 ⇞ ⇟   a page         E    edit               ← →  out / in      ⌦   remove
 ↵     tick           Z    undo remove                           ⌫   remove (empty input)
 ⇥     next column    T    today …                               ⇥   previous column
```

- The sheet lists the keys of the table above. `KeySheet.qml` holds
  its rows; a key added to the table goes there too.
- Any key closes it and does nothing else, so a key pressed to leave
  never ticks or removes a todo by surprise.
- The hint line keeps the keys used most: tick, add, subtask, edit,
  remove, undo, next column, back, and `? all keys`.
- Not on the phone: it has no keys to list.

### Project

At rest, the project with the nearest deadline, or else the latest
progress: its deadline, progress and next action, and the sizes of the
GTD lists ([gtd.md](gtd.md)).
Open, a GTD system ([gtd.md](gtd.md)): Page Up and Page Down step through
the views, the project cards, next actions, waiting, someday, the inbox
and the weekly review. A card shows a project's outcome, progress, done per week, deadline and
next action; Enter opens the project's own list, under the card's
summary ([project-page.md](project-page.md)). Every list works like
the todo column.

### Today

The date and the time to the minute, small, under the column's label;
then one focus, large: an event under way or within 3 hours with a
countdown, else the first open todo of today's plan, else the running
timer, else, from the wrap-up time to 05:00, good night, else what is
left of the day ([today-focus.md](today-focus.md));
a quiet line for an event further off, all-day events in one line, and,
on a day with timed events or timer sessions, the day as a strip from
00:00 to 24:00 with ticks, start times, the sessions in their projects'
colours and a ring at the current time. Open, it shows a
day, today first (Page Up and Page Down step it, Esc goes back to
today), in two lanes, the events as planned (only on a day with timed
events) and ActivityWatch's blocks as it happened, with its empty hours folded into thin bands and, on
today, a line at the current time
([calendar.md](calendar.md)); beside it, the time per
app, the events, the day's todos (planned for today or due today), the
deadlines with an input line to add them, and a grid of green dots, one
per day for half a year, for the todos done that day; this summary
scrolls when it is longer than the column. At rest, the column also
shows the 3 nearest deadlines ([deadlines.md](deadlines.md)). The data is in
[project-today.md](project-today.md) and [activity.md](activity.md).

## Look

- **Glass:** one translucent slab with the desktop blurred behind it
  (KWin's blur) and a faint diagonal sheen.
- **Metal:** the slab's edge is a thin border that is light at the top and
  darker below, like brushed metal catching light. Columns are divided by
  hairlines, not boxed as cards.
- **Bauhaus:** circle, square and line are the only shapes: circles for
  todos and the current time, squares for milestones and the selected
  column, lines for dividers and the day strip.
- **Type:** Poppins, a geometric face in the Futura tradition, for focal
  numbers, names and todo text; JetBrains Mono, small, for labels and data.
  (The mockup uses Jost, which openSUSE doesn't package; Poppins is in
  `google-poppins-fonts`.)
- **Colour:** greys, plus the Plasma theme's highlight colour as the only
  accent (selection, progress, now). Red and amber only for late and soon
  due dates; the theme's positive green only for the done dots; a
  colour per app in the today column's actual lane (see
  [activity.md](activity.md)).
- **Height:** about 430 px for the overview. Opening a column grows the
  panel to the full height of the screen below the top bar, so a long
  todo list or a whole day fits.
- **Contrast:** the glass is a lighter graphite and mostly opaque (about
  88 %), so text stays readable over any wallpaper; secondary text is a light grey, not a dim
  one.

### Themes

The `theme` key of `~/.config/topdo/topdo.conf` picks the panel's look
(decided 2026-11-22):

| `theme=` | Panel |
|---|---|
| `plasma` (default) | the glass above, in the Plasma theme's colours |
| `paper` | pale yellow paper, opaque, with a faint grain; text in blue-black ink, the accent a brighter blue ink, late in red ink, soon in ochre, the done dots in green ink |

- An unknown value means `plasma`.
- The theme is read when the widget starts; restart Plasma
  (`systemctl --user restart plasma-plasmashell`) after a change.
- Only the panel follows the theme. The badge sits in the Plasma bar and
  keeps the Plasma theme's colours.
- `paper` is the one place with fixed colours: paper and ink have no
  equivalent in the Plasma theme. Rejected: a light Plasma colour scheme,
  which changes every app, not just topdo.

## How it is built

- The widget is a plasmoid. The badge is shown inline in the bar; the
  panel is our own dialog, not Plasma's popup (see below).
- A C++ QML plugin (`src/qml/`) offers the todos as a list model over the
  store, and watches the todo file, so edits from the CLI or a text editor
  show at once.
- **Centring:** the widget stands where the bar's spacer was, between the
  app menu and the tray, and takes the free space. It places the pill at
  the centre of the bar's window, which spans the screen, from its own
  position in that window (`mapToItem(null, ...)`), and recomputes
  whenever its width or the window's width changes. It stays out of
  global coordinates: with a second screen to the left of the bar's,
  `mapToGlobal` counts that screen's width but Plasma's screen geometry
  doesn't, which pushed the pill to the left. `tests/qml/tst_badge.qml`
  checks the centre as the app menu changes width. The app menu
  stretches too (its layout ends with a filler item), and the bar splits free space between stretching
  widgets; the badge asks for the whole screen width as its preferred
  width, so the app menu keeps only its buttons. Checked in the real top
  bar with one screen: the pill's centre is the screen's centre.
- **The panel opens under the pill,** not under the whole badge item:
  the item spans the free space between the app menu and the tray, so
  its centre is not the screen's, and the panel landed to the left.
- **Our own frame** (tried 2026-11-19): the badge opens a
  `PlasmaCore.Dialog` with `backgroundHints: NoBackground`, and the panel
  is drawn in QML. Without the theme's background KWin no longer blurs
  behind the dialog, so the QML plugin's `WindowEffects.blurBehind()` asks
  for it (`KWindowEffects`, KDE Frameworks), with round corners. Checked
  in the real top bar: the panel opens right under the badge, kept on
  screen near an edge, as a transparent, blurred slab with our border.
- **The panel's QML:** `Panel.qml` draws the slab, the columns and the
  hint line and handles the keys; each column is its own file
  (`TodoOverview.qml` and, when open, `TodoOpen.qml`, whose input line
  with its preview line is `TodoInput.qml`; `ProjectColumn.qml`,
  `TodayColumn.qml`, with `DeadlineList.qml` for its deadlines), and
  `Style.qml` holds the colours, typefaces, sizes and the due-date label.
  `Style` knows nothing of Plasma; `PlasmaStyle.qml` gives it the Plasma
  theme's colours and grid unit. The open todo column binds the model's filter
  to what is typed (not while editing) and clears it when it closes, so
  the overview always sees the whole list. Keys it doesn't use go on to
  the panel: Tab always, Esc and ← → only with an empty input.
- **No geometry animations.** The panel is a window, so animating its
  height resizes a Wayland window and re-requests the blur on every
  frame, and animating column widths re-lays out every column; both made
  opening a column lag. Sizes change at once; only the opened column's
  content fades in (`OpacityAnimator`, on the render thread), and blur is
  requested once per resize. `plasmoid/preview.qml` shows the panel in a
  plain window for development, without Plasma or blur.
- **The badge is the widget's `fullRepresentation`**, shown inline in the
  bar (`preferredRepresentation: fullRepresentation`). With only a
  `compactRepresentation`, Plasma never creates it, and the panel has
  nothing to open under.

## Decisions on the earlier open questions

- **Accent:** the Plasma theme's highlight colour.
- **Our own frame:** a Plasma dialog without the theme's background,
  plus KWin's blur requested by the QML plugin; no layer-shell window is
  needed. See "How it is built".
- **Project and today data:** decided in
  [project-today.md](project-today.md).

## Rejected options

- **A form with buttons** (add field, checkboxes, edit and delete icons):
  needs the mouse for everything.
- **A colourful gradient border** (Hyprland's cyan to green): too loud
  next to the rest of the desktop.
- **Boxed cards with many small facts:** read like a web dashboard, with
  nowhere for the eye to land.
- **Editing controls always visible:** the overview should read at a
  glance; editing appears only in the selected card and row.
