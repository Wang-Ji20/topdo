# topdo in a web browser

Status: Decided, 2026-12-09. Extends [phone.md](phone.md) and
[sync.md](sync.md).

Decision: a web page in TypeScript and React shows the list in any browser; the
format rules run in the C++ `core`, compiled to WebAssembly, behind a
small interface of plain functions. The Worker that syncs the list serves
the page. The desktop widget and the phone app stay as they are for now.
Main rejected option: the phone's Qt Quick app built for the browser.
The spike showed that Chinese input methods don't work in it.

## Why

The Plasma widget needs KDE, and the phone app needs Android. A work
laptop, a borrowed computer or a tablet has neither, but each has a
browser. A web address is the one thing every device can open.

## The spike: Qt Quick in a browser

The first plan built the phone app with Qt for WebAssembly (2026-12-09).
`TodoOpen` alone compiled at once, but:

| Check | Result |
|---|---|
| Chinese input (fcitx5 pinyin) | **fails**: Qt draws its own text fields and gets no usable input from the browser's input methods |
| Chinese glyphs | Qt in the browser doesn't use the system's fonts; Chinese needs a bundled CJK font of 10 MiB or more |
| size | 27.2 MiB with Qt Quick Controls, 23.2 MiB without: near the 25 MiB per file the Worker can serve |

An HTML page has none of these problems: the browser handles input
methods and fonts itself, and `core` alone, without Qt Quick, is a few
MiB.

## Decision: a TypeScript page over core.wasm

**WebAssembly** (wasm) is a compact program format that every modern
browser runs at near native speed. **Emscripten** compiles C++ to it.
**TypeScript** is JavaScript with types, checked by its compiler `tsc`.
**React** builds the page from components; **Tailwind CSS** styles them
with small utility classes and a theme of named colours and sizes.

```
 browser
   page (TypeScript, React, Tailwind) shows the list, reads input, stores, syncs
        |   calls with JSON, typed by web/src/topdo.ts
   core.wasm: src/web/ + src/core/   parse, list, edit, render, merge3
        |
 Worker: /todo.txt, and the page's files as static assets
```

- **The format keeps one home.** The page never parses or edits a todo
  line. It hands the file's text and an edit to `core.wasm` and gets the
  new text back.
- **The page owns I/O.** Saving to the browser's storage and talking to
  the Worker are the page's job, as the file is the store's job on the
  desktop. `core.wasm` is pure: text in, text or JSON out.
- **The look follows the widget's.** The paper theme's colours, fonts and
  sizes come from `Style.qml`. The Tailwind theme in `web/src/index.css`
  copies them, so a class such as `text-ink` or `bg-paper` means what
  `Style.qml` means. A comment in each file points at the other.

## The web bridge: src/web/

`src/web/` is a frontend like `src/cli/` and `src/mcp/`. It includes only
`core` and translates between JSON and core's value types, and nothing
more. Its one function, `answer()`, takes a JSON request and returns a
JSON answer; the request's `call` names what to do:

| Call | Takes | Returns |
|---|---|---|
| `listView` | the file, today's date, the view, the filter, what to show, the folds | the rows the todo column shows, and the later and earlier done counts |
| `applyEdit` | the file, today's date, the view, an edit | the new file |
| `merge` | base, local and remote files | the merged file ([sync.md](sync.md)) |

A request that can't be answered gets `{"error": "..."}`. An **edit** is
a JSON object such as `{"kind": "done", "number": 4, "done": true}` or
`{"kind": "subtask", "number": 2, "text": "Oat milk"}`. Stage 1 has the
kinds add, subtask, done, text and remove; the panel's others (plan,
priority, waiting, someday, move) follow with their golden files.
`bridge.h` lists every field.

Which todos a view lists was already in `core` (`viewTodos`); what each
row shows moved there from `TodoModel` (`listrows.h`), so the panel and
the bridge call the same `rowShown`.

### Keeping both sides in step

The JSON between the bridge and the page is a second contract, beside
[format.md](format.md). Golden files and the type checker hold both
sides to it:

```
tests/data/web/done.txt        the file (optional)
tests/data/web/done.in.json    the request, without the file
tests/data/web/done.out.json   the expected answer
        |                              |
 C++: tst_web (QTest) runs the      TypeScript: web/test/golden.test.ts runs
 bridge natively, compares answers  core.wasm on them, and checks every
                                    request and answer has exactly the
                                    fields of the types in web/src/topdo.ts
```

The test checks the fields against maps such as `Fields<Row>`, which the
types define: a field added to a type and not to its map fails `tsc`, and
a field missing from the JSON, or one it has and the map lacks, fails
the test.

- The bridge compiles natively too, so `ctest --preset dev` tests it like
  the rest of `core`, without a browser. `pnpm test` in `web/` runs the
  page's side; it needs `core.wasm` built first.
- A field added on one side and not on the other makes a test fail.
- A change to the JSON starts with the golden files, as a format change
  starts with format.md.

## Files and sync

- **Setup.** The first visit asks for the token. The server is the page's
  own address. The page signs in with it once at `/_auth/login` and keeps
  no copy: the Worker's gate answers with an HttpOnly cookie, kept 30
  days, which the browser sends with each sync and which no script on the
  page can read. A token that an earlier version of the page kept in
  IndexedDB signs in once, then is deleted.
- **Storage.** The page keeps `todo.txt`, the last synced version (the
  base, [sync.md](sync.md)) and its ETag in **IndexedDB**, the browser's
  built-in database for a site's data. An edit is saved there before
  anything else, so it survives a closed tab or a lost connection.
- **Sync** follows the steps in [sync.md](sync.md), "A sync, step by
  step", in TypeScript: GET, `merge` in `core.wasm`, then PUT with
  `If-Match`. The page syncs at start, a few seconds after an edit, and
  every minute, as the widget does.
- **Same origin.** The page and `/todo.txt` share one address, so the
  browser needs no cross-origin rules (CORS).
- **Two tabs** share one IndexedDB. Each tab reloads the file from
  IndexedDB before it applies an edit, so neither overwrites the
  other's edits.

## Hosting on Cloudflare's free plan

| Need | Cloudflare service | Free plan |
|---|---|---|
| the page's files | Workers static assets, in `worker/` | 25 MiB per file; `core.wasm` is a few MiB |
| the files of the list | R2, as today | 10 GB |
| the sync API | the Worker, as today | 100,000 requests a day |

**Static assets** are files a Worker hands out as they are, without
running its code. `wrangler.toml` gains an `[assets]` section that points
at the page's build. The sync paths still reach the Worker's code.

## Stages

1. **The todo column on the web** (milestone 22): move the list rules
   into `core`; the bridge with its golden tests; `core.wasm`; the page
   with the list, the input line, tick, edit, remove, setup, storage and
   sync; the Worker serves it.
2. **The project and today columns on the web.** The today column shows
   the plan, the deadlines and the timer, but no calendar and no
   activity: a browser can reach neither Akonadi nor ActivityWatch.
3. **Decide whether the desktop and the phone use the page too**, with a
   design of its own. The desktop would need the page inside the Plasma
   popup (a web view) and a bridge to local files, the calendar and
   ActivityWatch. The phone would need the same for Android's calendar
   and usage records. Stages 1 and 2 give real numbers for memory and
   start time first.

## Tools

The maintainer approved these (2026-12-09). They live under the home
folder:

| Tool | Where | For |
|---|---|---|
| Emscripten 5.0.5 through `emsdk`, the version Qt 6.12.0 asks for | `~/emsdk` | compiling `core` and the bridge to wasm |
| Qt 6.12.0 for WebAssembly, single-threaded, through `aqtinstall` | `~/Qt/6.12.0/wasm_singlethread` | Qt Core built for wasm, which `core` needs for `QString` and `QDate` |

`emsdk` is not added to the shell's startup files; a build first runs
`source ~/emsdk/emsdk_env.sh`.

The page's packages come from npm through **pnpm**, which `worker/`
already uses. `web/` is a pnpm project of its own:

| Package | For |
|---|---|
| `typescript` | `tsc`: the types, and the check of the golden files |
| `react`, `react-dom` | the page's components |
| `tailwindcss` | the styles and the paper theme |
| `vite` with `@vitejs/plugin-react` and `@tailwindcss/vite` | building the page into static files, and a dev server |
| `vitest` | the page's tests, as in `worker/` |

The maintainer approved pnpm, TypeScript, React and Tailwind
(2026-12-09). Vite and the plugins are still to confirm before the first
install.

## Rejected options

| Option | Why not |
|---|---|
| The phone's Qt Quick app built for the browser | The spike above: no Chinese input, no Chinese glyphs, near the size limit |
| A web page that parses todo.txt in TypeScript | The format would have two homes; see [phone.md](phone.md) |
| The TypeScript page on every device now | Local files, the calendar and ActivityWatch need a native bridge on each platform; stage 3 decides with numbers |
| `store` and `sync` in wasm too, with Qt Network | An asynchronous bridge and a larger program, for I/O the page does simply itself |
| `topdo serve` on the desktop | Works only while the desktop is on, and puts the desktop on the internet |
| A separate Cloudflare Pages project | A second address and a second deploy, and CORS between them |

## Open questions

- **Cloudflare Access.** Access puts a login, such as a code sent by
  email, in front of an address; its free plan covers up to 50 users.
  It would keep strangers from loading the page and would expire a
  browser's login. The token already guards the list, so the first
  version goes without it.
- **A shared computer.** The browser keeps the list in IndexedDB and the
  sign-in cookie for 30 days, so anyone at that browser can read the list
  until both are cleared. A *forget this device* button may be enough.
- **Home-screen icon.** A web app manifest would let a phone add the page
  to its home screen like an app. It is cheap, but it gives no badge.
