# Roadmap

Each milestone ends in something usable. Bigger scope changes go here first.

1. ~~**Core and store.**~~ Done. Parse, edit and save a todo file safely. Details in
   [PLAN.md](PLAN.md).
2. ~~**Command line.**~~ Done. `topdo list`, `topdo add`, `topdo done`: the first way
   to use topdo for real, and a test bed for the store.
3. ~~**Plasma widget.**~~ Done. The badge in the middle of the top bar and a panel
   with three cards: todo (overview, then quick-add, tick off and edit),
   project and today, the last two as stubs at first. Installed and placed
   by the dotfiles.
3a. ~~**todo.txt**~~ (2026-11-21). Done. The todo file becomes a todo.txt file, so
   other todo.txt apps share it: subtasks by `id:`/`p:` tags, groups by
   `+project`, a manual in the todo folder. See
   [docs/design/format.md](docs/design/format.md).
4. ~~**MCP server.**~~ Done. `topdo mcp` offers list, add, tick, edit and
   remove tools to AI assistants.
5. ~~**Project and today cards with real data.**~~ Done: the project card
   shows a +project of todo.txt, the today card the KDE calendar. See
   [docs/design/project-today.md](docs/design/project-today.md).
6. **Grow with use.** Under way: the today column shows how the day really
   went, from ActivityWatch ([docs/design/activity.md](docs/design/activity.md)).
   The today column becomes a small calendar
   ([docs/design/calendar.md](docs/design/calendar.md)), and the project
   column a GTD system ([docs/design/gtd.md](docs/design/gtd.md)), with a
   timer per project in `time.txt`
   ([docs/design/timer.md](docs/design/timer.md)). Candidates:
   priorities in the panel, a global
   shortcut, more widgets in the popup.
7. ~~**Sync**~~ (2026-11-22). Done. Every device keeps a copy of todo.txt and syncs
   it through a Cloudflare Worker and R2, with a line-by-line three-way
   merge that never drops a line. See [docs/design/sync.md](docs/design/sync.md).
8. **Phone.** topdo as an Android app from the same core, store and QML
   columns, synced by milestone 7, with a home-screen badge. See
   [docs/design/phone.md](docs/design/phone.md).
9. ~~**Repeating todos**~~ (2026-11-28). Done. Chores on a schedule with `t:` and
   `rec:`: hidden until their day, repeated when ticked. See
   [docs/design/recurring.md](docs/design/recurring.md).
10. ~~**Project page**~~ (2026-11-28). Done. A one-line outcome per project in
   `projects.txt`, and a header with the outcome and the card's numbers
   above the project's todos. See
   [docs/design/project-page.md](docs/design/project-page.md).
11. ~~**Wrap-up**~~ (2026-11-28). Done. An evening pass: sort the day's pieces into
   projects and areas, look at where it went, write the day's journal.
   See [docs/design/wrapup.md](docs/design/wrapup.md).
12. ~~**Today's focus**~~ (2026-11-28). Done. The today column shows an event only
   when it is near; otherwise today's plan, the running timer, or good
   night, and its strip draws the timer's sessions. See
   [docs/design/today-focus.md](docs/design/today-focus.md).
13. ~~**Today's plan: view and order**~~ (2026-12-01). Done. A dedicated TODAY
   view in the todo column, explicit `today:YYYY-MM-DD.N` order, badge priority
   for the first open planned todo, and CLI/MCP support. See
   [docs/design/today-plan.md](docs/design/today-plan.md).
14. **Interaction review.** One rule for the panel's layers: Esc closes
   the top one, the panel opens where it was left, a pin keeps it open,
   and every todo's text can be copied. The QML loses the logic it has
   gathered, and the todo list shows only recently done todos. Details in
   [PLAN.md](PLAN.md), milestone 20.
15. **Web.** topdo in any browser from one address, so devices without
   KDE or Android reach the list: a TypeScript and React page over `core`
   built for WebAssembly, served by the sync Worker. In stages: the todo column,
   then the other columns, then a decision on the desktop and the phone.
   See [docs/design/web.md](docs/design/web.md).
