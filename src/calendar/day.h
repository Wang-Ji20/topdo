#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

namespace topdo {

// An event of the day, as the today column shows it. See docs/design/project-today.md.
struct Event {
    QString title;
    QDateTime start;
    QDateTime end;
    bool allDay = false;
    QString location;
    QString calendar; // the name of the calendar it comes from
    QString colour;   // the calendar's colour, "#rrggbb", or empty without one

    friend bool operator==(const Event &, const Event &) = default;
};

// Whether the event takes up part of the day: an all-day event on one of its dates, a timed event
// that starts before the day ends and ends after it starts. An event of no length counts on the
// day it starts.
bool happensOn(const Event &event, QDate day);

// The events in Android's calendar rows (android/package/.../CalendarReader.java): a line per
// event, its fields split by tabs: title, start and end in milliseconds since 1970, 1 for an
// all-day event, location, calendar, colour. An all-day event's times are UTC midnights, which
// become the same dates here. Lines without the seven fields, or with times that aren't numbers,
// are skipped.
QList<Event> calendarRows(const QString &rows);

// The events in the order the column lists them: all-day events first, then by start, then by
// end; equal ones keep their order.
QList<Event> sortedDay(QList<Event> events);

// The event the column and the badge lead with: the first timed event that hasn't ended at `now`,
// in sortedDay() order. Nothing if every timed event is over.
std::optional<qsizetype> nextEvent(const QList<Event> &events, const QDateTime &now);

// Whether the event is near enough for the today column to lead with it: under way at `now`, or
// starting within 3 hours. See docs/design/today-focus.md.
bool isNear(const Event &event, const QDateTime &now);

// How long until the event: "in 28 min", "in 2 h 5 min", or, once it has started, "now, until
// 15:30".
QString countdown(const Event &event, const QDateTime &now);

// The days of the month grid around `day`: 6 weeks of 7 days, from the Monday on or before the
// first of its month.
QList<QDate> monthGrid(QDate day);

// A busy part of a day, in hours since its midnight: [from, to). An interval of no length, such
// as now, makes the hour it falls in busy.
struct Busy {
    double from = 0;
    double to = 0;
};

// The part of the day from `start` to `end`, cut to `day`.
Busy busyOn(const QDateTime &start, const QDateTime &end, QDate day);

// A stretch of the folded timeline: the hours [from, to) of the day, shown hour by hour or folded
// into one free band.
struct Stretch {
    int from = 0;
    int to = 0;
    bool free = false;

    friend bool operator==(const Stretch &, const Stretch &) = default;
};

// The open today column's timeline (docs/design/calendar.md, "The folded timeline"): the hours
// from 08 to 22, widened to take in every busy interval, in stretches; two or more empty hours in
// a row are one free stretch, any other run of hours one shown stretch.
QList<Stretch> foldedTimeline(const QList<Busy> &busy);

} // namespace topdo
