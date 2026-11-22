#include "activity.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>

#include <algorithm>

namespace topdo {

namespace {

// See docs/design/activity.md, "From records to blocks".
constexpr qint64 SlotSeconds = 15LL * 60;
constexpr qint64 ActiveSeconds = 5LL * 60;

// The records of the day while not AFK, as the ActivityWatch query language puts it.
constexpr auto Query =
    R"(afk = filter_keyvals(flood(query_bucket(find_bucket("aw-watcher-afk_"))), "status", ["not-afk"]);
win = flood(query_bucket(find_bucket("aw-watcher-window_")));
RETURN = sort_by_timestamp(filter_period_intersect(win, afk));)";

QDateTime dayStart(QDate day) { return {day, QTime(0, 0)}; }

// "2026-11-22T00:00:00+01:00": the server rejects a time without its offset from UTC, which Qt
// leaves out for local time.
QString withOffset(const QDateTime &time) {
    const QDateTime fixed = time.toOffsetFromUtc(time.offsetFromUtc());
    return fixed.toString(Qt::ISODate);
}

std::expected<Span, QString> parseEvent(const QJsonValue &value) {
    const QJsonObject event = value.toObject();
    const QJsonObject data = event.value(QStringLiteral("data")).toObject();
    const QString timestamp = event.value(QStringLiteral("timestamp")).toString();
    const QDateTime start = QDateTime::fromString(timestamp, Qt::ISODateWithMs);
    const double duration = event.value(QStringLiteral("duration")).toDouble(-1);
    if (!start.isValid() || duration < 0) {
        return std::unexpected(QStringLiteral("an event without a timestamp or duration"));
    }
    const auto milliseconds = static_cast<qint64>(duration * 1000);
    return Span{
        .start = start,
        .end = start.addMSecs(milliseconds),
        .app = data.value(QStringLiteral("app")).toString(),
        .title = data.value(QStringLiteral("title")).toString(),
    };
}

// The seconds of `span` between `from` and `to`.
qint64 overlap(const Span &span, const QDateTime &from, const QDateTime &to) {
    const QDateTime start = std::max(span.start, from);
    const QDateTime end = std::min(span.end, to);
    return start < end ? start.secsTo(end) : 0;
}

// The key with the most time; of equal ones, the first in key order.
QString most(const QMap<QString, qint64> &seconds) {
    QString best;
    qint64 bestSeconds = -1;
    for (const auto &[key, value] : seconds.asKeyValueRange()) {
        if (value > bestSeconds) {
            best = key;
            bestSeconds = value;
        }
    }
    return best;
}

// The records within one slot, and where the first starts and the last ends.
struct Slot {
    QMap<QString, qint64> apps;                  // by appName()
    QMap<QString, QMap<QString, qint64>> titles; // by appName(), then window title
    QDateTime first;
    QDateTime last;
    qint64 total = 0;
};

void addToSlot(Slot &slot, const Span &span, const QDateTime &from, const QDateTime &to) {
    const qint64 seconds = overlap(span, from, to);
    if (seconds == 0) {
        return;
    }
    const QString app = appName(span.app);
    slot.apps[app] += seconds;
    slot.titles[app][span.title] += seconds;
    slot.total += seconds;
    const QDateTime start = std::max(span.start, from);
    const QDateTime end = std::min(span.end, to);
    slot.first = slot.first.isValid() ? std::min(slot.first, start) : start;
    slot.last = slot.last.isValid() ? std::max(slot.last, end) : end;
}

QList<Slot> slotsOf(const QList<Span> &spans, QDate day) {
    const QDateTime start = dayStart(day);
    const qint64 count = (start.secsTo(dayStart(day.addDays(1))) + SlotSeconds - 1) / SlotSeconds;
    QList<Slot> daySlots(count);
    for (const Span &span : spans) {
        const qint64 first = std::max<qint64>(0, start.secsTo(span.start) / SlotSeconds);
        const qint64 last = std::min(count - 1, start.secsTo(span.end) / SlotSeconds);
        for (qint64 i = first; i <= last; ++i) {
            const QDateTime from = start.addSecs(i * SlotSeconds);
            addToSlot(daySlots[i], span, from, from.addSecs(SlotSeconds));
        }
    }
    return daySlots;
}

// A block while it grows: the slot it ends in and the time per window title.
struct Growing {
    ActivityBlock block;
    qint64 lastSlot = 0;
    QMap<QString, qint64> titles;
};

void addTitles(QMap<QString, qint64> &into, const QMap<QString, qint64> &titles) {
    for (const auto &[title, seconds] : titles.asKeyValueRange()) {
        into[title] += seconds;
    }
}

} // namespace

QByteArray dayQuery(QDate day) {
    const QString from = withOffset(dayStart(day));
    const QString to = withOffset(dayStart(day.addDays(1)));
    const QJsonObject request{
        {QStringLiteral("timeperiods"), QJsonArray{from + u'/' + to}},
        {QStringLiteral("query"), QJsonArray{QString::fromUtf8(Query)}},
    };
    return QJsonDocument(request).toJson(QJsonDocument::Compact);
}

std::expected<QList<Span>, QString> parseReply(const QByteArray &reply) {
    const QJsonDocument document = QJsonDocument::fromJson(reply);
    const QJsonArray periods = document.array();
    if (periods.size() != 1 || !periods.first().isArray()) {
        return std::unexpected(QStringLiteral("not one list of events"));
    }
    QList<Span> spans;
    for (const auto &value : periods.first().toArray()) {
        std::expected<Span, QString> span = parseEvent(value);
        if (!span) {
            return std::unexpected(span.error());
        }
        spans.append(*span);
    }
    return spans;
}

QString appName(const QString &app) {
    const QStringList parts = app.split(u'.');
    const bool generic = parts.size() > 1 && parts.last() == u"app";
    const QString &last = parts.at(parts.size() - (generic ? 2 : 1));
    return last.isEmpty() ? last : last.front().toUpper() + last.mid(1);
}

QString shortTitle(const QString &title) {
    const qsizetype hyphen = title.indexOf(QStringLiteral(" - "));
    const qsizetype dash = title.indexOf(QStringLiteral(" — "));
    const qsizetype cut = hyphen < 0 || (dash >= 0 && dash < hyphen) ? dash : hyphen;
    return cut < 0 ? title : title.left(cut);
}

QList<ActivityBlock> activityBlocks(const QList<Span> &spans, QDate day) {
    const QList<Slot> daySlots = slotsOf(spans, day);
    QList<Growing> growing;
    for (qsizetype i = 0; i < daySlots.size(); ++i) {
        const Slot &slot = daySlots.at(i);
        if (slot.total < ActiveSeconds) {
            continue;
        }
        const QString app = most(slot.apps);
        const qint64 active = std::min(slot.total, SlotSeconds); // overlapping records count once
        if (!growing.isEmpty() && growing.last().block.app == app &&
            growing.last().lastSlot == i - 1) {
            Growing &current = growing.last();
            current.block.end = slot.last;
            current.block.activeSeconds += active;
            current.lastSlot = i;
            addTitles(current.titles, slot.titles.value(app));
            continue;
        }
        growing.append({
            .block =
                {
                    .start = slot.first,
                    .end = slot.last,
                    .app = app,
                    .title = {},
                    .activeSeconds = active,
                },
            .lastSlot = i,
            .titles = slot.titles.value(app),
        });
    }
    QList<ActivityBlock> result;
    for (Growing &each : growing) {
        each.block.title = shortTitle(most(each.titles));
        result.append(each.block);
    }
    return result;
}

QList<AppTime> appTimes(const QList<Span> &spans, QDate day) {
    QMap<QString, qint64> seconds;
    for (const Span &span : spans) {
        const qint64 within = overlap(span, dayStart(day), dayStart(day.addDays(1)));
        if (within > 0) {
            seconds[appName(span.app)] += within;
        }
    }
    QList<AppTime> times;
    for (const auto &[app, total] : seconds.asKeyValueRange()) {
        times.append({.app = app, .seconds = total});
    }
    std::ranges::stable_sort(times, std::ranges::greater{}, &AppTime::seconds);
    return times;
}

} // namespace topdo
