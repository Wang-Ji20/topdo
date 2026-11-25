# Deadlines: ddl.txt

Status: Decided, 2026-11-25.

A deadline is a date that matters: a paper submission, an application,
an exam, a holiday. It isn't a todo, because a todo is a small step you
can act on now. "CVPR submission" is a day by which a dozen todos have to
be done. Kept as todos, deadlines would swell the badge's count and push
small steps out of the "next" slot. So they get a file of their own.

## Example

`ddl.txt`, in the todo folder beside `todo.txt`:

```
2026-12-08 CVPR 2027 submission +AidWalk @paper
2026-12-20 TOEFL @exam
2027-02-17 Spring Festival rec:yearly
x 2026-11-20 Visa documents @application
```

The today column at rest, on 2026-11-25:

```
DEADLINES
CVPR 2027 submission     13 days
TOEFL                    25 days
Spring Festival          84 days
```

## Rules

1. **One line is one deadline:** a date `YYYY-MM-DD`, a space, then the
   title. A blank line is kept but isn't a deadline. A line that doesn't
   start with a valid date is kept as written and listed last, under
   "no date", so nothing in the file goes unseen.
2. **A done deadline starts with `x` and a space**, as a done todo does.
   It no longer counts down; the open column lists it faded.
3. **Words in the title** follow todo.txt: `+project` names a project,
   `@kind` a kind of deadline (`@paper`, `@exam`), `key:value` a tag.
   The panel shows the title without them, the kind small beside it.
4. **`rec:yearly` repeats the date every year**: the deadline counts
   down to the next anniversary on or after today. 29 February falls on
   28 February in other years.
5. **Order:** by the next date, nearest first. A deadline whose date has
   passed, and that doesn't repeat, shows as late for 7 days, then only
   in the open column's list of past deadlines.
6. **Edits touch only their own line**, as in todo.txt (format.md, rule
   12). The file is UTF-8 with `\n` line endings and a final newline;
   writes are atomic and start from the file on disk.

## In the panel

- **At rest**, the today column shows the 3 nearest open deadlines with
  the days left: within 7 days in the soon colour, from the day itself
  on in the late colour. `today`, `tomorrow`, then `5 days`.
- **Open**, the today column has a DEADLINES section under the day's
  todos, with an input line of its own:

  ```
  DEADLINES
  ┌──────────────────────────────┐
  │ 12-08 CVPR 2027 submission   │
  └──────────────────────────────┘
  ○ CVPR 2027 submission  @paper    Tue 8 Dec   13 days
  ○ TOEFL                 @exam     Sun 20 Dec  25 days
  ```

  - Type a date and a title, then Enter. The date may be `2026-12-08`,
    `12-08` (the next 8 December on or after today) or `12/08`; topdo
    writes it as `2026-12-08`.
  - ↑ ↓ pick a deadline; Enter ticks or unticks it; Ctrl+E edits it in
    the input line; Shift+Delete removes it.
- The open today column takes keys for this input line; Tab and Esc
  work as in the todo column.

## Sync

`ddl.txt` syncs as `todo.txt` does ([sync.md](sync.md)): the same
line-by-line three-way merge, its own base file
(`~/.local/state/topdo/ddl-base.txt`), and its own resource on the
server, `/ddl.txt`, beside `/todo.txt`. The server stays as dumb as
before: it now stores either of two named files.

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| A file of its own, `ddl.txt` | Priority (A) todos with a due date: a deadline isn't a step to act on, and would crowd the todo list |
| In the todo folder, synced | A "DDL" calendar in Akonadi: topdo can only read it, so no adding from the panel or the CLI |
| A date first, then the title | todo.txt's layout with `due:`: every line has a date, so it leads |
| `rec:yearly` for holidays | No repeats: a holiday would need a new line every year |

## Open questions

- `topdo ddl` and MCP tools to list and add deadlines.
- The project column could show a project's next deadline
  (`+AidWalk`: submission in 13 days).
