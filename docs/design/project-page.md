# The project page: an outcome and a header

Status: Decided, 2026-11-28. Extends [gtd.md](gtd.md#the-open-column)
and [timer.md](timer.md#a-projects-view).

Enter on a project card opens the project's view: a todo list. The card
showed why the project matters and how it is going; the view drops all
of that, just when you sit down to work on it. This design keeps a
header above the list, and gives every project one line that says what
done looks like.

## The outcome

GTD asks for a project's **outcome**: what the world looks like when
the project is done. One sentence is enough, and a short line keeps it
from turning into a document.

`projects.txt`, in the todo folder beside `todo.txt`, `ddl.txt` and
`time.txt`:

```
+AidWalk Paper accepted at CVPR 2027, code public
+topdo A todo.txt list in the Plasma top bar, synced to the phone
```

1. **One line is one outcome:** `+Project`, a space, then the outcome
   as free text.
2. **The first line for a project wins.** A later line for the same
   project is kept as written, counts nothing, and is listed under
   "unreadable" in the project column, as `time.txt` does (timer.md,
   rule 6). A line that doesn't start with `+word ` is treated the same.
3. **A project without a line has no outcome.** The header says so, faint:
   `no outcome yet · ⌃I writes what done looks like`; the cards leave the
   line out. `projects.txt` may be missing.
4. **A rename** of `+Old` to `+New` (format.md, rule 12) changes the
   project word in `projects.txt` too.
5. **Edits touch only their own line.** UTF-8, `\n` line endings, a
   final newline; writes are atomic and start from the file on disk.

## The header

```
 PROJECTS · NEXT · WAITING · SOMEDAY · INBOX · REVIEW
┌──────────────────────────────────────────────────┐
│ AidWalk                          CVPR in 12 days │
│ Paper accepted at CVPR 2027, code public         │  <- the outcome
│ ▕██████████░░░░░▏ 23/31     8 left · 0.7 a day   │  <- progress, pace
│ ▁▂▅▃▇▆▄█ 2 days ago            4 h 10 this week  │  <- 8 weeks, time
│ ▂▅▃▇▆▄█▅ time per week                           │  <- the timer's weeks
│ Fri 27  09:30–11:05  1 h 35  reading group       │  <- its last 3
│ Thu 26  14:10–15:00    50 min                    │     sessions
├──────────────────────────────────────────────────┤
│ > _                                              │  <- the input line
│ Paper                                            │
│   ✓ Run baselines                                │  <- the todo list,
│   ○ Write discussion                             │     keys unchanged
│ Supplementary material                           │
└──────────────────────────────────────────────────┘
```

- The header answers three questions: what is this for (the outcome),
  am I on track (progress, deadline, pace), am I moving (done todos per
  week, time spent, and for a project with sessions the timer's minutes
  per week for 8 weeks and its last 3 sessions with their notes).
- It takes at most a third of the column's height; the list gets the
  rest.
- Its lines are the card's (gtd.md, timer.md): the same `ProjectModel`
  row, drawn by the same QML, so the card and the header never disagree.
- **The header takes no focus.** The keys belong to the list, as they
  do now.
- **Ctrl+I edits the outcome:** a line in place of the header holds
  it; Enter writes it to `projects.txt`, an empty line removes it, Esc
  keeps it. On the cards, Ctrl+I does the same in the cards' input
  line, for the highlighted project.
- The cards show the outcome too, faint, under the project's name.
- A project without open todos has no card, so its header is its name
  alone.

## Where the logic lives

```
src/core/outcomes.h    parse projects.txt from a Document; set, remove and
        |              rename as Document -> Document edits
src/store/             projectsFilePath(dir); load, save, update as for ddl.txt
        |
src/qml/               ProjectModel: an `outcome` on every card, outcome() and
                       setOutcome(); it watches projects.txt
plasmoid/              ProjectSummary.qml, shared by the cards and the header
```

- Property tests: an edit changes only its own line; a rename changes
  only lines with the old word.
- `projects.txt` syncs as `ddl.txt` does: base file
  `projects-base.txt`, resource `/projects.txt`. The Worker learns a
  fourth file name and has to be deployed again.

## Rejected options

| Option | Why not |
|---|---|
| The outcome as a tag or a special todo in todo.txt | Other todo.txt apps would list it as a todo |
| A Markdown file per project | Invites a long document; the header holds one line |
| The header as a separate view (Page Down) | You lose sight of the outcome while working, which is the point |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| One outcome line per project in `projects.txt` | A special line in todo.txt: other apps list it |
| A header above the project's list, at most a third of the height | A view of its own: out of sight while working |

## Open questions

- Should a done project (every todo done) show its outcome as reached,
  for the weekly review?
