# User manual

topdo is at an early stage: so far there is the `topdo` command. This
manual grows with each feature.

## Install the build dependencies

On openSUSE Tumbleweed, to build and run:

```sh
sudo zypper install cmake ninja gcc-c++ \
    qt6-base-devel qt6-network-devel qt6-declarative-devel kf6-kwindowsystem-devel \
    akonadi-calendar-devel kf6-kcalendarcore-devel \
    google-poppins-fonts jetbrains-mono-fonts
```

To work on topdo, also:

```sh
sudo zypper install clang qt6-declarative-tools plasma6-sdk
```

| Package | Gives |
|---|---|
| `qt6-base-devel` | Qt Core, and QTest for the tests |
| `qt6-network-devel` | Qt Network, to ask ActivityWatch how the day went |
| `qt6-declarative-devel` | QML and Qt Quick, and Qt Quick Test for the QML tests |
| `kf6-kwindowsystem-devel` | `KWindowEffects`, to ask KWin for blur behind the panel |
| `akonadi-calendar-devel`, `kf6-kcalendarcore-devel` | Today's events from the KDE calendar (Akonadi) |
| `google-poppins-fonts`, `jetbrains-mono-fonts` | The widget's typefaces (needed to run it, not to build) |
| `clang` | `clang-format` and `clang-tidy` |
| `qt6-declarative-tools` | `qmlformat` and `qmllint` |
| `plasma6-sdk` | `plasmoidviewer`, to run the widget in a window |

The widget also uses Plasma's and Kirigami's QML modules, which every Plasma
desktop has.

## Build and test

```sh
cmake --preset dev          # configure into build/dev
cmake --build --preset dev  # build
ctest --preset dev          # run the tests
```

The `dev` preset is a debug build that treats compiler warnings as errors.
The `release` preset builds an optimised version into `build/release`.

The property tests check rules on random todo files. Each run picks a new
random seed and prints it:

```
QINFO  : TestDocument::roundTripsRandomFiles() seed 313152176 (replay with TOPDO_SEED=313152176)
```

To replay a failure exactly, run the test again with that seed:

```sh
TOPDO_SEED=313152176 ctest --preset dev
```

## Install

For your user only, without sudo:

```sh
cmake --preset release && cmake --build --preset release
cmake --install build/release --prefix ~/.local
```

| Installs | Where |
|---|---|
| the `topdo` command | `~/.local/bin/topdo` |
| the QML module | `~/.local/lib64/qt6/qml/io/github/wangji20/topdo/` |
| the Plasma widget | `~/.local/share/plasma/plasmoids/io.github.wangji20.topdo/` |

Plasma doesn't look for QML modules under `~/.local` by itself. Add the
folder to `QML_IMPORT_PATH` in a script that Plasma runs at login, then log
out and back in:

```sh
# ~/.config/plasma-workspace/env/topdo.sh
export QML_IMPORT_PATH="$HOME/.local/lib64/qt6/qml${QML_IMPORT_PATH:+:$QML_IMPORT_PATH}"
```

Then add the widget "topdo" to the top bar, in place of a spacer.

## Use the `topdo` command

Without installing, the build puts the command at `build/dev/topdo`.

```sh
topdo list                         # open todos, numbered, as written
topdo list --all                   # done todos too
topdo list --today                 # today's planned todos in plan order
topdo add Pay rent due:2026-12-01  # add a todo at the end
topdo add Call the bank due:fri    # due:fri becomes the coming Friday's date
topdo add Water plants --project Home  # adds +Home
topdo add Book hotel --under 3     # add a subtask of todo 3
topdo done 2 5                     # tick todos 2 and 5
topdo undone 2                     # untick todo 2
topdo edit 3 Call the bank today   # replace the text of todo 3
topdo rm 4                         # remove todo 4 with its subtasks and notes
topdo path                         # where the file is: $EDITOR "$(topdo path)"
topdo sync                         # sync todo.txt and the files beside it with your sync server (see below)
topdo timer start +AidWalk reading # start a timer on a project, stopping the running one
topdo timer                        # the running session and how long it has run, e.g. 1:24
topdo timer stop                   # stop it
topdo timer add 9:30-11:05 +AidWalk  # add a session to time.txt (a date first for another day)
topdo timer add 19:00-20:10 @body   # time for an area of life rather than a project (see wrap-up)
topdo --dir ~/x list               # use another todo folder for one command
```

A todo's number is its position among all todos in the file, so it stays
the same until todos above it are added or removed. Commands print nothing
when they succeed. When an argument is wrong, for example a number that
isn't a todo, they print an error and change nothing.

`add` and `edit`, like the panel's input line, write date shorthands as
dates in `due:`, `t:`, `wait:` and `today:`: `today`, `tom`, a weekday
(`fri`), a day of the year (`12-08`) or a step from today (`+3d`, `+2w`,
`+1m`, `+1y`). See [design/input-line.md](design/input-line.md).

The todo folder is `~/Documents/todo` unless the config file says
otherwise (see [Configure topdo](#configure-topdo)). The full design of the
command is in [design/cli.md](design/cli.md).

## Configure topdo

`~/.config/topdo/topdo.conf` is a plain `key=value` file, shared by the
widget, the command and the MCP server. Every key is optional:

```ini
# Where todo.txt lives.
dir=~/Documents/todo
# The panel's look: plasma (the Plasma theme's colours, the default)
# or paper (pale yellow paper, blue-black ink).
theme=paper
# Your sync server; without it, topdo doesn't sync.
sync=https://topdo.<account>.workers.dev
# When the evening wrap-up starts, as HH:MM (default 22:00).
wrapup=22:00
# The waking day to cover in wrap-up, as HH:MM-HH:MM (default 08:00-23:00).
day=08:00-23:00
# Wrap-up's areas of life, in order, separated by spaces
# (default: chores learning people body rest drift).
areas=杂务 学习 人 身体 休息 漂
# The journal's questions, one a day in turn, separated by |.
questions=今天哪一刻最好？|今天什么让你意外？|如果重来，你会怎么做？
# The journal's heading for the one thing for tomorrow.
tomorrow=明天最想做成的一件事
```

The sync server's token is not in this file but in
`~/.config/topdo/token`, so `topdo.conf` can live in a dotfiles
repository.

The widget reads the file when it starts; after a change, restart Plasma
with `systemctl --user restart plasma-plasmashell`.

## Run your own sync server

topdo can keep `todo.txt` in sync between devices through a small server
on your Cloudflare account (a Worker and an R2 bucket; see
[design/sync.md](design/sync.md)). Its code is in `worker/`. It needs
Node.js and the npm packages in `worker/package.json`; the rest of topdo
doesn't.

Test it locally:

```sh
cd worker
npm install
npm test
```

Set it up once (the login opens a browser):

```sh
npx wrangler login
npx wrangler r2 bucket create topdo-sync
(umask 077 && openssl rand -hex 32 > ~/.config/topdo/token)
npx wrangler secret put TOKEN < ~/.config/topdo/token
npx wrangler deploy        # prints the address: https://topdo.<account>.workers.dev
```

Check it:

```sh
curl -H "Authorization: Bearer $(cat ~/.config/topdo/token)" \
    https://topdo.<account>.workers.dev/todo.txt     # 404 until the first sync
```

Then add `sync=https://topdo.<account>.workers.dev` to
`~/.config/topdo/topdo.conf` and sync:

```sh
topdo sync
```

`topdo sync` and the widget sync `todo.txt`, `ddl.txt` (your deadlines),
`time.txt` (your timer), `projects.txt` (your projects' outcomes) and
the journal alike. A Worker deployed before them knows
only the files of its time; deploy it again from `worker/`
(`npx wrangler deploy`) to sync them all.

The first sync uploads your list. Each later sync merges your edits with
those from other devices line by line; when one todo was changed on two
devices, both versions stay in the file, one under the other, and you
delete the one you don't want. topdo remembers the last synced version in
`~/.local/state/topdo/`. Every device needs the same token file.

## Build the phone app

The Android app lives in `android/` (see [design/phone.md](design/phone.md)).
It needs tools that openSUSE doesn't package, installed under your home
folder:

| Tool | Where |
|---|---|
| JDK 17 | `~/.sdkman/candidates/java/17.0.21.1+2-tem` (SDKMAN) |
| Android SDK: platform 36, build-tools 36.0.0, platform-tools | `~/Android/Sdk` |
| Android NDK r27c (27.2.12479018), the one Qt 6.12 was built with | `~/Android/Sdk/ndk/` |
| Qt 6.12.0 for Android arm64 and for the desktop host, from `aqtinstall` | `~/Qt/6.12.0/` |
| OpenSSL 3 for Android, prebuilt by KDAB: `git clone https://github.com/KDAB/android_openssl` | `~/Android/android_openssl` |
| DejaVu Sans, for the panel's symbols, which Android's fonts lack (openSUSE: `dejavu-fonts`) | `/usr/share/fonts/truetype/DejaVuSans.ttf`; another with `-DDEJAVU_SANS=...` |

Qt syncs over HTTPS through OpenSSL, which Android doesn't give apps; the
build copies KDAB's libraries into the APK. Another folder goes in with
`-DANDROID_OPENSSL_DIR=...`.

Build, sign with a local debug key, and install:

```sh
export JAVA_HOME=~/.sdkman/candidates/java/17.0.21.1+2-tem
export ANDROID_SDK_ROOT=~/Android/Sdk ANDROID_NDK_ROOT=~/Android/Sdk/ndk/27.2.12479018
~/Qt/6.12.0/android_arm64_v8a/bin/qt-cmake -S android -B build/android -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DQT_HOST_PATH=$HOME/Qt/6.12.0/gcc_64 \
    -DQT_ANDROID_SDK_BUILD_TOOLS_REVISION=36.0.0
cmake --build build/android --target apk
BT=~/Android/Sdk/build-tools/36.0.0
$BT/zipalign -f -p 4 build/android/android-build/topdoapp.apk build/android/aligned.apk
$BT/apksigner sign --ks ~/.android/debug.keystore --ks-pass pass:android \
    --out build/android/topdo.apk build/android/aligned.apk
~/Android/Sdk/platform-tools/adb install -r build/android/topdo.apk
```

Without a USB cable, send `build/android/topdo.apk` to the phone with KDE
Connect and open it there (Android asks to allow installing apps from
KDE Connect once). On first start, the app asks for the sync server's
address and token.

Then it shows the panel's columns as tabs: Todo, Project and Today.

- Tap a todo's circle to tick it; tap its text to edit it.
- Hold a todo for the rest: a subtask, for today, the timer, waiting,
  someday, moving it, removing it.
- Back cancels an edit and closes an opened project.
- Today is the desktop's today column, with the phone's calendars. The
  app asks for calendar access on first start.
- How the day went comes from Android's usage access: tap *tap to allow
  usage access* in the Today tab, switch topdo on in the list Android
  opens, and go back. The day then shows the apps you used and the time
  on the phone.
- The badge for the home screen: long-press the home screen, choose
  Widgets, then topdo. It shows the next todo, the counts and the next
  event as of the app's last run; a tap opens the app.

## Build and run the web page

The web page ([design/web.md](design/web.md)) shows the todo column in
any browser. It runs `core` and the web bridge compiled to WebAssembly,
`core.wasm`, and the sync Worker serves it.

It needs these tools, installed under your home folder:

| Tool | Where |
|---|---|
| Emscripten 5.0.5, through `emsdk` | `~/emsdk` |
| Qt 6.12.0 for WebAssembly (`wasm_singlethread`), from `aqtinstall`, with the desktop host Qt beside it | `~/Qt/6.12.0/` |
| Node.js and pnpm | the system's, as for the Worker |

Build `core.wasm` once:

```sh
source ~/emsdk/emsdk_env.sh
sh ~/Qt/6.12.0/wasm_singlethread/bin/qt-cmake -S web/core -B build/core-wasm -G Ninja \
    -DCMAKE_BUILD_TYPE=MinSizeRel -DQT_HOST_PATH=$HOME/Qt/6.12.0/gcc_64
```

`qt-cmake` runs through `sh` because `aqtinstall` leaves it without the
executable bit. Then, in `web/`:

```sh
pnpm install
pnpm wasm       # builds core.wasm and copies it into src/wasm/ (needs emsdk_env.sh)
pnpm test       # the golden files through core.wasm, and the sync steps
pnpm build      # the page, into web/dist/
```

The Worker serves `web/dist/` beside the sync paths (`[assets]` in
`worker/wrangler.toml`), so build the page before you deploy the Worker.
Open the Worker's address, enter the token once, and the browser stays
signed in for 30 days (a cookie; the page keeps no copy of the token),
keeps the list in its own storage and syncs it like any other device.

To try it locally without deploying:

```sh
cd worker && npx wrangler dev --var TOKEN:dev-token
```

and open `http://localhost:8787` with the token `dev-token`. For work on
the page itself, `pnpm dev` in `web/` serves it with live reload and
sends `/todo.txt` to that local Worker.

## Wrap up the day

From 22:00 (`wrapup=` in the config file) the badge shows `☾`. Press
Ctrl+U in the panel; the evening pass takes it over in three steps:

1. **Sort:** the day's timeline sits on the left (`PLANNED`, `PC`, `PHONE`),
   synced with the list of stretches on the right. ↑ ↓ pick a stretch,
   Shift+↑ ↓ several, then a tray's key sorts them: 1 to 9 for your
   projects, A S D F … for the areas in `areas=`. Each sort is a line in
   `time.txt`. X splits a stretch (at app changes, or in half), C cuts at
   a chosen time, double-clicking the timeline cuts there, Delete unsorts,
   Ctrl+Z undoes.
2. **Look:** where the day went, beside your calendar's plan.
3. **Write:** the day's journal, `journal/2026-11-28.md` in your todo
   folder, and the one thing for tomorrow, which also becomes a todo
   planned for tomorrow. Ctrl+Enter ends the day.

Tab goes to the next step, Shift+Tab back, Esc leaves; nothing you
sorted or wrote is lost. The design is in
[design/wrapup.md](design/wrapup.md).

## Let an AI assistant use your list

`topdo mcp` is an MCP server: an AI assistant starts it and calls its
tools to list, add, tick, edit and remove todos in the same `todo.txt`.
For Claude Code:

```sh
claude mcp add topdo -- topdo mcp
```

Use the full path (`~/.local/bin/topdo`, or `build/dev/topdo` without
installing) if `topdo` is not on the `PATH` the assistant sees. `topdo mcp
--dir <folder>` serves another todo folder. The tools are listed in
[design/mcp.md](design/mcp.md).

## Editor support

clangd (the C++ language server behind most editors' completion and
diagnostics) reads the compile commands of the `dev` preset, as set in
`.clangd`. Run `cmake --preset dev` once after cloning so that
`build/dev/compile_commands.json` exists; until then clangd can't find the Qt
headers.

## Format and lint

```sh
clang-format -i <changed .cpp/.h files>
clang-tidy -p build/dev <changed .cpp files>
qmlformat -i <changed .qml files>
qmllint <changed .qml files>
```

`qmlformat` and `qmllint` are installed in `/usr/lib64/qt6/bin/`, which is
not on `PATH`; call them with that prefix or add it to `PATH`. Give
`qmllint` the built QML module with `-I build/dev/qml`.

## Try the widget

```sh
QML_IMPORT_PATH=$PWD/build/dev/qml plasmoidviewer -c org.kde.panel -a $PWD/plasmoid/package
```

`plasmoidviewer` shows the panel but not the badge in the top bar, so it
can't show where the panel opens.

To work on the panel alone, show it in a plain window, on any todo file:

```sh
QML_IMPORT_PATH=$PWD/build/dev/qml /usr/lib64/qt6/bin/qml plasmoid/preview.qml -- path/to/todo.txt
```

The keys work there too; there is no blur, since that comes from KWin.

To see a change to the panel's look before and after, save a picture of
each of its main states (overview, todo list, detail, edit, project,
today) from example files dated from today:

```sh
plasmoid/shots.sh [folder]   # PNGs into build/shots/ by default
```
