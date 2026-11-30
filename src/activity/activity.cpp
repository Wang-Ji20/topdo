#include "activity.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>

#include <algorithm>
#include <array>
#include <optional>

namespace topdo {

namespace {

// See docs/design/activity.md, "From records to blocks".
constexpr qint64 SlotSeconds = 15LL * 60;
constexpr qint64 ActiveSeconds = 5LL * 60;

constexpr auto WebPrefix = "aw-watcher-web-";

// The app ids of video players: watching a video in one is presence without keyboard or mouse.
constexpr auto Players = R"(["vlc", "org.videolan.VLC", "mpv", "io.mpv.Mpv", "org.kde.haruna", )"
                         R"("io.github.celluloid_player.Celluloid", "org.gnome.Totem"])";

// The window records while present, as the ActivityWatch query language puts it; one line per
// browser bucket follows `head` and comes before `tail`.
constexpr auto QueryHead =
    R"(afk = filter_keyvals(flood(query_bucket(find_bucket("aw-watcher-afk_"))), "status", ["not-afk"]);
win = flood(query_bucket(find_bucket("aw-watcher-window_")));
active = period_union(afk, filter_keyvals(win, "app", %1));
)";
constexpr auto QueryAudible =
    R"(active = period_union(active, filter_keyvals(flood(query_bucket("%1")), "audible", [true]));
)";
constexpr auto QueryTail = "RETURN = sort_by_timestamp(filter_period_intersect(win, active));";

QString presentQuery(const QStringList &webBuckets) {
    QString query = QString::fromUtf8(QueryHead).arg(QString::fromUtf8(Players));
    for (const QString &bucket : webBuckets) {
        query += QString::fromUtf8(QueryAudible).arg(bucket);
    }
    return query + QString::fromUtf8(QueryTail);
}

// The host the AFK watcher runs on, or empty without one.
QString afkHost(const QJsonObject &buckets) {
    for (const auto &[id, bucket] : buckets.asKeyValueRange()) {
        if (id.toString().startsWith(u"aw-watcher-afk_")) {
            return bucket.toObject().value(QStringLiteral("hostname")).toString();
        }
    }
    return {};
}

// Whether the bucket id can stand between the quotes of a query string.
bool quotable(const QString &id) { return !id.contains(u'"') && !id.contains(u'\\'); }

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

// A block while it grows: the slot it ends in, its dominant short title and the time per title.
struct Growing {
    ActivityBlock block;
    qint64 lastSlot = 0;
    QString dominantTitle;
    QMap<QString, qint64> titles;
};

void addTitles(QMap<QString, qint64> &into, const QMap<QString, qint64> &titles) {
    for (const auto &[title, seconds] : titles.asKeyValueRange()) {
        into[title] += seconds;
    }
}

// A slot's apps: the one with the most time, and the next one if it has enough time of its own.
QStringList slotApps(const Slot &slot) {
    QList<std::pair<QString, qint64>> ranked;
    for (const auto &[app, seconds] : slot.apps.asKeyValueRange()) {
        ranked.append({app, seconds});
    }
    // Most time first; equal times by name, as the map gives them.
    std::ranges::stable_sort(ranked, std::ranges::greater{}, &std::pair<QString, qint64>::second);
    QStringList apps{ranked.first().first};
    if (ranked.size() > 1 && ranked.at(1).second >= ActiveSeconds) {
        apps.append(ranked.at(1).first);
    }
    return apps;
}

bool overlaps(const ActivityBlock &a, const ActivityBlock &b) {
    return a.start < b.end && b.start < a.end;
}

// Lays out blocks sorted by start in two lanes: each takes the first lane free at its start, and
// is shared if it overlaps another block. At most two blocks cover any moment, so two lanes do.
QList<ActivityBlock> laidOut(QList<ActivityBlock> blocks) {
    std::array<QDateTime, 2> laneEnds;
    for (ActivityBlock &block : blocks) {
        const bool firstFree = !laneEnds[0].isValid() || laneEnds[0] <= block.start;
        block.lane = firstFree ? 0 : 1;
        laneEnds.at(block.lane) = block.end;
    }
    for (ActivityBlock &block : blocks) {
        const auto other = [&block](const ActivityBlock &each) {
            return &each != &block && overlaps(each, block);
        };
        block.shared = std::ranges::any_of(blocks, other);
    }
    return blocks;
}

// A line of UsageReader.java's text: an app came to the front or left it, or the screen turned off.
struct UsageRecord {
    enum class Kind { Front, Back, Off };

    QDateTime time;
    Kind kind = Kind::Off;
    QString app;
};

std::optional<UsageRecord::Kind> usageKind(const QString &word) {
    if (word == u"front") {
        return UsageRecord::Kind::Front;
    }
    if (word == u"back") {
        return UsageRecord::Kind::Back;
    }
    if (word == u"off") {
        return UsageRecord::Kind::Off;
    }
    return std::nullopt;
}

// The record of a line "<milliseconds>\t<kind>[\t<app>]", or nothing if the line isn't one.
std::optional<UsageRecord> usageRecord(const QString &line) {
    const QStringList fields = line.split(u'\t');
    if (fields.size() < 2 || fields.size() > 3) {
        return std::nullopt;
    }
    bool isNumber = false;
    const qint64 millis = fields.at(0).toLongLong(&isNumber);
    const std::optional<UsageRecord::Kind> kind = usageKind(fields.at(1));
    if (!isNumber || !kind) {
        return std::nullopt;
    }
    // appName() reads dots as the parts of an id; a dot leader looks the same and keeps a name
    // like "Booking.com" whole.
    QString app = fields.value(2);
    app.replace(u'.', QChar(0x2024));
    return UsageRecord{.time = QDateTime::fromMSecsSinceEpoch(millis), .kind = *kind, .app = app};
}

} // namespace

std::expected<QStringList, QString> webBuckets(const QByteArray &reply) {
    const QJsonDocument document = QJsonDocument::fromJson(reply);
    if (!document.isObject()) {
        return std::unexpected(QStringLiteral("not a list of buckets"));
    }
    const QJsonObject buckets = document.object();
    const QString host = afkHost(buckets);
    QStringList web;
    for (const auto &[key, bucket] : buckets.asKeyValueRange()) {
        const QString id = key.toString();
        const QString bucketHost = bucket.toObject().value(QStringLiteral("hostname")).toString();
        if (id.startsWith(QLatin1String(WebPrefix)) && bucketHost == host && quotable(id)) {
            web.append(id);
        }
    }
    return web;
}

QByteArray dayQuery(QDate first, int days, const QStringList &webBuckets) {
    const QString from = withOffset(dayStart(first));
    const QString to = withOffset(dayStart(first.addDays(days)));
    const QJsonObject request{
        {QStringLiteral("timeperiods"), QJsonArray{from + u'/' + to}},
        {QStringLiteral("query"), QJsonArray{presentQuery(webBuckets)}},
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

QList<Span> usageSpans(const QString &rows, const QDateTime &now) {
    QList<Span> spans;
    std::optional<Span> inFront;
    const auto endInFront = [&spans, &inFront](const QDateTime &end) {
        if (inFront && inFront->start < end) {
            inFront->end = end;
            spans.append(*inFront);
        }
        inFront.reset();
    };
    for (const QString &line : rows.split(u'\n', Qt::SkipEmptyParts)) {
        const std::optional<UsageRecord> record = usageRecord(line);
        if (!record) {
            continue;
        }
        switch (record->kind) {
        case UsageRecord::Kind::Front:
            endInFront(record->time);
            inFront = Span{.start = record->time, .end = {}, .app = record->app, .title = {}};
            break;
        case UsageRecord::Kind::Back:
            // Android may write an app's "back" just after the next app's "front".
            if (inFront && inFront->app == record->app) {
                endInFront(record->time);
            }
            break;
        case UsageRecord::Kind::Off:
            endInFront(record->time);
            break;
        }
    }
    endInFront(now);
    return spans;
}

namespace {

constexpr qint64 MinPhoneSpanSeconds = 30;
constexpr qint64 PhoneMergeGapSeconds = 60;
constexpr int MinutesPerDay = 24 * 60;

QString formatMinute(int minute) {
    if (minute >= MinutesPerDay) {
        return QStringLiteral("24:00");
    }
    const QTime time = QTime(0, 0).addSecs(minute * 60LL);
    return time.toString(QStringLiteral("HH:mm"));
}

std::optional<int> parseMinute(const QString &text) {
    if (text == u"24:00") {
        return MinutesPerDay;
    }
    const QTime time = QTime::fromString(text, QStringLiteral("HH:mm"));
    if (!time.isValid()) {
        return std::nullopt;
    }
    return (time.hour() * 60) + time.minute();
}

} // namespace

QString renderPhoneDay(const QList<Span> &spans, QDate day) {
    const QDateTime from = dayStart(day);
    const QDateTime to = dayStart(day.addDays(1));
    QList<Span> clamped;
    for (const Span &span : spans) {
        const QDateTime start = std::max(span.start, from);
        const QDateTime end = std::min(span.end, to);
        const QString app = span.app.simplified();
        if (start < end && !app.isEmpty()) {
            clamped.append({.start = start, .end = end, .app = app, .title = {}});
        }
    }
    std::ranges::stable_sort(clamped, {}, &Span::start);
    QList<Span> merged;
    for (const Span &span : clamped) {
        if (!merged.isEmpty() && merged.last().app == span.app &&
            merged.last().end.secsTo(span.start) <= PhoneMergeGapSeconds) {
            merged.last().end = std::max(merged.last().end, span.end);
            continue;
        }
        merged.append(span);
    }
    QString out;
    for (const Span &span : merged) {
        if (span.start.secsTo(span.end) < MinPhoneSpanSeconds) {
            continue;
        }
        const int startMin = static_cast<int>(from.secsTo(span.start) / 60);
        const int endMin =
            std::max(startMin + 1, static_cast<int>((from.secsTo(span.end) + 30) / 60));
        out += formatMinute(startMin) + u'-' + formatMinute(std::min(endMin, MinutesPerDay)) +
               u' ' + span.app + u'\n';
    }
    return out;
}

QList<Span> parsePhoneDay(const QString &text, QDate day) {
    const QDateTime midnight = dayStart(day);
    QList<Span> spans;
    for (const QString &line : text.split(u'\n', Qt::SkipEmptyParts)) {
        const qsizetype space = line.indexOf(u' ');
        if (space <= 0) {
            continue;
        }
        const QStringList range = line.left(space).split(u'-');
        const QString app = line.mid(space + 1).trimmed();
        if (range.size() != 2 || app.isEmpty()) {
            continue;
        }
        const std::optional<int> start = parseMinute(range.at(0));
        const std::optional<int> end = parseMinute(range.at(1));
        if (!start || !end || *start >= *end) {
            continue;
        }
        spans.append({
            .start = midnight.addSecs(*start * 60LL),
            .end = midnight.addSecs(*end * 60LL),
            .app = app,
            .title = {},
        });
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
    QHash<QString, qsizetype> latest; // the last block of each app, an index into growing
    for (qsizetype i = 0; i < daySlots.size(); ++i) {
        const Slot &slot = daySlots.at(i);
        if (slot.total < ActiveSeconds) {
            continue;
        }
        for (const QString &app : slotApps(slot)) {
            const qint64 active = std::min(slot.apps.value(app), SlotSeconds);
            const QString slotTitle = shortTitle(most(slot.titles.value(app)));
            const auto open = latest.constFind(app);
            const bool sameTitle =
                open != latest.cend() &&
                (slotTitle.isEmpty() || growing.at(*open).dominantTitle.isEmpty() ||
                 slotTitle == growing.at(*open).dominantTitle);
            if (open != latest.cend() && growing.at(*open).lastSlot == i - 1 && sameTitle) {
                Growing &current = growing[*open];
                current.block.end = slot.last;
                current.block.activeSeconds += active;
                current.lastSlot = i;
                if (current.dominantTitle.isEmpty()) {
                    current.dominantTitle = slotTitle;
                }
                addTitles(current.titles, slot.titles.value(app));
                continue;
            }
            latest.insert(app, growing.size());
            growing.append({
                .block =
                    {
                        .start = slot.first,
                        .end = slot.last,
                        .app = app,
                        .title = {},
                        .activeSeconds = active,
                        .lane = 0,
                        .shared = false,
                    },
                .lastSlot = i,
                .dominantTitle = slotTitle,
                .titles = slot.titles.value(app),
            });
        }
    }
    QList<ActivityBlock> result;
    for (Growing &each : growing) {
        each.block.title = shortTitle(most(each.titles));
        result.append(each.block);
    }
    std::ranges::stable_sort(result, {}, &ActivityBlock::start);
    return laidOut(result);
}

QStringList appsInOrder(const QList<ActivityBlock> &blocks) {
    QStringList apps;
    for (const ActivityBlock &block : blocks) {
        if (!apps.contains(block.app)) {
            apps.append(block.app);
        }
    }
    return apps;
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

qint64 secondsNaming(const QList<Span> &spans,
                     const QString &name,
                     const QDateTime &from,
                     const QDateTime &to) {
    qint64 milliseconds = 0;
    for (const Span &span : spans) {
        if (!span.title.contains(name, Qt::CaseInsensitive)) {
            continue;
        }
        const QDateTime start = std::max(span.start, from);
        const QDateTime end = std::min(span.end, to);
        milliseconds += std::max<qint64>(0, start.msecsTo(end));
    }
    return milliseconds / 1000;
}

} // namespace topdo
