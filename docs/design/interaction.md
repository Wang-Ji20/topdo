# Interaction: layers, Esc, pin and copy

Status: Decided, 2026-12-02. Extends [widget.md](widget.md) and
[todo-detail.md](todo-detail.md).

Decision: the panel is a stack of panel layers, and Esc closes the top one.
The panel opens again where it was left if it was closed less than 5 minutes
ago, a panel pin keeps it open when another window takes the focus, and every
todo's text can be copied.
Main rejected option: a navigation framework (a stack object that every page
registers with); the chain of key handlers already is that stack.

## The layers

From the bottom to the top:

```
panel            closed or open; pinned or not
└─ overview      three columns at rest
   └─ column     todo, project or today, opened
      └─ page    a todo's detail, an opened project, the review, another day
         └─ mode the key sheet, an edit, a new subtask, a drag,
                 completion suggestions, typed text
```

Wrap-up (Ctrl+U) takes the place of the columns; its steps are one page.

### Esc closes the top layer

Each layer handles Esc only while it has something of its own to close;
otherwise the key goes down to the layer under it. Qt already passes a key
that an item leaves alone to its parent, so a layer needs no more than:

```
if (Esc and I have something open) { close it; accept }
```

The rule, from the top:

| The top layer is | Esc |
|---|---|
| a mode (key sheet, edit, subtask, drag, suggestions) | ends the mode, cancelling an edit |
| typed text in an input line | clears it |
| a todo's detail, opened from another detail | goes back to that detail |
| a todo's detail, opened from the list | goes back to the list |
| an opened project | goes back to the cards or the list it was opened from |
| a list opened from the review | goes back to the review |
| another day in the today column | goes back to today |
| an open column | goes back to the overview |
| the overview | closes the panel, pinned or not |

On the phone, Back does what Esc does, down to the column; the app has no
overview to close.

What changes from today:

- **Detail to detail.** A click on a parent or subtask in the detail page
  opens that todo's detail. Esc now goes back along the trail of details
  instead of straight to the list.

Every other row already holds; the rule writes it down, and tests keep it.

## Opening again

Closing the panel, by Esc on the overview, a click elsewhere or the badge,
keeps every layer as it is. Opening it again:

- **within 5 minutes:** the same column, page, highlighted todo and typed
  text, with the keyboard focus where it was;
- **after 5 minutes:** the overview, as now, each column back at rest.

The panel's items stay alive while it is hidden, so keeping the state means
not resetting it: the panel notes when it closed, and on opening resets
only if that is more than 5 minutes ago. A fixed time, not a setting: it
is long enough to look something up and short enough that a new start finds
the calm overview.

## The pin

A pin button, `window-pin` from the icon theme so it follows the theme,
sits at the right end of the panel's tab row and in the overview's corner.
**Ctrl+P** toggles it too.

- **Pinned:** the panel stays open when another window takes the focus.
  A click on it gives it the focus back. The pin shows in the accent
  colour.
- **Esc on the overview and the badge still close it.** A pinned panel
  that cannot be closed from the keyboard is a trap.
- The pin lasts while Plasma runs. It is a habit of the moment, not a
  setting worth a configuration file.
- The phone has no pin: the app is a window of its own.

## Copying text

| Where | How | What |
|---|---|---|
| The todo list | Ctrl+C | the highlighted todo's title |
| The todo list | Ctrl+Shift+C | its whole line, as in the file |
| An input line with selected text | Ctrl+C | the selection, as in any text field |
| The detail page | select with the mouse, Ctrl+C | the selection |
| The phone | hold a todo: the menu's *Copy* | its title |

- In the list, a drag moves a todo and a click selects it, so the rows
  stay plain text that the mouse cannot select. The keys copy instead.
- The detail page's fields become read-only text that the mouse can
  select. The title is an input line already.
- The model copies, through `TodoModel::copy(row, whole)`: QML has no
  clipboard of its own, and the whole line is the store's to give.

## Keys in the input line

The todo column's input line holds both typed text and the column's keys.
While it holds text, the keys a text field needs win:

| Key | With text typed | With the input empty |
|---|---|---|
| ← → | the cursor, as the text field moves it; at either end, nothing | switch columns |
| Shift+← → | select text | switch columns |
| Ctrl+← → | the cursor by a word | fold, unfold |
| Ctrl+Z | undo the typing | undo a removal |
| Ctrl+C | copy the selection, or the todo's title if none | copy the todo's title |

Today the column moves the cursor itself, one character at a time, for
← → and their modifiers alike, so Shift+← cannot select and Ctrl+← cannot
jump a word. The fix lets the text field handle the arrows and swallows
them only at either end of the text, so they don't switch columns.

## The hint line

The hint line follows the top layer. Today the panel learns the todo
column's modes through three flags (`todoEditing`, `todoAddingSubtask`,
`todoDetail`) and builds every column's hints itself. Instead, each column
offers a `hint` property for its top layer, and the panel shows a notice
or the open column's hint.

## Rejected options

| Chosen | Rejected |
|---|---|
| Esc through the chain of key handlers | A navigation stack object every page registers with: more machinery for the same behaviour |
| Keep the state for 5 minutes | Always keep it: a panel opened the next morning on yesterday's filter. Never keep it (today): a look elsewhere costs the place in the list |
| A pin for the session | A setting saved to disk: a pin is for the task at hand |
| Copy keys in the list | Selectable rows: they fight the click that selects and the drag that moves |

## Open questions

- Should a pinned panel keep the keyboard focus after a click elsewhere
  comes back to it, or wait for a click on the panel? Check in the real
  top bar.
