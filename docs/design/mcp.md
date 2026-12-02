# The MCP server

Status: Decided, 2026-11-21. Roadmap milestone 4.

`topdo mcp` lets an AI assistant read and edit the todo file, and run
the timer. MCP (Model Context Protocol) is how assistants such as Claude
call tools that a program offers. The assistant starts `topdo mcp` as a child process and
talks to it over standard input and output; the server edits the same
`todo.txt` as the widget and the CLI, through the same store.

## Example

```
$ claude mcp add topdo -- topdo mcp
```

Then, in a conversation: "what's on my list?" calls `list_todos`; "add
'pay rent' to Home" calls `add_todo` with `project: "Home"`; "how long
did I spend on AidWalk this month?" calls `time_report` with `from` and
`to`.

## Protocol

- JSON-RPC 2.0, one message per line on standard input and output, UTF-8
  (the MCP "stdio" transport). Standard output carries nothing else;
  standard error is free for messages to a human.
- Methods: `initialize`, `ping`, `tools/list`, `tools/call`. Notifications
  (`notifications/initialized` and the like) get no answer.
- `initialize` answers with the protocol version the client asked for if
  topdo knows it (`2025-06-18`, `2025-03-26`, `2024-11-05`), otherwise
  the newest of them, and the capability `tools`.
- The server runs until standard input ends.

## Tools

Numbers are the todo numbers of `topdo list` ([cli.md](cli.md)): counting
from 1 in file order, open and done alike.

| Tool | Arguments | Does | Answers |
|---|---|---|---|
| `list_todos` | `all` (boolean, optional), `today` (boolean, optional) | lists the open todos (or all with `all`), or today's planned todos in plan order with `today` | one line per todo, `<number>  <line as written>`, as `topdo list` |
| `plan_todos` | `numbers` (array of integers), `day` (`YYYY-MM-DD`, optional; today if omitted), `unplan` (boolean, optional) | plans todos for `day`, or unplans them with `unplan: true` | `planned: 2, 5` or `unplanned: 2` |
| `reorder_today` | `number` (integer), `position` (integer, 1-based) | moves a todo planned for today to `position` in today's plan | `reordered: 5 -> 1` |
| `add_todo` | `text` (string); `project` or `under` (optional) | adds a todo, to a `+project` or as a subtask of todo `under` | `added: <line>` |
| `complete_todos` | `numbers` (array of integers) | ticks todos | `completed: 2, 5` |
| `reopen_todos` | `numbers` | unticks todos | `reopened: 2` |
| `edit_todo` | `number`, `text` | replaces a todo's text, keeping its `id:`, `p:` and `today:` tags unless the text has its own | `edited: <line>` |
| `remove_todos` | `numbers` | removes todos with their subtasks | `removed: 3; numbers after it have changed` |
| `timer_start` | `project` (string, with or without `+`), `note` (optional) | starts the timer on the project, stopping the running one ([timer.md](timer.md)) | `started: <line of time.txt>` |
| `timer_stop` | none | stops the running timer | `stopped`; an error if none runs |
| `time_report` | `from`, `to` (`YYYY-MM-DD`, optional; today if left out) | sums the timer's sessions | one line per project, `AidWalk  2 h 20`, the most first, then each area, `@body  1 h 10`, then `all  3 h 30`; a blank line; one line per day and project or area, `2026-11-27  AidWalk  1 h 35` |

- Every tool reads the file afresh, so it sees edits from the widget, the
  CLI or an editor. Numbers given together refer to the list as it was,
  as in the CLI.
- **Errors** of a tool call (a number that isn't a todo, an empty text,
  `project` with `under`, a file that can't be written) come back as a
  tool result with `isError: true` and the message, like `no todo 9`, so
  the assistant can read it and try again. Nothing is changed when any
  argument is wrong.
- Errors of the protocol (a line that isn't JSON, an unknown method,
  missing arguments of the wrong type) are JSON-RPC errors.

## Where it lives

- `src/mcp/` maps JSON-RPC messages to store calls and holds no logic of
  its own. The edits by number, shared with the CLI, live in `core`
  (`editTodos`); so do the timer's edits and sums (`timelog.h`). The
  timer tools work on `time.txt` beside `todo.txt`.
- `topdo mcp [--dir <folder>]` must have `mcp` as its first argument; the
  executable's `main()` hands those runs to the MCP server and all others
  to the CLI, so neither frontend includes the other.

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Tools that mirror the CLI commands | One tool that takes a CLI command line: the assistant would have to know the CLI's quoting |
| Plain-text answers, as `topdo list` prints | JSON answers: the assistant reads text well, and the CLI's output is already designed |
| Tool errors as results with `isError` | JSON-RPC errors: the assistant wouldn't see the message to correct itself |
| No resources or prompts | An MCP resource for the file: the tools cover reading, and one way is simpler |
| Hand-written JSON-RPC on Qt's JSON | An MCP SDK: none is packaged for C++ and Qt, and the protocol is small |
