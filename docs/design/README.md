# Designs

One document per design decision. Each starts with its status: `Draft`,
`Decided` or `Superseded`, with the date.

| Design | Status |
|---|---|
| [format.md](format.md): the todo file format | Decided |
| [cli.md](cli.md): the `topdo` command | Decided |
| [widget.md](widget.md): the Plasma widget | Decided |
| [project-today.md](project-today.md): where the project and today columns get their data | Decided |
| [mcp.md](mcp.md): the `topdo mcp` server for AI assistants | Decided |
| [activity.md](activity.md): how the day really went, from ActivityWatch | Decided |
| [sync.md](sync.md): sync between devices through Cloudflare R2 and Workers | Decided |
| [phone.md](phone.md): topdo as an Android app | Decided |
| [deadlines.md](deadlines.md): deadlines in `ddl.txt`, on the today column | Decided |
| [gtd.md](gtd.md): the project column as a GTD system: inbox, next actions, waiting, someday, review | Decided |
| [calendar.md](calendar.md): the today column as a calendar: any day, a folded timeline, month and agenda | Decided |
| [timer.md](timer.md): a timer per project in `time.txt`, on the badge, the today column and the project cards | Decided |
| [recurring.md](recurring.md): repeating todos with `t:` and `rec:`, hidden until their day | Decided |
| [project-page.md](project-page.md): a project's outcome in `projects.txt`, and a header above its todos | Decided |
| [wrapup.md](wrapup.md): the evening wrap-up: sort the day into projects and areas, look back, write a journal | Decided |
| [input-line.md](input-line.md): date shorthands such as `due:fri`, expanded when a todo is written | Decided |
| [completion.md](completion.md): the input line completes `+projects` and `@contexts` and previews how it will be read | Decided |
| [today-focus.md](today-focus.md): the today column shows an event only when near, else today's plan, the timer or good night | Decided |
| [today-plan.md](today-plan.md): today's plan view, explicit `today:YYYY-MM-DD.N` order, badge priority, CLI and MCP | Decided |
| [todo-detail.md](todo-detail.md): click selects, circle ticks, and double-click or Ctrl+O opens a todo detail page | Decided |
| [interaction.md](interaction.md): the panel's layers, what Esc closes, opening where it was left, the pin, copying text | Decided |
| [undo.md](undo.md): Ctrl+Z undoes any edit of the panel, by merging it back | Draft |
| [web.md](web.md): a TypeScript and React page over `core` built for WebAssembly, in any browser, served by the sync Worker | Decided |
