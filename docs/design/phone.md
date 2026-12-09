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
 activity         ActivityWatch on the PC    Android's usage access (UsageStatsManager)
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
- **How the day went** comes from Android's own record of which app was
  in front, not from ActivityWatch: its Android app keeps its records
  but serves no query API (checked 2026-11-30). See "Activity" below.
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

## Activity: Android's usage access

Android records when each app comes to the front and leaves it, and when
the screen turns on and off. An app may read these records once the user
grants it **usage access**, a switch in Android's settings: Android
offers no dialog for it, as it does for the calendar.

- **The reader.** A small Java class, `UsageReader`, reads the records
  of a range of days through `UsageStatsManager` and writes them as text,
  a line per record, fields split by tabs:

  ```
  1764489600000	front	WeChat
  1764489912000	back	WeChat
  1764490001000	front	Chrome
  1764490300000	off
  ```

  `front` carries the app's name as the home screen shows it: `WeChat`,
  not its package `com.tencent.mm`. `back` is that app leaving the front,
  `off` the screen turning off.
- **Spans.** `usageSpans()` in `src/activity` turns the lines into the
  desktop's `Span`s, so the desktop's tests cover it and the blocks,
  colours and summary are the desktop's. The rule:
  - a span starts at `front` and ends at the next `front`, at `off`, or
    at its own app's `back`: a `back` of another app, which Android may
    write just after the next `front`, ends nothing. The last span still
    open ends at now;
  - the screen on and an app in front counts as present: a phone has no
    AFK watcher, and a video watched on it keeps the screen on;
  - a span's app is the app's name, its title empty: Android doesn't say
    what the app showed. The day view leaves the `·` and the title out.
  - `appName()` reads dots as the parts of an id, so `usageSpans()`
    writes a name's dots as `․` (one dot leader), which looks the same:
    `Booking.com` stays whole.
- **The source.** `AndroidUsage` offers what `ActivityWatch` offers
  (`fetch`, `spans`, `day`, `reachable`, `changed`), so `TodayModel` and
  the rest take either through one name, `ActivitySource`. It reads
  synchronously, as the calendar does: a day's records are a few
  thousand lines. It reads from an hour before the first day, so an app
  already in front at midnight has its `front`.
- **No permission yet.** `reachable` is false, and the open today column
  says *tap to allow usage access* instead of *ActivityWatch is not
  running*; the tap opens Android's usage access settings. The summary
  says *on the phone*, not *at the computer*.
- **Names of other apps.** Since Android 11 an app sees only the apps it
  declares. The manifest's `<queries>` asks for the apps with a launcher
  icon, the ones a user opens; any other app shows by its package name.
- **Projects.** The phone's spans carry no window titles, so they give
  no time per project; the project column keeps that off on the phone.

## Syncing phone activity to the desktop {#sync}

The phone uploads its usage to the Cloudflare Worker under `phone/`, one
plain-text file per day (`phone/YYYY-MM-DD.txt`), and the desktop downloads
it into `~/.local/state/topdo/phone/`:

- **Format:** one span per line, `HH:MM-HH:MM <app>` (spans shorter than
  30 seconds are dropped; adjacent spans of the same app within a minute are
  merged). A day is a few kilobytes.
- **Single writer:** only the phone writes `phone/YYYY-MM-DD.txt`; the
  desktop only reads it.
- **When it uploads:**
  - whenever the phone app syncs, it writes the last 7 days and uploads any
    day whose text changed;
  - a periodic Android `JobService` (`UsageUploadJob`, scheduled through
    `JobScheduler`, needing no external library) runs roughly every 2 hours
    when network is available and uploads today and yesterday in the
    background, so evening wrap-up on the desktop already has the phone's day
    without opening the phone app.
- **How the desktop shows it:** `DayView` shows up to three adaptive lanes:
  `PLANNED` (when timed events exist), `PC` (ActivityWatch), and `PHONE`
  (when phone blocks exist for that day). The today column's summary reports
  computer time and phone time separately so overlapping use isn't double
  counted. Wrap-up includes phone blocks so time on the phone shows its apps
  instead of a blank `away` piece.

## Touch

The columns are made for a keyboard; a phone has a finger and a soft
keyboard. `TodoOpen` takes `touch: true` on the phone and then reads
taps differently. The desktop keeps its clicks and keys unchanged.

| To | On the desktop | On the phone |
|---|---|---|
| Tick a todo | click the circle, or Enter | tap the circle |
| Edit a todo | Ctrl+E, in the input line | tap its text: the row becomes a box with the whole line, wrapped; Enter saves, Back cancels |
| Subtask, for today, timer, waiting, someday, copy, remove | keys | hold the row: a menu |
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
| A web app served by the Worker | The format rules would move into JavaScript, a second home for the contract; no home-screen badge. The web page of [web.md](web.md) keeps the format in `core` |
| A native Kotlin app | Same problem: todo.txt parsing and editing written twice |
| A todo.txt app (Markor, Simpletask) with sync | Fine as a stopgap; no project or today column, no topdo look |
| Drag to move todos on the phone | A drag and a scroll start alike; holding a row for a menu is unambiguous |
| ActivityWatch's Android app | It records but serves no query API to other apps |
| Phone-only copies of the columns | Two versions of every column to keep alike; `touch: true` changes only how taps read |
