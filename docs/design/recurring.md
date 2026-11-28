# Repeating todos: `t:` and `rec:`

Status: Decided, 2026-11-28.

Some chores come back on a schedule: mop the floor every Sunday, do the
laundry every other Monday, pay the rent and do the accounts at the end
of each month. Typing them again each time is easy to forget, and
keeping them in the list all the time swells the badge's count. This
design lets a todo stay out of sight until its day, and lets ticking it
write the next one.

## Example

```
Mop the floor t:2026-11-29 rec:+1w
Do the laundry t:2026-11-30 rec:+2w
Pay rent t:2026-11-30 rec:+1m
Do the accounts t:2026-11-30 rec:+1m
```

On Sunday 2026-11-29 "Mop the floor" shows up and counts in the badge.
Ticking it that evening turns the file into:

```
x 2026-11-29 Mop the floor t:2026-11-29 rec:+1w
Mop the floor t:2026-12-06 rec:+1w
Do the laundry t:2026-11-30 rec:+2w
...
```

The done line stays as the record that the floor was mopped; the new
line waits for the next Sunday. Monday 2026-11-30 starts the laundry's
two-week rhythm, so the laundry falls on every other Monday from there.
The rent falls on the last day of every month: 2026-12-31, 2027-01-31,
2027-02-28.

Both tags are the todo.txt community's: Simpletask and other apps read
`t:` as a threshold date and `rec:` as a repeat.

## Decision

- **`t:YYYY-MM-DD` is the start date.** Before that day the todo is
  *later*: it is out of the badge, the next todo and every GTD list, and
  the panel folds it away. On that day it becomes an ordinary open todo.
  `t:` works without `rec:` too, as a reminder that waits ("call the
  dentist after the 10th").
- **`rec:` repeats a todo when it is ticked.** Ticking marks the line
  done as always and writes a copy right after the todo's block, with
  its `t:` and `due:` moved to the next date. The rules are in
  [format.md](format.md#repeating-todos), rules 21 to 23.
- **`rec:+1w` keeps the schedule; `rec:1w` counts from the tick.** With
  `+` the next date follows the old one, so a floor mopped on Monday
  is due again on Sunday. Without `+` it counts from the day of the
  tick ("water the plants a week after the last time").
- **The next date is after today.** A chore skipped for three weeks
  comes back once, not three times; one done a day early doesn't come
  back the next day.
- **The last day of a month stays the last day.** `+1m` from
  2026-11-30 is 2026-12-31, not 2026-12-30. Other days keep their day of
  the month, cut to the month's length: 2027-01-30 `+1m` is 2027-02-28,
  and from there 2027-03-28, since the file keeps only the date.

## In the panel

- The todo column leaves later todos out and counts them in a row of
  their own above the done row, `▸ 4 later`. A click on it, or Ctrl+L,
  shows them in their places, as Ctrl+H shows done todos. A later row
  shows its start date small beside the title, `Sun 29 Nov`, and a
  repeating todo also `↻ 1w`. Typed text finds later todos too.
- The list follows the date: just after midnight the todos whose day
  has come appear and count in the badge.
- The GTD views (Next, Inbox, Waiting, Someday, a project) leave later
  todos out. A project whose open todos are all later has no next action
  but isn't stalled: nothing is waiting, it just isn't time yet.
- A todo doesn't enter the today column on its start date. Plan it with
  Ctrl+T as any other todo; `today:` and `t:` stay separate rules.
- Ticking works the same in the panel, `topdo done` and the MCP
  `complete_todos` tool, since the edit lives in `core`. `topdo list`
  prints later todos as written, like every open todo.

## Rejected options

| Option | Why not |
|---|---|
| Move the dates on the same line (no done line) | No record of what was done; chosen by the maintainer over keeping the file small |
| Calendar events for chores | A calendar event can't be ticked, and the calendar is for fixed times |
| `due:` as the day a todo shows | A due date is a deadline: the todo would show as late the next day |
| A `rec:` without `t:` keeps showing | Every chore would sit in the badge's count all week |
| Copies for every missed date | A skipped chore isn't three chores |
| The copy at the end of the file (rule 13) | It would land far from its history, and a subtask would leave its parent |

## Open questions

- Ticking a repeating todo on two devices before they sync writes two
  copies. Nothing is lost; you remove one by hand.
- The weekly review could list what was done that week, the repeating
  chores among it.
