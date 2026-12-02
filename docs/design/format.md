# The todo file format

Status: Decided, 2026-11-21. Replaces the Markdown format of 2026-11-19.

The todo file is a [todo.txt](https://github.com/todotxt/todo.txt) file:
one line is one todo. topdo follows the todo.txt rules, so any todo.txt
app can read and edit the same file. A few `key:value` tags, which the
spec leaves to apps, add due dates, subtasks and a plan for the day.

## Example

```
(A) Call the bank @phone due:2026-11-21
Buy milk
Plan trip +Holiday id:1
x 2026-11-20 Book flight +Holiday p:1
Book hotel +Holiday p:1
2026-11-18 Write report +Work
x 2026-11-19 Renew passport pri:B
```

topdo sees this as:

```
(no project)
  [ ] Call the bank   @phone      due 2026-11-21
  [ ] Buy milk
  [x] Renew passport
Holiday
  [ ] Plan trip
      [x] Book flight
      [ ] Book hotel
Work
  [ ] Write report
```

## Rules

### What a todo is

1. **Every line that isn't blank is a todo.** A blank line (empty, or only
   spaces and tabs) is kept as written but is not a todo.
2. **A done todo starts with `x` and a space**, a lowercase `x`. Then come
   an optional completion date and an optional creation date, each a
   `YYYY-MM-DD` word followed by a space, then the text.
   - `xylophone lesson`, `X 2026-01-01 Plan` and `(A) x Find tickets` are
     open todos.
3. **An open todo** starts with an optional priority, an uppercase letter
   in brackets and a space (`(A) `), then an optional creation date and a
   space, then the text.
   - `(b) Call`, `Call (A)` and `(B)->Submit` have no priority.
4. **The text** is the rest of the line. In it:
   - a word that starts with `+` is a project, and one that starts with
     `@` is a context (a word is a run of characters without spaces);
   - a word of the form `key:value` is a tag: the key has no colon, the
     value is at least one character, and neither has spaces.

### Tags topdo reads

5. **`due:YYYY-MM-DD` is the due date.** A value that isn't a valid date
   is plain text. If a todo has several, the first one counts.
6. **`id:` and `p:` make subtasks.** A todo with `p:1` is a subtask of the
   todo with `id:1`. Several todos can be subtasks of one parent, and
   subtasks can have subtasks.
   - If no todo has that id, or following the `p:` tags leads back in a
     circle, the todo is top-level. If several todos have the same id, the
     first one is the parent. Only a todo's first `p:` counts.
   - Ticking a todo doesn't tick its subtasks, and ticking all subtasks
     doesn't tick their parent.
   - The badge counts only open top-level todos.
7. **`pri:A` is the priority of a done todo**, as the spec suggests: it
   keeps the priority while the todo is done.
8. **`today:YYYY-MM-DD` (or `today:YYYY-MM-DD.N`) plans a todo for that day.**
   The TODAY view and the today column list the todos planned for today
   ([today-plan.md](today-plan.md)). An optional `.N` suffix (`1` to `999`) sets
   the todo's position in that day's plan: numbered todos come first in
   ascending order of `N`, followed by unnumbered ones, with ties broken by file
   order. On any other day the tag means nothing, so a plan doesn't carry over:
   tomorrow starts empty. A value that isn't a valid date (or has an invalid
   suffix) is plain text; only the first one counts.
9. **The title is the text without the `due:`, `id:`, `p:`, `pri:`,
   `today:`, `wait:`, `t:` and `rec:` tags, the projects and the
   contexts.** Other words, `key:value` ones
   such as a URL included, stay. The badge shows the title alone; the panel shows the
   title and, beside it as small tags, the contexts and any project other
   than the todo's group.

### Projects group the list

10. **A top-level todo belongs to its first project; a subtask belongs to
   the group of its top-level todo**, whatever projects it names. The
   panel lists the todos without a project first, then one group per
   project, in the order each project first appears on a top-level todo.
   Inside a group, each todo comes right before its subtasks, and todos
   at the same level keep their order in the file.

### Numbers

11. **Todos are numbered from 1 in file order**, open and done alike. The
    number of a todo changes only when todos above it are added, removed
    or moved.

### Edits

12. **An edit touches only its own lines.** Every other line keeps its
    content and its order; only a move (rule 15) shifts lines.
    - Ticking a todo writes `x`, a space, today's date and a space in front
      of it. A priority `(A) ` moves to the end of the text as `pri:A`; the
      creation date stays. A repeating todo also gets a copy (rule 23).
    - Unticking removes the `x` and the completion date. A `pri:A` tag goes
      back to the front as `(A) `.
    - Editing the text replaces only the text after the priority and the
      dates. Tags in the new text are written as given. An `id:`, `p:` or
      `today:` tag of the old text stays, at the end, unless the new text
      has a tag with the same key: those tags tie subtasks and plans
      together, and an edit of the words shouldn't cut them.
      `Draft id:1 today:2026-12-02.2` edited to `Draft the rebuttal`
      becomes `Draft the rebuttal id:1 today:2026-12-02.2`.
    - Setting a priority writes `(A) ` in front of an open todo, before
      its creation date, in place of any priority it had; clearing it
      removes the `(A) `. A done todo doesn't change.
    - Removing a todo deletes its line and the lines of its subtasks, their
      subtasks, and so on.
    - Planning a todo for today writes ` today:<today>` at the end of the
      text, or replaces the date of its first `today:` tag. Unplanning
      removes its `today:` tags. Reordering a day's plan updates only the
      `today:` tags of that day's planned todos to `today:<day>.1`, `.2`, ...
      without moving lines in the file. If a tag edit would leave the text
      empty or make the line read as a done todo, nothing changes.
13. **A new todo is written as its text**, after the last line that isn't
    blank (at the top of an empty file). Adding to a project appends
    ` +Project` to the text unless the text already has that project.
14. **A new subtask goes after its parent's last subtask** (after the
    parent itself if it has none) and gets ` p:ID` with the parent's id. A
    parent without an `id:` tag gets ` id:N` at the end of its line, with N
    the smallest whole number from 1 that no todo uses as an id or names
    in a `p:` tag (one that names a missing id would become a subtask
    too). If a tag would make a line read as a done todo (`x` with
    ` id:1` is `x id:1`), the subtask isn't added.
15. **Moving a todo moves its block**: its line and the lines of its
    subtasks, their subtasks, and so on, in their order. The block goes
    to a new parent, or to the top level of a group, and a place among
    that level's todos:
    - right before a given todo of that level, or right after a given
      todo's block, or, without either, after the last line of the
      level's last block (after the new parent's own line if the level is
      empty; after the last line that isn't blank for an empty top level);
    - under a new parent, the todo's first `p:` tag gets the parent's id,
      or ` p:ID` is appended, and a parent without an `id:` gets one as in
      rule 14;
    - at the top level, the todo loses its `p:` tags. In a group other
      than its own, its first `+project` word becomes `+Group` (or
      ` +Group` is appended) and a later `+Group` word goes; in the group without a project, it loses every
      `+project` word.

    Only the moved todo's line and a new parent's line change content. A
    move that would leave the text empty (a todo that is only `p:2` or
    `+Work`) changes nothing: the line would turn blank and the todo would
    be lost. So does one that would turn an open todo into a done one
    (`x` with ` +Work` reads as done).
    Groups keep the order of rule 10, so moving a group's first todo below
    another group's first todo swaps the two groups.

    ```
    Plan trip +Holiday id:1          Plan trip +Holiday id:1
    Book hotel +Holiday p:1    ->    Pack +Holiday p:1
    Buy milk                         Book hotel +Holiday p:1
    Pack +Holiday                    Buy milk
    ```

    (`Pack` moved under `Plan trip`, before `Book hotel`.)
16. **Done todos stay where they are.** The panel collapses them into a
    "Done" group; the file doesn't change. topdo has no `done.txt` archive.
17. **The file is UTF-8 text with `\n` line endings.** topdo also reads
    `\r\n` endings and a byte order mark, but always writes `\n`, no byte
    order mark, and a final newline. The content of each line stays as
    written.

### GTD lists

These rules sort the todos into the lists of GTD (Getting Things Done);
see [gtd.md](gtd.md).

18. **`@waiting` marks a todo you wait on someone else for.** It doesn't
    count in the badge and is never the next todo.
19. **`@someday` marks a todo you may do some day, not now.** It doesn't
    count in the badge and is never the next todo.
20. **`wait:YYYY-MM-DD` is the day to follow up a `@waiting` todo.** From
    that day on the todo is past its follow-up date. A value that isn't a
    valid date is plain text; only the first one counts. On a todo
    without `@waiting` it means nothing.

    Toggling `@waiting` or `@someday` appends ` @waiting` (or
    ` @someday`) to the text, or removes every such word; the rest of the
    line stays (rule 12).

### Repeating todos

These rules keep a todo out of sight until its day and repeat it when
it is ticked; see [recurring.md](recurring.md).

21. **`t:YYYY-MM-DD` is the start date.** Before that day an open todo
    is *later*: it doesn't count in the badge, is never the next todo,
    and is left out of every GTD list, as if it weren't there. A
    project whose open todos are all later is neither stalled nor a
    someday project. From that day on the tag means nothing. A value
    that isn't a valid date is plain text; only the first one counts.
22. **`rec:` repeats a todo.** Its value is an optional `+`, a whole
    number from 1 to 999, and a unit: `d` days, `w` weeks, `m` months or `y`
    years (`rec:+2w`, `rec:1m`). Any other value is plain text; only
    the first one counts.
23. **Ticking an open todo with `rec:` writes a copy of it** right after
    its block (its line and the lines of its subtasks, and so on), as
    the line was before the tick, with new dates:
    - The **anchor** is the first `t:` date, or without one the first
      `due:` date. With `+` the next date counts from the anchor,
      without `+` from today. A todo with neither tag counts from today
      and the copy gets ` t:<next date>` at the end.
    - The next date adds the step once, then again until the date is
      after today. A month or year keeps the day of the month, cut to
      the month's length; a date on the last day of its month stays on
      the last day (`2026-11-30` `+1m` is `2026-12-31`).
    - The anchor's tag gets the next date; the other of `t:` and `due:`
      moves by the same number of days.
    - The copy drops its `id:` tags: the subtasks stay with the done
      todo. If the copy would read as a done todo, there is none.

    Unticking the done todo leaves the copy; ticking a done todo writes
    none.

    ```
    Mop the floor t:2026-11-29 rec:+1w     x 2026-11-30 Mop the floor t:2026-11-29 rec:+1w
                                     ->    Mop the floor t:2026-12-06 rec:+1w
    ```

    (ticked on Monday 2026-11-30.)

## Where the file lives

- topdo uses `todo.txt` inside a todo folder, by default
  `~/Documents/todo/`.
- The folder is set once in `~/.config/topdo/topdo.conf`, a plain
  `key=value` (INI) file that the widget, the CLI and the MCP server all
  read. A leading `~/` means your home folder:

  ```ini
  dir=~/Documents/todo
  ```

- `topdo --dir <folder>` overrides it for one command.
- If the folder or the file doesn't exist, topdo creates it when the first
  todo is added. todo.txt has no comments, so the file starts empty; topdo
  also writes `README.md` into the folder, a short folder manual of these rules,
  unless a file of that name is already there. Its text lives in
  `manualText()` in `src/core/document.cpp`.

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| todo.txt | Markdown task lists (the format before 2026-11-21): no other todo apps read them, and the rules had to invent nesting, sections and comments |
| Subtasks with `id:` and `p:` tags | Indented lines: not todo.txt, other apps misread them |
| A subtask stays under its parent, in its parent's group | Group subtasks by their own project: a subtask without the project would land far from its parent |
| Group by the first project | By heading: todo.txt has none; by context: projects say what a todo is for |
| A manual file in the folder | A comment preamble in the file: todo.txt has no comments, so other apps would show it as todos |
| Tick writes a completion date | No date: a done todo with a creation date would then be ambiguous, which the spec warns about |
| New todos without a creation date | Always add one: clutter for a list typed by hand |
| New todos at the end | Sorted by priority: an add would move other lines |
| A dated `today:` tag for the day's plan | `due:` set to today: a plan isn't a deadline, and the todo would show as late tomorrow; a `@today` context: it never expires |
| A move takes the subtasks' lines along | Move only the todo's line: the panel would look the same, but the file would scatter a todo's subtasks far from it |
| Done todos stay in place | Move them to `done.txt`: an edit then changes more than its line |
| One folder in a shared config file | Per-frontend settings: the widget and CLI can drift to different files |
| An INI config file, read with Qt's `QSettings` | TOML: Qt has no parser for it, and one key doesn't need one |
| `@waiting` and `@someday` contexts for GTD lists | `status:` tags: other todo.txt apps show them as plain text |
| A repeating todo leaves a done line and a copy | Move the dates on the same line: no record of what was done |
| `t:` hides a todo until its day | Keep repeating todos in sight: they would swell the badge all week |
| Write `\n` endings and a final newline | Keep the file's own endings and byte order mark: complexity a hand-written todo file doesn't need |
