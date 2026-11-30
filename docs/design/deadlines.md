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
2026-12-04 Group meeting slides rec:1w
x 2026-11-20 Visa documents @application
```

The today column at rest, on 2026-11-25:

```
DEADLINES
┃ Group meeting slides             9 d
┃ ● AidWalk
┃ CVPR 2027 submission            13 d
┃ TOEFL                           25 d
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
4. **`rec:` repeats the date.** Its value is a step: a whole number
   from 1 to 999 and a unit, `d` days, `w` weeks, `m` months or `y`
   years, as in a todo's `rec:` ([format.md](format.md), rule 22): `rec:1w`,
   `rec:2w`, `rec:1m`. A `+` in front means nothing more here, so the
   todo's `rec:+1w` works too. `rec:weekly`, `rec:monthly` and
   `rec:yearly` are `1w`, `1m` and `1y`.
   - The dates of a repeating deadline are its date, then its date plus
     one step, two steps, and so on. It counts down to the first of them
     on or after today, so it never shows as late.
   - A month or a year keeps the day of the month, cut to the month's
     length, counted from the written date each time: a deadline on 31
     January falls on 28 February, then 31 March. 29 February falls on
     28 February in other years.
   - Before its date, a repeating deadline counts down to its date.
   - Any other `rec:` value is plain text; only the first one counts.
   - `x` ends the series, as for any deadline (rule 2).
5. **Order:** by the next date, nearest first. A deadline whose date has
   passed, and that doesn't repeat, shows as late for 7 days, then only
   in the open column's list of past deadlines.
6. **Edits touch only their own line**, as in todo.txt (format.md, rule
   12). The file is UTF-8 with `\n` line endings and a final newline;
   writes are atomic and start from the file on disk.

## In the panel

- **At rest**, the today column shows the 3 nearest open deadlines as
  horizontal bars, each with a coloured left edge, its `+project` and
  title on the left, and a large day countdown on the right: within 14
  days with a soft soon tint, within 7 days in the soon colour, and from
  the day itself on in the late colour.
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
    `12-08` (the next 8 December on or after today) or `12/08`, or a
    date shorthand ([input-line.md](input-line.md)): `fri`, `tom`,
    `+3d`. topdo writes it as `2026-12-08`. `fri Group meeting slides
    rec:1w` adds a weekly deadline.
  - Tab completes `+project` and `@kind` words, and a line under the
    input shows the day Enter will add and its countdown
    ([completion.md](completion.md)).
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
| `rec:` steps, as todos have them (2026-11-30) | `rec:yearly` alone (the first design): a weekly report or a monthly bill needed a new line each time |
| A repeat counts from its written date, and starts there | Anniversaries before the date too (as `rec:yearly` did at first): a weekly deadline written for next Thursday would show this Thursday |

## Open questions

- Ticking a repeating deadline ends it. "Done for this time", so that it
  counts down to the next date at once, may be worth a key later.
- `topdo ddl` and MCP tools to list and add deadlines.
- The project column could show a project's next deadline
  (`+AidWalk`: submission in 13 days).
