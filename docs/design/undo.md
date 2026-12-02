# Undo

Status: Draft, 2026-12-02. Extends [widget.md](widget.md) and
[interaction.md](interaction.md).

Decision: Ctrl+Z undoes the panel's last edit of `todo.txt`, whatever it
was: a tick, an edit of the text, a plan, a move, an add or a removal.
Each edit keeps the file as it was before and after; undo merges the step
back from "after" to "before" into the file on disk, with the merge that
sync uses, and refuses when the lines it would change have changed since.
Main rejected option: an inverse edit per kind of edit (untick for tick,
move back for move): a dozen functions to write and keep right, where one
merge covers them all.

## What the user sees

- **Ctrl+Z, with the input empty,** undoes the last edit the panel made
  to the todo file. Again for the one before. With text typed, Ctrl+Z
  stays the text field's (interaction.md, "Keys in the input line").
- **Every edit counts:** tick and untick (a repeating todo's copy
  included), edit, add, add a subtask, remove, plan for today and the
  plan's order, `@waiting`, `@someday`, priority, move and drag.
- The hint line says what was undone: `undid: tick "Buy milk"`.
- **Nothing to undo,** or a step that no longer applies: the hint line
  says so, `nothing to undo` or `can't undo: "Buy milk" changed since`,
  and the step is dropped.
- The steps last while Plasma runs, at most 100; the oldest goes first.
- No redo. Undo is the safety net for a slip; a redo key is one more
  thing to learn for a rare case.

## How it works

```
edit:   before ──(the edit)──> after          kept as one step
undo:   merge3(base = after, local = file on disk, remote = before)
```

1. **A step** is the pair of documents the store's update saw: the file
   as read from disk just before the edit, and as written. `TodoModel`
   keeps a stack of steps; `store` and `core` stay as they are.
2. **Undo is an edit like any other:** it goes through the store's update,
   which starts from the file on disk, so it never overwrites a change
   made since (AGENTS.md, "Never lose the user's data").
3. **The merge** takes the step's change, after to before, and applies it
   to the file on disk. With no change since, the result is `before`
   exactly. With changes to other lines since, from sync, the command
   line or another column, they stay.
4. **A step no longer applies** if a line the edit wrote, a line of
   `after` that `before` doesn't have, is no longer in the file on disk.
   Then the merge would keep both versions of that line, so undo refuses
   instead and changes nothing.
5. **Each todo list has its own steps:** the todo column's, and the
   project column's lists. Ctrl+Z undoes the edits made in the list it is
   pressed in.

The removal undo of today (`undoRemove()` and its block of lines) becomes
one case of the general step and goes away.

## Rejected options

| Chosen | Rejected |
|---|---|
| One merge for every kind of edit | An inverse function per edit: more code, each with its own bugs |
| Refuse a step whose lines changed since | Merge anyway: both versions of the line would stay, a duplicate todo |
| Undo through the store's update | Write `before` back: loses whatever changed on disk since |
| No redo | Ctrl+Shift+Z: rare, and one more key |

## Open questions

- Should the project column's lists share the todo column's steps, so
  Ctrl+Z anywhere undoes the last edit anywhere? Separate stacks are
  simpler and match where the user looks.
