#include "day.h"

#include <QTimeZone>

#include <algorithm>
#include <cmath>

namespace topdo {

namespace {

constexpr int WindowStart = 8;
constexpr int WindowEnd = 22;
constexpr int ShortestFreeRun = 2;
constexpr qint64 NearSeconds = 3LL * 60 * 60;

// The hours [first, last] the interval makes busy.
std::pair<int, int> hoursOf(const Busy &busy) {
    const int first = static_cast<int>(std::floor(busy.from));
    if (busy.to <= busy.from) {
        return {first, first};
    }
    return {first, static_cast<int>(std::ceil(busy.to)) - 1};
}

// Whether each hour of the day is busy.
QList<bool> busyHours(const QList<Busy> &busy) {
    QList<bool> hours(24, false);
    for (const Busy &interval : busy) {
        const auto [first, last] = hoursOf(interval);
        for (int hour = std::max(0, first); hour <= std::min(23, last); ++hour) {
            hours[hour] = true;
        }
    }
    return hours;
}

// The hours [from, to) the timeline shows: 08 to 22, widened to every busy hour.
std::pair<int, int> windowOf(const QList<bool> &hours) {
    int from = WindowStart;
    int to = WindowEnd;
    for (int hour = 0; hour < 24; ++hour) {
        if (hours.at(hour)) {
            from = std::min(from, hour);
            to = std::max(to, hour + 1);
        }
    }
    return {from, to};
}

// Appends the hours [from, to) to the stretches, joining the last stretch if it is of their kind.
void extend(QList<Stretch> &stretches, int from, int to, bool free) {
    if (!stretches.isEmpty() && stretches.last().free == free) {
        stretches.last().to = to;
        return;
    }
    stretches.append({.from = from, .to = to, .free = free});
}

} // namespace

namespace {

// A time of a calendar row: local, or for an all-day event the UTC date's local midnight.
std::optional<QDateTime> rowTime(const QString &field, bool allDay) {
    bool ok = false;
    const qint64 milliseconds = field.toLongLong(&ok);
    if (!ok) {
        return std::nullopt;
    }
    if (!allDay) {
        return QDateTime::fromMSecsSinceEpoch(milliseconds);
    }
    const QDateTime utc = QDateTime::fromMSecsSinceEpoch(milliseconds, QTimeZone::UTC);
    return QDateTime(utc.date(), QTime(0, 0));
}

std::optional<Event> calendarRow(const QString &line) {
    const QStringList fields = line.split(u'\t');
    if (fields.size() != 7) {
        return std::nullopt;
    }
    const bool allDay = fields.at(3) == u"1";
    const std::optional<QDateTime> start = rowTime(fields.at(1), allDay);
    const std::optional<QDateTime> end = rowTime(fields.at(2), allDay);
    if (!start || !end) {
        return std::nullopt;
    }
    return Event{
        .title = fields.at(0),
        .start = *start,
        .end = *end,
        .allDay = allDay,
        .location = fields.at(4),
        .calendar = fields.at(5),
        .colour = fields.at(6),
    };
}

} // namespace

QList<Event> calendarRows(const QString &rows) {
    QList<Event> events;
    for (const QString &line : rows.split(u'\n', Qt::SkipEmptyParts)) {
        if (const std::optional<Event> event = calendarRow(line)) {
            events.append(*event);
        }
    }
    return events;
}

bool happensOn(const Event &event, QDate day) {
    if (event.allDay) {
        return event.start.date() <= day && day <= event.end.date();
    }
    const QDateTime dayStart(day, QTime(0, 0));
    const QDateTime dayEnd = dayStart.addDays(1);
    if (event.start == event.end) {
        return dayStart <= event.start && event.start < dayEnd;
    }
    return event.start < dayEnd && event.end > dayStart;
}

QList<Event> sortedDay(QList<Event> events) {
    const auto order = [](const Event &event) {
        return std::tuple(!event.allDay, event.start, event.end);
    };
    std::ranges::stable_sort(events, {}, order);
    return events;
}

std::optional<qsizetype> nextEvent(const QList<Event> &events, const QDateTime &now) {
    for (qsizetype i = 0; i < events.size(); ++i) {
        const Event &event = events.at(i);
        if (!event.allDay && event.end > now) {
            return i;
        }
    }
    return std::nullopt;
}

bool isNear(const Event &event, const QDateTime &now) {
    return event.end > now && now.secsTo(event.start) <= NearSeconds;
}

QString countdown(const Event &event, const QDateTime &now) {
    if (event.start <= now) {
        return QStringLiteral("now, until %1").arg(event.end.toString(QStringLiteral("HH:mm")));
    }
    const qint64 minutes = (now.secsTo(event.start) + 59) / 60; // "in 1 min", never "in 0 min"
    if (minutes < 60) {
        return QStringLiteral("in %1 min").arg(minutes);
    }
    const qint64 hours = minutes / 60;
    const qint64 rest = minutes % 60;
    if (rest == 0) {
        return QStringLiteral("in %1 h").arg(hours);
    }
    return QStringLiteral("in %1 h %2 min").arg(hours).arg(rest);
}

QList<QDate> monthGrid(QDate day) {
    const QDate first(day.year(), day.month(), 1);
    const QDate monday = first.addDays(1 - first.dayOfWeek());
    QList<QDate> days;
    for (int i = 0; i < 6 * 7; ++i) {
        days.append(monday.addDays(i));
    }
    return days;
}

Busy busyOn(const QDateTime &start, const QDateTime &end, QDate day) {
    const QDateTime midnight(day, QTime(0, 0));
    const auto hours = [&](const QDateTime &when) {
        const double since = static_cast<double>(midnight.msecsTo(when)) / 3'600'000;
        return std::clamp(since, 0.0, 24.0);
    };
    return {.from = hours(start), .to = hours(end)};
}

QList<Stretch> foldedTimeline(const QList<Busy> &busy) {
    const QList<bool> hours = busyHours(busy);
    const auto [from, to] = windowOf(hours);
    QList<Stretch> stretches;
    int hour = from;
    while (hour < to) {
        int runEnd = hour; // the end of the run of hours like this one
        while (runEnd < to && hours.at(runEnd) == hours.at(hour)) {
            ++runEnd;
        }
        const bool free = !hours.at(hour) && runEnd - hour >= ShortestFreeRun;
        extend(stretches, hour, runEnd, free);
        hour = runEnd;
    }
    return stretches;
}

} // namespace topdo
