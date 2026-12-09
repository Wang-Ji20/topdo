# topdo in a web browser

Status: Decided, 2026-12-09. Extends [phone.md](phone.md) and
[sync.md](sync.md).

Decision: the phone app, built for WebAssembly, runs in any browser
from one address, served by the sync Worker that already exists. The
browser runs the same C++ `core`, `store` and `sync` and the same QML
columns as the phone, so the format rules keep one home.
Main rejected option: a web app written in TypeScript, which would
parse and edit todo.txt a second time.

## Why

The Plasma widget needs KDE, and the phone app needs Android. A work
laptop, a borrowed computer or a tablet has neither, but each has a
browser. A web address is the one thing every device can open.

## Decision: the phone app, built for the browser

**WebAssembly** (wasm) is a compact program format that every modern
browser runs at near native speed. **Emscripten** compiles C++ to it,
and Qt 6 ships a build for it, Qt for WebAssembly, that runs Qt Quick
in a browser page.

```
                 desktop          phone              web (new)
 core, store     C++              C++ (Android)      C++ (wasm)
 sync            C++              C++                C++, through the same Worker
 columns (QML)   one set          the same           the same
 shell           Plasma widget    full-screen app    a browser tab
 served by       -                -                  the Worker, as static files
```

- **One code base.** Parsing, editing, merging and the columns are the
  phone's. No JSON view, no TypeScript schema, no second parser to keep
  in step: the browser runs the code the desktop's tests cover.
- **The address** is the Worker's own, `https://topdo.<account>.workers.dev/`.
  The Worker serves the app's files (`index.html`, the `.js` loader and
  the `.wasm` program) as **static assets**: files Cloudflare hands out
  as they are, without running the Worker's code.
- **Same origin.** The app and `/todo.txt` share one address, so the
  browser needs no cross-origin rules (CORS) and the Worker's sync API
  stays as it is.

## What the browser shows

- The three columns as tabs, as on the phone. A wide window could show
  them side by side as the panel does; see the open questions.
- `TodoOpen` takes `touch: true` when the screen is a touch screen, so
  a phone's or tablet's browser reads taps as the phone app does. A
  desktop browser keeps the keys.
- **The today column has no calendar and no activity.** A browser can
  reach neither Akonadi nor Android's calendar, and ActivityWatch's API
  is on another computer. The column shows the day's plan, deadlines and
  the timer; `src/calendar` gets a third implementation, `nocalendar.cpp`,
  that has no events.
- Wrap-up stays on the desktop, as on the phone.

## Files and sync

- **Setup** is the phone's: the first screen asks for the server and the
  token and writes both through the store. The server is filled in with
  the page's own address.
- **The todo folder** lives in the browser's **IndexedDB**, its built-in
  database for a site's files, mounted by Emscripten as a folder. The
  store reads and writes it as on any other device, `QSaveFile`
  included.
- **After each save** the app flushes the folder to IndexedDB. Without
  the flush the file stays in memory and an edit made offline dies with
  the tab. This flush is the one piece of wasm-only code in the store.
- **Sync** is `SyncClient` unchanged: at start, a few seconds after each
  edit and every minute. Qt Network sends the requests through the
  browser's `fetch`. An edit made offline syncs when the tab next has a
  connection, with the line merge of [sync.md](sync.md).

## Hosting on Cloudflare's free plan

| Need | Cloudflare service | Free plan |
|---|---|---|
| the app's files | Workers static assets, in `worker/` | enough, but **25 MiB per file** |
| the files of the list | R2, as today | 10 GB |
| the sync API | the Worker, as today | 100,000 requests a day |

- `wrangler.toml` gains an `[assets]` section that points at the web
  build's output. A request for `/todo.txt` and the other sync paths still
  reaches the Worker's code; every other path is a static file.
- The 25 MiB limit is the hard one. A Qt Quick program is often 10 to
  20 MiB; the spike measures it. If it doesn't fit, the Worker serves
  the `.wasm` from R2 instead.

## Build

`web/` is a CMake project of its own, like `android/`. It adds `src/core`,
`src/store`, `src/sync`, `src/calendar` and `src/qml` as subdirectories
and builds with Qt for WebAssembly's `qt-cmake`:

- single-threaded Qt (`wasm_singlethread`), so the page needs no special
  server headers;
- `src/qml` as a static module without `WindowEffects`, as on Android;
- `src/calendar` builds `nocalendar.cpp`; `src/activity` is left out;
- `web/main.cpp` and `web/Main.qml` are the shell, small like the
  phone's.

The desktop build and its tests don't change and still need only the
distribution's packages.

## Spike first

The biggest risk is **typing Chinese.** Qt for WebAssembly reads the
keyboard through the browser, and its support for input methods (IME),
where several keys build one character, has been uneven, more so on
phones. Before the whole app, a spike builds `TodoOpen` alone for the
browser and checks:

| Check | Passes when |
|---|---|
| Chinese input, desktop: Firefox and Chrome with fcitx5 | pinyin composes in the input line and the edit box; Enter commits the text, not the todo |
| Chinese input, phone: Android Chrome, iOS Safari | the same with the soft keyboard |
| size | each file at most 25 MiB, the `.wasm` built with `-Os` and stripped |
| start | under 3 seconds on a phone once cached |
| a round trip | add on the web, see it on the desktop after a sync, and back |

If the input methods fail and Qt can't fix them, the fallback is the
second rejected option below: a TypeScript page over `core` compiled to
wasm.

## Tools

The maintainer approved installing these (2026-12-09). Like the Android
tools, they live under the home folder:

| Tool | Where | For |
|---|---|---|
| Emscripten 5.0.5 through `emsdk`, the version Qt 6.12.0 asks for (`QT_EMCC_RECOMMENDED_VERSION`) | `~/emsdk` | compiling C++ to wasm |
| Qt 6.12.0 for WebAssembly, single-threaded (`wasm_singlethread`), through `aqtinstall` | `~/Qt/6.12.0/wasm_singlethread` | Qt built for the browser; `~/Qt/6.12.0/gcc_64` is its host Qt, as for Android |

`emsdk` is not added to the shell's startup files; a build first runs
`source ~/emsdk/emsdk_env.sh`.

## Rejected options

| Option | Why not |
|---|---|
| A web app in TypeScript | Parses and edits todo.txt a second time: the format would have two homes; see [phone.md](phone.md) |
| A TypeScript page over `core` compiled to wasm | One parser, but the columns written a second time; the fallback if Qt's input methods fail |
| `topdo serve` on the desktop | Works only while the desktop is on, and puts the desktop on the internet |
| Run the merge in the Worker | Puts the format into JavaScript; rejected in [sync.md](sync.md) |
| A separate Cloudflare Pages project | A second address and a second deploy, and CORS between them |

## Open questions

- **Cloudflare Access.** Access puts a login, such as a code sent by
  email, in front of an address; its free plan covers up to 50 users.
  It would keep strangers from loading the app and would expire a
  browser's login. The token already guards the list, so the first
  version goes without it. If Access covers the sync paths too, the
  desktop and the phone must send Access's service-token headers.
- **A token in a browser.** The token sits in the browser's storage. On
  a shared computer, anyone at that browser can read the list until the
  folder is cleared. A *forget this device* button may be enough.
- **Wide windows.** Tabs, or the panel's three columns side by side when
  the window is wide enough?
- **Home-screen icon.** A web app manifest would let a phone add the page
  to its home screen like an app. It is cheap, but it gives no badge.
