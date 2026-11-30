#pragma once

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <expected>

namespace topdo {

// A window record from ActivityWatch: an app had focus while the user was at the computer.
struct Span {
    QDateTime start;
    QDateTime end;
    QString app;
    QString title;

    friend bool operator==(const Span &, const Span &) = default;
};

// A stretch of the day spent in one app, as the today column draws it. See
// docs/design/activity.md, "From records to blocks".
struct ActivityBlock {
    QDateTime start;
    QDateTime end;
    QString app;   // appName() of the app
    QString title; // shortTitle() of the window with the most time in the block
    qint64 activeSeconds = 0;
    int lane = 0;        // 0 or 1: the half of the lane it takes while it overlaps another block
    bool shared = false; // whether it overlaps another block

    friend bool operator==(const ActivityBlock &, const ActivityBlock &) = default;
};

// The time spent in an app over the day.
struct AppTime {
    QString app; // appName() of the app
    qint64 seconds = 0;

    friend bool operator==(const AppTime &, const AppTime &) = default;
};

// The browser extensions' buckets in the server's answer to `GET /api/0/buckets/`: those named
// "aw-watcher-web-…" on the host of the AFK watcher, in name order. See docs/design/activity.md.
std::expected<QStringList, QString> webBuckets(const QByteArray &reply);

// The body of the query request for the window records of `days` days from `first`, in local
// time, while the user was present: not AFK, a video player in focus, or a tab of a browser in
// `webBuckets` playing sound.
QByteArray dayQuery(QDate first, int days, const QStringList &webBuckets);

// The spans of the server's answer to dayQuery(), or why it isn't one.
std::expected<QList<Span>, QString> parseReply(const QByteArray &reply);

// The spans of the phone's day in `rows`, the text of UsageReader.java: a line per record,
// "<milliseconds>\t<kind>[\t<app>]", in time order. An app is in front from its "front" to the
// next "front", an "off", or its own "back"; the app still in front ends at `now`. Titles are
// empty, and dots in an app's name become dot leaders. Lines it can't read are skipped. See
// docs/design/phone.md, "Activity".
QList<Span> usageSpans(const QString &rows, const QDateTime &now);

// The synced daily phone file format ("HH:MM-HH:MM <app>\n"): spans clamped to `day`, dropping
// spans shorter than 30 seconds and merging adjacent spans of the same app within a minute.
// See docs/design/phone.md, "Syncing phone activity to the desktop".
QString renderPhoneDay(const QList<Span> &spans, QDate day);
QList<Span> parsePhoneDay(const QString &text, QDate day);

// The last dot-separated part of an app id, capitalised: "org.kde.konsole" is "Konsole". A last
// part "app" says nothing, so the one before it counts: "org.kde.kdeconnect.app" is "Kdeconnect".
QString appName(const QString &app);

// A window title cut at the first " - " or " — ": "paper.tex - Overleaf" is "paper.tex".
QString shortTitle(const QString &title);

// The blocks of `day`: 15-minute slots with at least 5 minutes of records, each with its app with
// the most time and a second app with at least 5 minutes, neighbouring slots of one app merged,
// laid out in two lanes. Sorted by start; at most two cover any moment. See
// docs/design/activity.md, "From records to blocks".
QList<ActivityBlock> activityBlocks(const QList<Span> &spans, QDate day);

// The apps of the blocks in the order they first appear in the day: the today column gives each a
// colour by its place, so an app keeps its colour as the day goes on.
QStringList appsInOrder(const QList<ActivityBlock> &blocks);

// The time per app within `day`, most first; apps with equal time by name.
QList<AppTime> appTimes(const QList<Span> &spans, QDate day);

// The seconds from `from` to `to` of the spans whose window title names `name`, ignoring case:
// the time spent on a project. See "Projects" in docs/design/gtd.md.
qint64 secondsNaming(const QList<Span> &spans,
                     const QString &name,
                     const QDateTime &from,
                     const QDateTime &to);

} // namespace topdo
