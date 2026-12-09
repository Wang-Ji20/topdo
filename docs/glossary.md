# Glossary

**ActivityWatch.** A time tracker that records which window has focus
and whether you are away. The today column shows its records as blocks;
see [design/activity.md](design/activity.md).

**ActivityWatch bucket.** ActivityWatch's store for the records of one watcher on one
computer, such as `aw-watcher-window_cdi`.

**AFK (away from keyboard).** ActivityWatch's word for a time without
keyboard or mouse input. topdo still counts the user as present while a
video plays; see [design/activity.md](design/activity.md).

**Agenda.** The list in the open today column of the shown day and the
6 days after it: events and deadlines per day. See
[design/calendar.md](design/calendar.md).

**App block.** A stretch of the day spent in one app, made from ActivityWatch's
records in 15-minute slots.

**Area.** A part of life that isn't a project, such as `body` or
`rest`: a session with `@body` belongs to it. The config file lists the
areas wrap-up offers. See [design/wrapup.md](design/wrapup.md).

**Cloudflare Access.** A Cloudflare service that puts a login, such as a
code sent by email, in front of a web address. See
[design/web.md](design/web.md).

**CMake preset.** A named set of build settings in `CMakePresets.json`, used
as `cmake --preset dev`.

**Config file.** `~/.config/topdo/topdo.conf`: the todo folder and the
panel's theme. See [user-manual.md](user-manual.md#configure-topdo).

**Context.** A word that starts with `@` in a todo, such as `@phone`:
where or how you do it.

**Date shorthand.** A short value of a date tag, such as `due:fri` or
`t:+3d`, that topdo turns into a `YYYY-MM-DD` date when it writes the
todo. See [design/input-line.md](design/input-line.md).

**Deadline (DDL).** A date that matters, such as a submission or an
exam, kept in `ddl.txt` in the todo folder rather than as a todo. See
[design/deadlines.md](design/deadlines.md).

**Done dots.** The grid in the open today column with one dot per day
for 26 weeks; its shade says how many todos were done that day. See
[design/project-today.md](design/project-today.md#done-dots).

**Drop line.** The line that shows, during a drag in the todo list, where
the dragged todo will land and at which level.

**Due date.** A `due:2026-11-21` word in a todo's text. The popup shows it
as a date.

**Earlier done todo.** A done todo finished more than 14 days ago, or
without a completion date. The todo column folds these into a row of
their own under the recent done todos; see
[design/widget.md](design/widget.md).

**Emscripten.** The compiler that turns C++ into WebAssembly. See
[design/web.md](design/web.md).

**Ensō.** A circle drawn in one brush stroke, from Zen. Wrap-up draws
one that closes as more of the day is sorted.

**Fold.** Hiding a todo's subtasks, or a whole group, in the todo
column. Folds live in `~/.local/state/topdo/folds`, not in todo.txt. See
[design/widget.md](design/widget.md#folding).

**Folder manual.** `README.md` in the todo folder, which topdo writes with a new
todo file: the format rules in short, by example.

**Free band.** A thin band in the open today column's timeline that
stands for two or more empty hours in a row: `3 h free`. See
[design/calendar.md](design/calendar.md#the-folded-timeline).

**Golden file.** A test input stored together with its expected output. The
test passes when the code produces exactly that output.

**GTD (Getting Things Done).** David Allen's method for keeping
everything you have to do in a few trusted lists, reviewed weekly. The
project column follows it; see [design/gtd.md](design/gtd.md).

**Inbox.** In GTD, what you wrote down and haven't sorted: an open
top-level todo with no project and no context.

**IndexedDB.** A browser's built-in database for a site's data. The web
page keeps the todo file there; see [design/web.md](design/web.md).

**Journal.** One Markdown file a day, `journal/2026-11-28.md` in the
todo folder, written in wrap-up or any editor. See
[design/wrapup.md](design/wrapup.md#the-journal-one-markdown-file-a-day).

**KDE Plasma.** The desktop environment topdo runs in: the top bar, the
dock, the wallpaper and the system settings.

**Later todo.** An open todo whose start date (`t:`) hasn't come yet. It
stays out of the badge and the GTD lists. See
[design/recurring.md](design/recurring.md).

**Line ending.** The characters that end a line: `\n` on Linux and macOS,
`\r\n` on Windows. topdo reads both and writes `\n`.

**MCP (Model Context Protocol).** An open protocol through which AI
assistants such as Claude call tools that a program offers. topdo's MCP
server offers tools to list, add and tick off todos.

**Next action.** The one thing to do next in a project (the first open
step of its current milestone), or a sorted single task. See
[design/gtd.md](design/gtd.md#next-actions).

**Night.** From the wrap-up time (22:00 by default) to 05:00 the next
morning. It belongs to the day it began on: at 01:00 on Sunday,
wrap-up looks back on Saturday. See [design/wrapup.md](design/wrapup.md#the-pass).

**OpenSSL.** The library that encrypts HTTPS connections. Qt uses it on
Android, where apps must bring their own copy; see
[user-manual.md](user-manual.md).

**Outcome.** One line in `projects.txt` that says what a project looks
like when done. See [design/project-page.md](design/project-page.md).

**Panel layer.** One level of the open panel: the overview, an open
column, a page in it such as a todo's detail, or a mode such as an edit.
Esc closes the top one; see [design/interaction.md](design/interaction.md).

**Panel pin.** A button and Ctrl+P that keep the panel open while another
window has the focus; see [design/interaction.md](design/interaction.md).

**Piece.** A stretch of the day in wrap-up: neighbouring active slots,
or at least 30 minutes away. Sorting it into a tray writes a session.

**Plan for today.** A `today:2026-11-25` tag on a todo: you mean to do it
that day. It counts only on that date. See
[design/format.md](design/format.md).

**Plasmoid.** A Plasma widget: a small program that lives in a panel or on
the desktop. topdo's badge and popup are one plasmoid.

**pnpm.** A package manager for JavaScript, like npm but sharing one
copy of each package. `worker/` and `web/` use it.

**Popup.** The window that opens when you click the badge, with the todo
list.

**Preview line.** The row under the panel's input line: suggestions
while you type a `+` or `@` word, otherwise how topdo will read the
line. See [design/completion.md](design/completion.md).

**Priority.** `(A) ` to `(Z) ` at the start of an open todo; A is the
highest. A done todo keeps it as a `pri:A` tag.

**Project.** A word that starts with `+` in a todo, such as `+Work`. The
panel groups todos by their first project.

**Property test.** A test that states a rule ("writing back an unchanged
file gives the same bytes") and checks it on many random inputs.

**QML.** Qt's language for user interfaces. Plasma widgets are written in it.

**Qt.** The C++ toolkit that KDE software is built on.

**React.** A JavaScript library that builds a page from components.
The web page uses it; see [design/web.md](design/web.md).

**Repeating todo.** A todo with a `rec:+1w` tag: ticking it writes a
copy for the next date. See [design/recurring.md](design/recurring.md).

**Section.** A group of the panel: the todos whose first project is the
same. Todos without a project come first.

**Session.** A stretch of time spent on a project, one line of
`time.txt`: `2026-11-28 09:30-11:05 +AidWalk`. A session without an end
runs. See [design/timer.md](design/timer.md).

**Session band.** A session drawn in the today column's actual lane: a pale
rectangle in the project's colour, with the day's blocks on top. See
[design/timer.md](design/timer.md).

**Sibling.** A todo with the same parent (or, at the top level, the same
group) as another.

**Stalled project.** A project with open todos but no next action,
because everything left is waiting.

**Start date.** A `t:2026-11-29` tag: the todo stays later until that
day. todo.txt apps call it a threshold date.

**Static assets.** Files a Cloudflare Worker hands out as they are,
without running its code: the web page and `core.wasm`. See
[design/web.md](design/web.md).

**Subtask.** A todo with a `p:1` tag, under the todo with `id:1`.

**Tailwind CSS.** A way to style a page with small utility classes and a
theme of named colours and sizes. See [design/web.md](design/web.md).

**Tag.** A `key:value` word in a todo, such as `due:2026-11-21`.

**Timer.** The running session of a project, started and stopped with
Ctrl+S in the project column or `topdo timer`. See
[design/timer.md](design/timer.md).

**Today focus.** What the today column shows large at rest: a near event,
else today's plan, else the running timer, else good night, plan done,
an invitation to plan, or all clear. See
[design/today-focus.md](design/today-focus.md).

**Todo file.** `todo.txt` in the todo folder: the todo.txt file that holds
the todos. Its format is defined in [design/format.md](design/format.md).

**Todo folder.** The folder that holds the todo file, by default
`~/Documents/todo/`. It is set in `~/.config/topdo/topdo.conf`.

**todo.txt.** A plain-text todo format, one todo per line, read by many
apps: <https://github.com/todotxt/todo.txt>.

**Top-bar badge.** The small label topdo shows in the top bar, for example
`● Write report · 3`. Clicking it opens the popup.

**Tray.** A target in wrap-up that pieces are sorted into: a project
or an area, drawn as a bucket that fills with the day's share. (Not
ActivityWatch's bucket, hence the other name.)

**TypeScript.** JavaScript with types, checked by its compiler `tsc`.
The web page is written in it; see [design/web.md](design/web.md).

**Usage access.** An Android permission, switched on in Android's
settings, that lets an app read when each app came to the front and left
it. The phone app reads the day from it. See
[design/phone.md](design/phone.md#activity-androids-usage-access).

**Web bridge.** `src/web/`: `answer()`, the one function the web page
calls in `core.wasm`, with JSON in and out. See [design/web.md](design/web.md).

**WebAssembly (wasm).** A compact program format that browsers run at
near native speed. The web page runs topdo's `core` built for it; see
[design/web.md](design/web.md).

**Weekly review.** GTD's weekly pass over the lists: empty the inbox,
give each project a next action, follow up what you wait for, look
through Someday/Maybe.

**Word completion.** Tab on a `+project` or `@context` word in the input
line writes the rest of a word the todo file already uses. See
[design/completion.md](design/completion.md).

**Wrap-up.** The evening pass over the day: sort it, look at it,
write the journal. See [design/wrapup.md](design/wrapup.md).
