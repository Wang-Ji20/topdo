# topdo on an Android phone

Status: Decided, 2026-11-22. Roadmap milestone 8.

The Plasma widget can't run on Android: there is no Plasma there. This
design brings topdo to the phone as an app built from the same code,
with the list kept in sync through Cloudflare ([sync.md](sync.md)).

## Decision: a Qt app that reuses core, store and the panel's QML

```
                  desktop                    phone
 core, store      same C++                   same C++, built for Android
 sync             same C++                   same C++
 activity         ActivityWatch on the PC    ActivityWatch's Android app, if it serves the same API
 calendar         Akonadi                    Android's calendar (CalendarContract)
 columns (QML)    TodoOpen, ProjectColumn, TodayColumn, DayView: the same files
 shell            Plasma widget: badge + panel   full-screen app; a home-screen widget
```

- **The app** is a Qt 6 for Android program. It shows the three columns
  as tabs, in the paper or a dark theme, and syncs like the widget.
- **The file** lives in the app's private storage, where Qt's atomic save
  works as on the desktop. Sync replaces Syncthing, so the app needs no
  storage permission.
- **The panel's QML** takes its colours and grid unit from a `Style`,
  which has them as properties. On the desktop `PlasmaStyle` fills them
  in from Kirigami; the phone sets them itself, so the columns run
  without Kirigami or Plasma.
- **The calendar** comes from Android's own calendar provider, which
  already syncs Google. `src/calendar/calendar.h` declares one `Calendar`
  with two implementations: `akonadicalendar.cpp` on the desktop,
  `androidcalendar.cpp` on the phone. So `TodayModel` and the today
  column are the desktop's.
  - A small Java class, `CalendarReader`, reads the visible calendars'
    event instances (recurrences expanded) for a range of days, one
    event per line, fields split by tabs. `calendarRows()` in
    `src/calendar` turns the lines into `Event`s, so the desktop's tests
    cover it.
  - The phone reads from six weeks back to seven weeks ahead at once,
    enough for the month grid and the agenda, and again every five
    minutes: the today column asks for one day about fifty times.
  - The app asks for the calendar permission on first start. Without it
    the today column shows no events.
- **The home-screen widget** (the badge on the phone) is a small Java
  `AppWidgetProvider`, `BadgeWidget`. Android draws home-screen widgets
  itself and can't show QML.
  - The app hands it two lines whenever they change: the next todo (or
    "all done"), and the open and late counts with the next event. The
    widget keeps them in its `SharedPreferences`, Android's small
    key-value file, so it never parses todo.txt.
  - The lines are as fresh as the app's last run: the app has no
    background service. A tap on the widget opens the app, which syncs
    and refreshes them.
  - Java, not Kotlin: Qt's Gradle build already compiles Java, and
    Kotlin needs a plugin of its own.
  - The widget needs a `<receiver>` in the manifest, so `android/package`
    holds Qt's manifest template with that one addition.
- **The build** is a CMake project of its own, `android/`, that adds
  `src/core`, `src/store`, `src/activity`, `src/calendar`, `src/sync` and
  `src/qml` as subdirectories. On Android, `src/qml` builds a static
  module without `WindowEffects`, KWin's blur, and `src/calendar` builds
  `androidcalendar.cpp` instead of the Akonadi one.
- **Setup:** the phone has no `topdo.conf` to edit, so the first screen
  asks for the server and token and writes both through the store.
- **Install** by sideloading the APK (the Android app package) with `adb`
  or KDE Connect; no app store.

## Touch

The columns are made for a keyboard; a phone has a finger and a soft
keyboard. `TodoOpen` takes `touch: true` on the phone and then reads
taps differently. The desktop keeps its clicks and keys unchanged.

| To | On the desktop | On the phone |
|---|---|---|
| Tick a todo | click the row, or Enter | tap the circle |
| Edit a todo | Ctrl+E, in the input line | tap its text: the row becomes a box with the whole line, wrapped; Enter saves, Back cancels |
| Subtask, for today, timer, waiting, someday, remove | keys | hold the row: a menu |
| Move a todo | drag, or Alt+arrows | the menu: up, down, in, out |
| Change column | Tab, ← → | the tabs at the bottom, or a swipe |

- **Moving by drag** stays on the desktop. On a touch screen a drag and
  a scroll start the same way, so the menu moves todos instead.
- **Editing in place:** on a narrow screen a long todo doesn't fit the
  one-line input, and the edit would happen away from the todo. The box
  holds the todo's whole line, `due:` and tags included.
- **The soft keyboard** opens only when you tap the input line or start
  an edit, not after every tap on a row.
- **The tabs** are Todo, Project and Today, the desktop's today column.
- **The today column** takes `touch: true` too. It stacks what the
  desktop shows side by side: the day's focus, the day's hours, then
  the month, the agenda and the rest, in one scroll. ‹ and › beside the
  shown day step it, and *today* comes back. Its hints speak of taps
  ("hold a todo to plan it"), not keys; wrap-up stays on the desktop.
- **The project column** wraps its views onto a second line, and a tap
  on a card opens the project; its hints leave out the keys.
- **The look** is the paper theme's throughout: the tab bar, buttons and
  menu take `Style`'s paper, ink and accent, not Android's colours.

## Tools

The maintainer approved installing these (2026-11-22):

| Tool | For |
|---|---|
| Android SDK command-line tools, platform 36, build-tools 36.0.0, platform-tools (`adb`) | building and installing the APK |
| Android NDK r27c, the version Qt 6.12 for Android was built with | compiling the C++ for the phone's ARM CPU |
| JDK 17 (through SDKMAN) | Android's Gradle build; the installed JDK 25 is too new for it |
| Qt 6.12.0 for Android arm64, through `aqtinstall` | Qt built for Android, same version as the desktop's Qt |
| Node.js (installed) and `wrangler` (npm) | building, testing and deploying the Worker |
| Android emulator and the `android-35;google_apis;x86_64` system image (approved 2026-11-29) | trying the app with taps and screenshots; it runs the arm64 APK through ARM translation |

They install under the home folder (`~/Android`, `~/Qt`), not into the
system, and nothing is vendored into the repository. The repository's
desktop build and tests keep working with the distribution's packages
alone.

## Rejected options

| Option | Why not |
|---|---|
| A web app served by the Worker | The format rules would move into JavaScript, a second home for the contract; no home-screen badge |
| A native Kotlin app | Same problem: todo.txt parsing and editing written twice |
| A todo.txt app (Markor, Simpletask) with sync | Fine as a stopgap; no project or today column, no topdo look |
| Drag to move todos on the phone | A drag and a scroll start alike; holding a row for a menu is unambiguous |
| Phone-only copies of the columns | Two versions of every column to keep alike; `touch: true` changes only how taps read |

## Open questions

- Does ActivityWatch's Android app answer the same query API on the
  phone? If so, `src/activity/` works unchanged; if not, the phone's
  today column shows the plan only.
- Should the phone's ActivityWatch data reach the desktop's day view?
