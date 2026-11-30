#include "wrapupmodel.h"
#include "journal.h"
#include "store.h"
#include "wrapup.h"

#include <QFileInfo>

#include <algorithm>
#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

constexpr auto ClockInterval = 30s;

QDate dayOf(const QString &key) { return QDate::fromString(key, Qt::ISODate); }

constexpr int MaxKeys = 9;
constexpr int AverageDays = 7;

QString kindName(WrapUpPiece::Kind kind) {
    switch (kind) {
    case WrapUpPiece::Kind::Active:
        return QStringLiteral("active");
    case WrapUpPiece::Kind::Phone:
        return QStringLiteral("phone");
    case WrapUpPiece::Kind::Away:
        return QStringLiteral("away");
    case WrapUpPiece::Kind::Session:
        return QStringLiteral("session");
    }
    return {};
}

ActivityBlock blockOf(const QVariantMap &map) {
    return {
        .start = map.value(QStringLiteral("start")).toDateTime(),
        .end = map.value(QStringLiteral("end")).toDateTime(),
        .app = map.value(QStringLiteral("app")).toString(),
        .title = map.value(QStringLiteral("title")).toString(),
        .activeSeconds = 0,
        .lane = 0,
        .shared = false,
    };
}

QList<ActivityBlock> blocksOf(const QVariantList &maps) {
    QList<ActivityBlock> result;
    for (const QVariant &item : maps) {
        result.append(blockOf(item.toMap()));
    }
    return result;
}

int clampedMinute(const QDateTime &moment, QDate day) {
    if (moment.date() < day) {
        return 0;
    }
    if (moment.date() > day) {
        return MinutesPerDay;
    }
    const QTime time = moment.time();
    return (time.hour() * 60) + time.minute();
}

QList<EventSpan> eventsOf(const QVariantList &maps, QDate day) {
    QList<EventSpan> result;
    for (const QVariant &item : maps) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("allDay")).toBool()) {
            continue;
        }
        const QDateTime start = map.value(QStringLiteral("start")).toDateTime();
        const QDateTime end = map.value(QStringLiteral("end")).toDateTime();
        if (!start.isValid() || !end.isValid()) {
            continue;
        }
        const int from = clampedMinute(start, day);
        const int to = clampedMinute(end, day);
        if (from < to) {
            result.append({.start = from, .end = to});
        }
    }
    return result;
}

// Where a line goes that is added back: after the last line that isn't blank.
qsizetype afterLastText(const QStringList &lines) {
    qsizetype at = lines.size();
    while (at > 0 && lines.at(at - 1).trimmed().isEmpty()) {
        --at;
    }
    return at;
}

// The index of the session on a line that reads `text`, or nothing if the file no longer has it.
std::optional<qsizetype> sessionReading(const Document &document, const QString &text) {
    const QList<Session> sessions = findSessions(document);
    for (qsizetype i = 0; i < sessions.size(); ++i) {
        if (document.lines.at(sessions.at(i).line) == text) {
            return i;
        }
    }
    return std::nullopt;
}

// Takes one step back: the line `after` becomes `before` again, or goes, or comes back.
Document undone(const Document &document, const QString &before, const QString &after) {
    Document edited = document;
    if (after.isEmpty()) {
        edited.lines.insert(afterLastText(edited.lines), before);
        return edited;
    }
    const qsizetype at = edited.lines.lastIndexOf(after);
    if (at < 0) {
        return edited; // changed since: leave it
    }
    if (before.isEmpty()) {
        edited.lines.remove(at);
    } else {
        edited.lines[at] = before;
    }
    return edited;
}

} // namespace

WrapUpModel::WrapUpModel(QObject *parent)
    : QObject(parent),
      m_now(QDateTime::currentDateTime()),
      m_configFile(defaultConfigFile()),
      m_wrapUpTime(configuredWrapUpTime(m_configFile)),
      m_wrappedPath(defaultWrapUpFile()),
      m_wrapped(loadReviewDate(m_wrappedPath)),
      m_timePath(timeFilePath(configuredDir(m_configFile))),
      m_shown(m_now.date()),
      m_areas(configuredAreas(m_configFile)),
      m_journalDir(journalDirPath(configuredDir(m_configFile))),
      m_questions(configuredQuestions(m_configFile)),
      m_tomorrowPrompt(configuredTomorrowPrompt(m_configFile)) {
    connect(&m_clock, &QTimer::timeout, this, &WrapUpModel::tick);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &WrapUpModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &WrapUpModel::reload);
    m_clock.start(ClockInterval);
    reload();
    loadJournal();
}

void WrapUpModel::setNow(const QDateTime &now) {
    m_clock.stop();
    m_now = now;
    refresh();
}

void WrapUpModel::setConfigFile(const QString &path) {
    if (path == m_configFile) {
        return;
    }
    m_configFile = path;
    m_wrapUpTime = configuredWrapUpTime(path);
    m_areas = configuredAreas(path);
    m_questions = configuredQuestions(path);
    m_tomorrowPrompt = configuredTomorrowPrompt(path);
    Q_EMIT changed();
    Q_EMIT journalChanged();
}

void WrapUpModel::setWrappedPath(const QString &path) {
    if (path == m_wrappedPath) {
        return;
    }
    m_wrappedPath = path;
    m_wrapped = loadReviewDate(path);
    Q_EMIT changed();
}

bool WrapUpModel::night() const { return isNight(m_now, m_wrapUpTime); }

QString WrapUpModel::day() const { return wrapUpDay(m_now).toString(Qt::ISODate); }

bool WrapUpModel::wrappedUp() const { return isWrappedUp(day()); }

bool WrapUpModel::isWrappedUp(const QString &day) const {
    return m_wrapped && dayOf(day) <= *m_wrapped;
}

void WrapUpModel::markWrappedUp(const QString &day) {
    const QDate date = dayOf(day);
    if (!date.isValid() || (m_wrapped && date <= *m_wrapped)) {
        return; // an earlier day changes nothing: later ones stay wrapped up
    }
    if (!saveReviewDate(m_wrappedPath, date)) {
        return; // the badge keeps offering it
    }
    m_wrapped = date;
    Q_EMIT changed();
}

void WrapUpModel::tick() {
    m_now = QDateTime::currentDateTime();
    refresh();
}

void WrapUpModel::setTimePath(const QString &path) {
    if (path == m_timePath) {
        return;
    }
    m_timePath = path;
    m_cuts.clear();
    m_undo.clear();
    reload();
}

void WrapUpModel::setShown(const QString &day) {
    const QDate date = dayOf(day);
    if (!date.isValid() || date == m_shown) {
        return;
    }
    m_shown = date;
    m_events = eventsOf(m_eventMaps, m_shown);
    m_cuts.clear();
    m_undo.clear();
    refresh();
    loadJournal();
}

void WrapUpModel::setBlocks(const QVariantList &blocks) {
    m_blockMaps = blocks;
    m_blocks = blocksOf(blocks);
    refresh();
}

void WrapUpModel::setPhoneBlocks(const QVariantList &blocks) {
    m_phoneBlockMaps = blocks;
    m_phoneBlocks = blocksOf(blocks);
    refresh();
}

void WrapUpModel::setEvents(const QVariantList &events) {
    m_eventMaps = events;
    m_events = eventsOf(events, m_shown);
    refresh();
}

void WrapUpModel::setProjects(const QStringList &projects) {
    if (projects == m_projects) {
        return;
    }
    m_projects = projects;
    Q_EMIT changed();
}

// The pieces end at now on today, at midnight on a day before.
int WrapUpModel::until() const {
    if (m_shown < m_now.date()) {
        return MinutesPerDay;
    }
    if (m_shown > m_now.date()) {
        return 0;
    }
    const QTime time = m_now.time();
    return (time.hour() * 60) + time.minute();
}

void WrapUpModel::reload() {
    watch(); // an atomic save replaces the file, which ends the watch on the old one
    const std::expected<Document, QString> loaded = load(m_timePath);
    if (!loaded || *loaded == m_document) {
        return; // a file that can't be read keeps what the pass shows
    }
    m_document = *loaded;
    m_sessions = findSessions(m_document);
    refresh();
}

void WrapUpModel::watch() {
    const QString dir = QFileInfo(m_timePath).absolutePath();
    if (!m_watcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_timePath) && QFileInfo::exists(m_timePath)) {
        m_watcher.addPath(m_timePath);
    }
}

void WrapUpModel::refresh() {
    m_sessionPieces = sessionPieces(m_sessions, m_now);
    const DayWindow window = configuredDayWindow(m_configFile);
    m_pieces = wrapUpPieces({
        .blocks = m_blocks,
        .phoneBlocks = m_phoneBlocks,
        .sessions = m_sessionPieces,
        .events = m_events,
        .day = m_shown,
        .until = until(),
        .dayStart = window.start,
        .dayEnd = window.end,
        .cuts = m_cuts,
    });
    Q_EMIT changed();
}

QVariantList WrapUpModel::trays() const {
    const QString homeRow = QStringLiteral("ASDFGHJKL");
    const QList<ProjectTime> times = timePerProject(m_sessions, m_sessionPieces, m_shown, m_shown);
    const int day = std::max(1, dayMinutes());
    const auto trayOf = [&](const QString &name, bool area, const QString &key) {
        const auto same = [&](const ProjectTime &time) {
            return time.project == name && time.area == area;
        };
        const auto found = std::ranges::find_if(times, same);
        const int minutes = found == times.end() ? 0 : found->minutes;
        return QVariantMap{
            {QStringLiteral("name"), name},
            {QStringLiteral("area"), area},
            {QStringLiteral("key"), key},
            {QStringLiteral("hue"), projectHue(name)},
            {QStringLiteral("minutes"), minutes},
            {QStringLiteral("fill"), std::min(1.0, static_cast<double>(minutes) / day)},
        };
    };
    QVariantList trays;
    for (qsizetype i = 0; i < m_projects.size(); ++i) {
        trays.append(
            trayOf(m_projects.at(i), false, i < MaxKeys ? QString::number(i + 1) : QString()));
    }
    for (qsizetype i = 0; i < m_areas.size(); ++i) {
        trays.append(trayOf(m_areas.at(i), true, i < MaxKeys ? QString(homeRow.at(i)) : QString()));
    }
    return trays;
}

QVariantList WrapUpModel::pieces() const {
    QVariantList pieces;
    for (const WrapUpPiece &piece : m_pieces) {
        QVariantMap map{
            {QStringLiteral("start"), piece.start},
            {QStringLiteral("end"), piece.end},
            {QStringLiteral("kind"), kindName(piece.kind)},
            {QStringLiteral("apps"), piece.apps},
            {QStringLiteral("phoneApps"), piece.phoneApps},
            {QStringLiteral("title"), piece.title},
        };
        if (piece.session) {
            const Session &session = m_sessions.at(*piece.session);
            map.insert(QStringLiteral("tray"), session.project);
            map.insert(QStringLiteral("area"), session.area);
            map.insert(QStringLiteral("hue"), projectHue(session.project));
        }
        pieces.append(map);
    }
    return pieces;
}

QVariantList WrapUpModel::sums() const {
    const QList<ProjectTime> before = timePerProject(
        m_sessions, m_sessionPieces, m_shown.addDays(-AverageDays), m_shown.addDays(-1));
    QVariantList sums;
    for (const ProjectTime &time : timePerProject(m_sessions, m_sessionPieces, m_shown, m_shown)) {
        const auto same = [&time](const ProjectTime &other) {
            return other.project == time.project && other.area == time.area;
        };
        const auto earlier = std::ranges::find_if(before, same);
        const int average = earlier == before.end() ? 0 : earlier->minutes / AverageDays;
        sums.append(QVariantMap{
            {QStringLiteral("name"), time.project},
            {QStringLiteral("area"), time.area},
            {QStringLiteral("minutes"), time.minutes},
            {QStringLiteral("hue"), projectHue(time.project)},
            {QStringLiteral("average"), average},
        });
    }
    return sums;
}

int WrapUpModel::dayMinutes() const {
    int minutes = 0;
    for (const WrapUpPiece &piece : m_pieces) {
        minutes += piece.end - piece.start;
    }
    return minutes;
}

int WrapUpModel::sortedMinutes() const {
    int minutes = 0;
    for (const WrapUpPiece &piece : m_pieces) {
        minutes += piece.session ? piece.end - piece.start : 0;
    }
    return minutes;
}

QVariantMap WrapUpModel::longest() const {
    QVariantMap found;
    int most = 0;
    for (const WrapUpPiece &piece : m_pieces) {
        if (!piece.session || m_sessions.at(*piece.session).area) {
            continue;
        }
        if (piece.end - piece.start > most) {
            most = piece.end - piece.start;
            found = {
                {QStringLiteral("name"), m_sessions.at(*piece.session).project},
                {QStringLiteral("minutes"), most},
            };
        }
    }
    return found;
}

bool WrapUpModel::apply(const std::function<Document(const Document &, QList<Step> &)> &change) {
    QList<Step> steps;
    const std::expected<Document, QString> edited = topdo::update(
        m_timePath, [&](const Document &document) { return change(document, steps); });
    if (!edited) {
        return false;
    }
    if (!steps.isEmpty()) {
        m_undo.append({.steps = steps, .addedCuts = {}});
    }
    m_document = *edited;
    m_sessions = findSessions(m_document);
    refresh();
    return true;
}

bool WrapUpModel::sort(const QVariantList &pieces, int tray) {
    const qsizetype projects = m_projects.size();
    if (tray < 0 || tray >= projects + m_areas.size()) {
        return false;
    }
    const bool area = tray >= projects;
    const QString name = area ? m_areas.at(tray - projects) : m_projects.at(tray);
    QList<WrapUpPiece> chosen;
    QStringList lines; // the line of each chosen session, as the pass shows it
    for (const QVariant &index : pieces) {
        const int at = index.toInt();
        if (at < 0 || at >= m_pieces.size()) {
            continue;
        }
        const WrapUpPiece &piece = m_pieces.at(at);
        chosen.append(piece);
        lines.append(piece.session ? m_document.lines.at(m_sessions.at(*piece.session).line)
                                   : QString());
    }
    return apply([&](const Document &document, QList<Step> &steps) {
        Document edited = document;
        // Merge adjacent unsorted pieces into a single session line so sorting a range stays clean.
        QList<std::pair<int, int>> unsorted;
        for (qsizetype i = 0; i < chosen.size(); ++i) {
            const WrapUpPiece &piece = chosen.at(i);
            if (piece.kind != WrapUpPiece::Kind::Session) {
                if (!unsorted.isEmpty() && unsorted.last().second == piece.start) {
                    unsorted.last().second = piece.end;
                } else {
                    unsorted.append({piece.start, piece.end});
                }
                continue;
            }
            const std::optional<qsizetype> session = sessionReading(edited, lines.at(i));
            if (!session) {
                continue; // changed on disk since the pass showed it
            }
            const qsizetype line = findSessions(edited).at(*session).line;
            edited = setSessionTray(edited, *session, name, area);
            steps.append({.before = lines.at(i), .after = edited.lines.at(line)});
        }
        for (const auto &[start, end] : unsorted) {
            const SessionInput input{
                .date = m_shown,
                .start = start,
                .end = end,
                .project = name,
                .area = area,
                .note = QString(),
            };
            edited = addSession(edited, input);
            steps.append({.before = QString(), .after = sessionLine(input)});
        }
        return edited;
    });
}

bool WrapUpModel::unsort(int piece) {
    if (piece < 0 || piece >= m_pieces.size()) {
        return false;
    }
    const std::optional<qsizetype> sorted = m_pieces.at(piece).session;
    if (!sorted) {
        return false;
    }
    const QString line = m_document.lines.at(m_sessions.at(*sorted).line);
    return apply([&line](const Document &document, QList<Step> &steps) {
        const std::optional<qsizetype> session = sessionReading(document, line);
        if (!session) {
            return document;
        }
        steps.append({.before = line, .after = QString()});
        return removeSession(document, *session);
    });
}

bool WrapUpModel::split(int piece) {
    if (piece < 0 || piece >= m_pieces.size()) {
        return false;
    }
    const WrapUpPiece &target = m_pieces.at(piece);
    if (target.kind == WrapUpPiece::Kind::Session) {
        const std::optional<int> mid = midpointCut(target.start, target.end);
        return mid && splitAt(*mid);
    }
    if (!target.blockStarts.isEmpty()) {
        QList<int> added;
        for (const int cut : target.blockStarts) {
            if (!m_cuts.contains(cut)) {
                m_cuts.append(cut);
                added.append(cut);
            }
        }
        if (added.isEmpty()) {
            return false;
        }
        m_undo.append({.steps = {}, .addedCuts = added});
        refresh();
        return true;
    }
    const std::optional<int> mid = midpointCut(target.start, target.end);
    return mid && splitAt(*mid);
}

bool WrapUpModel::splitAt(int minute) {
    for (const WrapUpPiece &piece : m_pieces) {
        if (minute <= piece.start || minute >= piece.end) {
            continue;
        }
        if (piece.kind == WrapUpPiece::Kind::Session && piece.session) {
            const Session &existing = m_sessions.at(*piece.session);
            if (!existing.end || existing.date != m_shown) {
                return false;
            }
            const QString line = m_document.lines.at(existing.line);
            const SessionInput first{
                .date = m_shown,
                .start = piece.start,
                .end = minute,
                .project = existing.project,
                .area = existing.area,
                .note = existing.note,
            };
            const SessionInput second{
                .date = m_shown,
                .start = minute,
                .end = piece.end,
                .project = existing.project,
                .area = existing.area,
                .note = existing.note,
            };
            return apply([&](const Document &document, QList<Step> &steps) {
                const std::optional<qsizetype> session = sessionReading(document, line);
                if (!session) {
                    return document;
                }
                Document edited = removeSession(document, *session);
                steps.append({.before = line, .after = QString()});
                edited = addSession(edited, first);
                steps.append({.before = QString(), .after = sessionLine(first)});
                edited = addSession(edited, second);
                steps.append({.before = QString(), .after = sessionLine(second)});
                return edited;
            });
        }
        if (minute - piece.start < ShortestPiece || piece.end - minute < ShortestPiece) {
            return false;
        }
        if (m_cuts.contains(minute)) {
            return false;
        }
        m_cuts.append(minute);
        m_undo.append({.steps = {}, .addedCuts = {minute}});
        refresh();
        return true;
    }
    return false;
}

void WrapUpModel::setJournalDir(const QString &dir) {
    if (dir == m_journalDir) {
        return;
    }
    m_journalDir = dir;
    Q_EMIT changed();
    loadJournal();
}

// A journal that can't be read shows empty; a save then merges with whatever is there.
void WrapUpModel::loadJournal() {
    const std::expected<Document, QString> loaded = load(journalFilePath(m_journalDir, m_shown));
    m_journal = loaded.value_or(Document{});
    Q_EMIT journalChanged();
}

QString WrapUpModel::question() const { return questionOf(m_shown, m_questions); }

QString WrapUpModel::journal() const {
    const Document offered =
        question().isEmpty() ? m_journal : withSection(m_journal, m_shown, question());
    return QString::fromUtf8(render(offered));
}

bool WrapUpModel::saveJournal(const QString &text) {
    if (text == journal()) {
        return true; // nothing typed: no file, nor an empty section, for a quiet evening
    }
    const Document edited = parse(text.toUtf8());
    const std::expected<Document, QString> saved =
        topdo::saveJournal(journalFilePath(m_journalDir, m_shown), m_journal, edited);
    if (!saved) {
        return false;
    }
    m_journal = *saved;
    Q_EMIT journalChanged();
    return true;
}

bool WrapUpModel::addTomorrow(const QString &text, const QString &journal) {
    const QString thing = text.trimmed();
    if (thing.isEmpty()) {
        return false;
    }
    const Document edited =
        withSection(parse(journal.toUtf8()), m_shown, m_tomorrowPrompt, {thing});
    return saveJournal(QString::fromUtf8(render(edited)));
}

bool WrapUpModel::undo() {
    if (m_undo.isEmpty()) {
        return false;
    }
    const UndoEntry entry = m_undo.takeLast();
    if (!entry.addedCuts.isEmpty()) {
        for (const int cut : entry.addedCuts) {
            m_cuts.removeOne(cut);
        }
        refresh();
        return true;
    }
    const QList<Step> &steps = entry.steps;
    const std::expected<Document, QString> edited =
        topdo::update(m_timePath, [&steps](const Document &document) {
            Document result = document;
            for (qsizetype i = steps.size() - 1; i >= 0; --i) {
                result = undone(result, steps.at(i).before, steps.at(i).after);
            }
            return result;
        });
    if (!edited) {
        return false;
    }
    m_document = *edited;
    m_sessions = findSessions(m_document);
    refresh();
    return true;
}

} // namespace topdo
