# How the day really went: ActivityWatch in the today column

Status: Decided, 2026-11-22. Roadmap milestone 6.

The today column shows what the calendar planned (see
[project-today.md](project-today.md)). This design adds what really
happened at the computer, from ActivityWatch, so the open column shows
the plan and the day side by side.

**ActivityWatch** is a time tracker that runs in the background: its
watchers record which window has focus and whether the user is away
from the keyboard (AFK), and its server keeps the records and answers
queries on `http://localhost:5600`. See <https://activitywatch.net>.

## Decision: ask the ActivityWatch server, read-only

topdo asks the server every 30 seconds, with the today column's clock,
for today's window records while the user was **present**. It never
writes to ActivityWatch.

The AFK watcher sees only the keyboard and the mouse, so a user who
watches a video looks away. topdo counts a time as present when any of
these holds:

- the AFK watcher says `not-afk`;
- a **video player** has focus: one of the app ids `vlc`,
  `org.videolan.VLC`, `mpv`, `io.mpv.Mpv`, `org.kde.haruna`,
  `io.github.celluloid_player.Celluloid` and `org.gnome.Totem`;
- the current tab of a browser **plays sound**: the browser
  extension's records mark it `audible`.

Each question takes two requests:

1. `GET /api/0/buckets/` lists the server's buckets (an ActivityWatch bucket holds
   one watcher's records). topdo picks the browser extensions' buckets,
   named `aw-watcher-web-…`, of the computer the AFK watcher runs on.
   A bucket of another computer, or one left by an old version of the
   extension, carries another host name and is left out.
2. `POST /api/0/query/` sends the query, with one `audible` line per
   browser bucket and none without a browser extension:

```
afk = filter_keyvals(flood(query_bucket(find_bucket("aw-watcher-afk_"))),
                     "status", ["not-afk"]);
win = flood(query_bucket(find_bucket("aw-watcher-window_")));
active = period_union(afk, filter_keyvals(win, "app", ["vlc", "mpv", …]));
active = period_union(active, filter_keyvals(
    flood(query_bucket("aw-watcher-web-chrome_cdi")), "audible", [true]));
RETURN = sort_by_timestamp(filter_period_intersect(win, active));
```

- `find_bucket` picks the watchers of this computer by name prefix, so
  topdo needs no host name. It fails when no bucket matches, so topdo
  names a browser bucket only once the list shows it exists.
- The server's address is ActivityWatch's default and is fixed.
- If the server doesn't answer, the column says so and shows the plan
  alone.
- A video paused in a player with focus, and music playing in a
  browser while the user is away, count as present too. The gain is
  worth that error.

## From records to blocks

Window records come every few seconds, and a quick glance at another
window is noise. topdo turns them into **app blocks** by a rule a user can
check against the ActivityWatch web view:

1. Cut the day into 15-minute **slots**.
2. A slot is **active** if the records in it add up to at least 5
   minutes. Its apps are the one with the most time in it and, if it
   has at least 5 minutes too, the one with the second most: work that
   switches between two windows, an editor and a browser, shows both.
3. Neighbouring active slots that share an app form one block of that
   app, so at most two blocks cover any moment. A block's active time
   is its app's time in its slots.
4. A block's title is the window title with the most time in the block,
   cut at the first ` - ` or ` — `: `CVPR2027_AidWalk - Overleaf - Edge`
   becomes `CVPR2027_AidWalk`.
5. Blocks that overlap share the actual lane: the earlier one takes
   the left half, the other the right half. A block that overlaps no
   other takes the whole lane.

```
records  |edge·edge·konsole·edge·edge|edge·edge·edge|      |konsole·konsole|
slots    | 10:00 edge 13 min         |10:15 edge 9  |10:30 |10:45 konsole 12|
blocks   | Edge 10:00–10:30                         |      | Konsole 10:45– |
```

An app's name is the last part of its id, capitalised:
`org.kde.konsole` is `Konsole`, `com.microsoft.VSCode` is `VSCode`. A
last part `app` is skipped: `org.kde.kdeconnect.app` is `Kdeconnect`.

## What the open column shows

```
 15:00                                   SO FAR TODAY
 Review · in 28 min                      5 h 12 min at the computer
                                         Edge      ██████████  3 h 02
        PLANNED       ACTUAL             Konsole   ████        1 h 10
 09 ──  ┌────────┐   ┌────────────┐      VSCode    █              18 min
        │Standup │   │Edge        │
 10 ──  └────────┘   │CVPR2027_…  │      EVENTS
                     └────────────┘      09:30  Standup   09:30–10:00
 ...                                     15:00  Review    15:00–15:30
 14 ── now ──────────────────────
                                         DUE TODAY
                                         ○ Call the bank
```

- Left, the **day**: an hour ruler from 00:00 to 24:00 with two lanes,
  the calendar's events as planned and the blocks as they happened, and
  a line at now. It scrolls and opens with now a third of the way down.
- **A colour per app**: the first app of the day takes the first
  colour, the next app the next, so colours stay put as the day goes
  on. The colours share the accent's saturation and lightness, their
  hues a golden angle apart from it and from each other, so they belong
  to the theme (Plasma or paper) and stand apart from the planned
  lane, which is in the accent colour. A block is a pale fill with a
  stripe of its colour at the left edge.
- Right, the **summary**: the time at the computer so far and the top
  apps with a bar each (left out without ActivityWatch, which the actual
  lane already says), in their colours, so the bars are the legend, then the events as a list, then the day's todos
  (see [project-today.md](project-today.md#the-days-todos)).
- The column at rest is unchanged.

## Rejected options

| Option | Why not |
|---|---|
| Read ActivityWatch's database file | Its schema is internal; the query API is the supported interface |
| Show every window record | Thousands a day; a strip of noise, not a picture of the day |
| ActivityWatch's categories | They live in its web UI's settings; app names need no setup. Can come later |
| A configurable server address | No need yet: ActivityWatch listens on 5600 by default |
| Count every AFK time of a window | A screen left on overnight would fill the day |
| A configurable list of video players | No need yet: the common players are known; a new one is a line of code |

## Decisions and the main rejected option

| Decision | Rejected |
|---|---|
| Query the server for today, every 30 seconds | Read its SQLite database: an internal schema |
| Present: not AFK, a video player in focus, or an audible browser tab | Not AFK alone: watching a video left the day blank |
| 15-minute slots, 5 active minutes, the top app | Every record as a bar: noise |
| Up to two apps per slot, side by side | One app per slot: a stretch of switching between an editor and a browser showed only one of them |

## Open questions

- Match blocks to `+projects` (a window title that names `AidWalk`), so
  the project column could show time spent.
