# The input line: completion and preview

Status: Decided, 2026-11-30. Roadmap milestone 6 (PLAN.md, milestone 10).

Two small helps for the panel's input line ([widget.md](widget.md)):

- **Word completion:** type `+Ho`, press Tab, and the line reads `+Holiday `.
  You don't have to remember how you spelled a project, and a typo
  doesn't start a new group by accident.
- **Preview:** before you press Enter, one line under the input shows
  how topdo will read what you typed: the title, the group, the dates.
  A shorthand such as `due:fri` ([input-line.md](input-line.md)) shows
  the date it will become, and a mistake such as `due:frii` shows before
  it lands in the file.

Both only read: neither writes to a file, and the format
([format.md](format.md)) doesn't change.

## Example

On Monday 2026-11-30, the todo file names `+Holiday`, `+Home` and
`+AidWalk`. Completing a project:

```
┌─ TODO ──────────────────────────────────────── 5 open ─┐
│ ┌───────────────────────────────────────────────────┐ │
│ │ todo  Book hotel +Ho▏                             │ │
│ └───────────────────────────────────────────────────┘ │
│   ⇥ +Holiday  +Home                                   │  <- the preview line, as suggestions
│  3 ▢ Plan trip                                        │
│  ...                                                  │
```

Tab writes the first suggestion; a second Tab right after puts the next
one in its place:

```
│ │ todo  Book hotel +Holiday ▏                       │ │
│   Book hotel   HOLIDAY                                │
```

Then the dates:

```
│ │ todo  Book hotel +Holiday due:fri rec:1w▏         │ │
│   Book hotel  HOLIDAY · due Fri 12-04 · every week after done
```

And a value that isn't a date:

```
│ │ todo  Book hotel due:frii▏                        │ │
│   Book hotel due:frii   due:frii is not a date        │
```

## Decision: one quiet line under the input

The line under the input shows either the suggestions, while you type a
`+project` or `@context` word, or the preview, while the text holds
something topdo reads. Tab takes a suggestion, and only while
suggestions show; Enter keeps its one meaning, to add or save.

Main rejected option: a drop-down list at the cursor, picked with ↑ ↓
and Enter, as in a code editor. It would take ↑ ↓ and Enter from the todo
list, so the same key would do two things depending on a pop-up.

## Rules

### Completion

1. **Completion starts on a word that begins with `+` or `@`**, while the
   cursor stands at its end. The sigil alone counts: `+` lists projects.
2. **Suggestions come from todo.txt:** every `+project` word for `+`,
   every `@context` word for `@`, on open and done todos alike, so a
   project you haven't touched for a while still completes.
3. **A suggestion starts with what you typed**, case ignored: `+ho`
   suggests `+Holiday` and `+Home`, not `+AidWalk`. No fuzzy matching:
   you can predict the list from the letters you typed.
4. **Order:** the word on the most open todos first, then by name. A
   project you work on comes before an old one.
5. **No suggestion, no list.** A word that matches nothing is a new
   project or context, and topdo lets you type it. A word that already
   equals its only suggestion shows no list either.
6. **Keys, while suggestions show:**

   | Key | Does |
   |---|---|
   | Tab | replaces the word with the first suggestion and a space |
   | Tab again, right after | replaces it with the next suggestion, in a circle |
   | Shift+Tab right after | the previous suggestion |
   | Esc | hides the suggestions until the next word; the text stays |
   | any other key | does what it always does |

   With no suggestions on the line, Tab and Shift+Tab switch columns as
   before ([widget.md](widget.md)). Inside an edit or a new subtask,
   Tab without suggestions still does nothing.
7. **The current suggestion is in the accent colour:** the first before
   Tab, then the one in the text. The line shows as many as fit, then
   `…`.
8. **A click on a suggestion takes it**, the same as Tab. On the phone a
   tap does; the phone has no Tab key.

### Preview

9. **The preview shows while the text holds something topdo reads:** a
   priority `(A) `, a `+project`, an `@context`, a `rec:` step, or a word
   with one of the date keys `due:`, `t:`, `wait:` or `today:`, a date or
   not. Plain words alone show no preview, since it would only repeat
   them.
10. **It reads the text as Enter would write it:** shorthands expanded
    ([input-line.md](input-line.md)), then read by the rules of
    [format.md](format.md). In order:

    | Part | Shown as |
    |---|---|
    | the title (rule 9) | as written |
    | the group (rule 10) | the project in capitals, as the list's heading: `HOLIDAY` |
    | other projects, the contexts | small, as the row shows them: `+Home`, `@phone` |
    | `(A)` | `A` |
    | `due:` | `due Fri 12-04`, the date always written out, so you can check a shorthand |
    | `t:` | `starts Thu 12-03` |
    | `today:` | `for today`, or `for Fri 12-04` |
    | `wait:` | `follow up Fri 12-04` |
    | `rec:` | `every week after done` for `rec:1w`, `every week` for `rec:+1w` (format.md rule 23) |

11. **A date tag whose value is no date says so**, in the late
    colour of `Style`: `due:frii is not a date`. The word stays in the
    title, as format.md rule 5 reads it. Only the four date keys of rule
    9 are checked; any other `key:value` is a tag like any other.
12. **A subtask's group is its parent's** (format.md rule 10): while you
    write a new subtask, the preview shows the parent's group, whatever
    project the text names.
13. **Where:** while adding, while writing a subtask, and while editing.
    While the input only filters, the preview shows what Enter on the
    add row would write.

### Both

14. **The preview line has one row**, under the input line; the list
    starts below it. The row is there only while it shows something, so
    an empty or plain input looks as it does now.
15. **The deadline input** ([deadlines.md](deadlines.md)) completes
    `+project` and `@kind` words by the same rules, from `ddl.txt` and
    todo.txt, and previews its leading date: `Fri 12-04 · in 4 days ·
    every week`, or `no date` when it has none.
16. **Not on the command line.** `topdo add` and `topdo edit` take the
    whole line at once; the shell completes what it can. The MCP server
    doesn't need them either.

## How it is built

- `core/completion.h` holds two pure functions:
  - `completions(openTexts, otherTexts, word)`: the suggestions for a
    `+` or `@` word, by rules 2 to 5, from the texts of open todos and
    of everything else (done todos, deadlines).
  - `readInput(text, today, group)`: what Enter would write, read as a
    todo. It expands the shorthands, reads the line by format.md, and
    returns the parts of rule 10 and the date words that aren't dates
    (rule 11). `group` is a subtask's parent's group (rule 12).
- `TodoModel` passes them on as invokables, `completions()` and
  `preview()`; `DeadlineModel` offers its deadlines' texts for the
  deadline input's completion, and `preview()` for its date. QML only
  writes the dates as `Fri 12-04` and draws the row. Which word the
  cursor stands at is QML's: it knows the cursor.
- `TodoInput.qml` is the input box with its preview line, and handles
  the completion keys; it hands every other key to its column. The todo
  column (and so the project column's lists and the phone) and the
  deadline input use it.
- Tests: `core` unit tests and a property test (every suggestion starts
  with the typed word; `readInput` of a written line gives back its
  todo's parts); Qt Quick tests with real Tab presses, as for the other
  keys.

## Rejected options

| Option | Why not |
|---|---|
| A drop-down at the cursor, picked with ↑ ↓ and Enter | ↑ ↓ and Enter already move and tick in the list; one key, two meanings |
| Enter takes a suggestion | Enter would add the todo one time and complete the next |
| Fuzzy matching (`+hl` finds `+Holiday`) | You can't predict the list from what you typed |
| Suggestions from open todos only | A project you return to after a month would not complete |
| A preview always shown | For plain words it repeats the input and pushes the list down for nothing |
| A preview in the add row | The add row sits at the end of the list, often out of sight, and isn't there while editing |
| Completion and preview in `topdo add` | The shell already completes; a command reads its whole line at once |

## Open questions

- Complete tag keys and date values too: `du` → `due:`, `due:f` →
  `due:fri`?
- Order suggestions by when the word was last used, rather than by
  open todos?
- Should `+` suggest the configured areas (`areas=` in topdo.conf,
  [wrapup.md](wrapup.md)), which sessions use but todos rarely do?
