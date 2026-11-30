# The input line: date shorthands

Status: Decided, 2026-11-30. Roadmap milestone 6 (PLAN.md, milestone 10).

Dates in todo.txt are written `YYYY-MM-DD`. Typing `due:2026-12-04` for
"Friday" is slow, and you have to know the date. Shorthands let you type
`due:fri`, and topdo writes the date.

## Decision: topdo expands shorthands when it writes the text

When you add or edit a todo, topdo replaces a shorthand date with the
real date before it writes the line. The file only ever holds
`YYYY-MM-DD`, so the format ([format.md](format.md)) doesn't change, and
other todo.txt apps read the dates as before.

```
you type     Call the bank due:fri t:+3d
topdo writes Call the bank due:2026-12-04 t:2026-12-03
             (on Monday 2026-11-30)
```

## Rules

1. **Shorthands work in the date tags** `due:`, `t:`, `wait:` and
   `today:`, as whole words. The value after the colon can be:

   | Value | Date |
   |---|---|
   | `today` | today |
   | `tomorrow`, `tom` | tomorrow |
   | `mon` … `sun`, `monday` … `sunday` | the next such day after today: on a Friday, `fri` is a week on |
   | `MM-DD`, as `12-08` | that day this year, or next year if it has passed; `02-29` the next leap year's |
   | `+Nd`, `+Nw`, `+Nm`, `+Ny`, N from 1 to 999 | N days, weeks, months or years from today, stepped as `rec:` steps them ([format.md](format.md), rule 23) |

2. **Case doesn't count**: `due:Fri` and `DUE:FRI` work too. The tag
   keeps the case you typed; topdo replaces only the value.
3. **Anything else stays as written**: a full date, a date that doesn't
   exist (`due:02-30`), or plain text (`due:soon`).
4. **Where:** the panel's input line, when Enter adds a todo or a
   subtask or saves an edit; the deadline input, as its leading date
   ([deadlines.md](deadlines.md)); `topdo add` and `topdo edit` on the command
   line. The phone app shares the panel's input line.
5. **Not in the MCP server.** An assistant writes real dates, and an
   assistant's words land in the file as it sent them.

Weekday names are English, whatever the desktop's language: the tags
are English too, and one set of names is easy to predict.

## Rejected options

| Option | Why not |
|---|---|
| Natural language: `next friday`, `in 3 days` | More rules than a user can predict, and spaces would split a tag's value |
| Keep the shorthand in the file, read it on every load | `due:fri` would mean another day each week, and other todo.txt apps can't read it |
| Weekday names in the desktop's language | Two sets of names to remember; the tags themselves are English |
| Expand in the MCP server too | An assistant writes real dates; changing its words would surprise it |

## Open questions

- Completion of `+projects` and `@contexts` in the input line.
- A preview under the input line of how topdo will read it: the title,
  the dates, the project.
