#include "timermodel.h"
#include "store.h"

#include <QFileInfo>

#include <algorithm>
#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

constexpr auto ClockInterval = 10s; // finds a new minute within 10 seconds
constexpr int OverdueMinutes = 4 * 60;

QDateTime toMinute(const QDateTime &moment) {
    const QTime time = moment.time();
    return {moment.date(), QTime(time.hour(), time.minute())};
}

SessionInput inputOf(const Session &session) {
    return {
        .date = session.date,
        .start = session.start,
        .end = session.end,
        .project = session.project,
        .area = session.area,
        .note = session.note,
    };
}

// What the input line holds to edit a session: its line without the date.
QString typedLine(const Session &session) {
    constexpr qsizetype DateAndSpace = 11;
    return sessionLine(inputOf(session)).sliced(DateAndSpace);
}

// Whether two lists of rows show the same pieces, though perhaps not of the same length: then a
// new minute changes the rows' data, and the list keeps its highlight.
bool sameRows(const QList<Piece> &a, const QList<Piece> &b) {
    return std::ranges::equal(a, b, [](const Piece &x, const Piece &y) {
        return x.session == y.session && x.start == y.start;
    });
}

// The ends of ActivityWatch's blocks, as TodayModel.activity offers them.
QList<QDateTime> blockEnds(const QVariant &activity) {
    QList<QDateTime> ends;
    for (const QVariant &block : activity.toList()) {
        ends.append(block.toMap().value(QStringLiteral("end")).toDateTime().toLocalTime());
    }
    return ends;
}

// The lane of each piece of a day, sorted by start: a piece over an earlier one in the left lane
// takes the right one.
QList<int> lanesOf(const QList<Piece> &pieces) {
    QList<int> lanes(pieces.size(), 0);
    for (qsizetype i = 0; i < pieces.size(); ++i) {
        for (qsizetype j = 0; j < i; ++j) {
            if (lanes.at(j) == 0 && pieces.at(j).end > pieces.at(i).start) {
                lanes[i] = 1;
            }
        }
    }
    return lanes;
}

QString clockOf(int minute) {
    return QTime(minute / 60, minute % 60).toString(QStringLiteral("HH:mm"));
}

// A project's last sessions, the latest first, for its view in the project column.
QVariantList
recentOf(const QList<Session> &sessions, const QList<Piece> &pieces, const QString &project) {
    constexpr qsizetype Recent = 3;
    QList<qsizetype> found;
    for (qsizetype i = 0; i < sessions.size(); ++i) {
        if (!sessions.at(i).area && sessions.at(i).project == project) {
            found.append(i);
        }
    }
    std::ranges::sort(found, std::ranges::greater{}, [&sessions](qsizetype i) {
        return std::pair(sessions.at(i).date, sessions.at(i).start);
    });
    QVariantList recent;
    for (const qsizetype i : found.first(std::min(Recent, found.size()))) {
        const Session &session = sessions.at(i);
        int minutes = 0;
        for (const Piece &piece : pieces) {
            minutes += piece.session == i ? piece.end - piece.start : 0;
        }
        recent.append(QVariantMap{
            {QStringLiteral("day"), session.date.toString(QStringLiteral("ddd d"))},
            {QStringLiteral("start"), clockOf(session.start)},
            {QStringLiteral("end"), session.end ? clockOf(*session.end) : QString()},
            {QStringLiteral("minutes"), minutes},
            {QStringLiteral("note"), session.note},
        });
    }
    return recent;
}

// The minutes of a project in each of the last `count` weeks, from Monday, this one last.
QVariantList weeksOf(const QList<Piece> &pieces, QDate today, int count) {
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    QVariantList weeks;
    for (int week = count - 1; week >= 0; --week) {
        const QDate start = monday.addDays(-7L * week);
        weeks.append(minutesIn(pieces, start, start.addDays(6)));
    }
    return weeks;
}

// TimerModel::projectTimes.
QVariantMap
timesOf(const QList<Session> &sessions, const QList<Piece> &pieces, const QDateTime &now) {
    constexpr int Weeks = 8;
    const QDate today = now.date();
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    QVariantMap times;
    for (const Session &session : sessions) {
        if (session.area || times.contains(session.project)) {
            continue; // an area has no card
        }
        const QList<Piece> own = piecesOf(sessions, pieces, session.project);
        times.insert(session.project,
                     QVariantMap{
                         {QStringLiteral("today"), minutesIn(own, today, today)},
                         {QStringLiteral("week"), minutesIn(own, monday, today)},
                         {QStringLiteral("all"), minutesIn(own, QDate(1, 1, 1), today)},
                         {QStringLiteral("weeks"), weeksOf(own, today, Weeks)},
                         {QStringLiteral("recent"), recentOf(sessions, pieces, session.project)},
                     });
    }
    return times;
}

} // namespace

TimerModel::TimerModel(QObject *parent)
    : QAbstractListModel(parent),
      m_path(timeFilePath(configuredDir(defaultConfigFile()))),
      m_now(toMinute(QDateTime::currentDateTime())),
      m_day(m_now.date()) {
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &TimerModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &TimerModel::reload);
    connect(&m_clock, &QTimer::timeout, this, &TimerModel::tick);
    m_clock.start(ClockInterval);
    reload();
}

int TimerModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant TimerModel::data(const QModelIndex &index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Piece &piece = m_rows.at(index.row());
    const Session &session = m_sessions.at(piece.session);
    switch (static_cast<Role>(role)) {
    case NumberRole:
        return static_cast<int>(piece.session + 1);
    case ProjectRole:
        return session.project;
    case NoteRole:
        return session.note;
    case StartRole:
        return piece.start;
    case EndRole:
        return piece.end;
    case MinutesRole:
        return piece.end - piece.start;
    case RunningRole:
        return piece.running;
    case OverlapsRole:
        return m_overlapping.contains(piece.session);
    case LineRole:
        return typedLine(session);
    case HueRole:
        return projectHue(session.project);
    case LaneRole:
        return m_lanes.at(index.row());
    }
    return {};
}

QHash<int, QByteArray> TimerModel::roleNames() const {
    return {
        {NumberRole, "number"},
        {ProjectRole, "project"},
        {NoteRole, "note"},
        {StartRole, "start"},
        {EndRole, "end"},
        {MinutesRole, "minutes"},
        {RunningRole, "running"},
        {OverlapsRole, "overlaps"},
        {LineRole, "line"},
        {HueRole, "hue"},
        {LaneRole, "lane"},
    };
}

void TimerModel::setPath(const QString &path) {
    if (path == m_path) {
        return;
    }
    m_path = path;
    Q_EMIT pathChanged();
    reload();
}

void TimerModel::setNow(const QDateTime &now) {
    m_clock.stop();
    m_now = toMinute(now);
    refresh();
}

void TimerModel::setActivity(const QVariant &activity) {
    if (activity == m_activity) {
        return;
    }
    m_activity = activity;
    refresh();
}

QString TimerModel::awaySince() const {
    return m_awaySince ? m_awaySince->toString(QStringLiteral("HH:mm")) : QString();
}

void TimerModel::setDay(const QString &day) {
    const QDate date = QDate::fromString(day, Qt::ISODate);
    if (!date.isValid() || date == m_day) {
        return;
    }
    m_day = date;
    refresh();
}

QString TimerModel::runningProject() const {
    return m_running ? m_sessions.at(*m_running).project : QString();
}

QString TimerModel::runningNote() const {
    return m_running ? m_sessions.at(*m_running).note : QString();
}

QString TimerModel::runningSince() const {
    return m_running ? clockOf(m_sessions.at(*m_running).start) : QString();
}

int TimerModel::runningMinutes() const {
    int minutes = 0;
    for (const Piece &piece : m_pieces) {
        minutes += piece.session == m_running ? piece.end - piece.start : 0;
    }
    return minutes;
}

bool TimerModel::overdue() const { return runningMinutes() >= OverdueMinutes; }

QVariantList TimerModel::dayProjects() const {
    QVariantList projects;
    for (const ProjectTime &time : timePerProject(m_sessions, m_pieces, m_day, m_day)) {
        projects.append(QVariantMap{
            {QStringLiteral("project"), time.project},
            {QStringLiteral("area"), time.area},
            {QStringLiteral("minutes"), time.minutes},
            {QStringLiteral("hue"), projectHue(time.project)},
        });
    }
    return projects;
}

int TimerModel::dayMinutes() const { return minutesIn(m_pieces, m_day, m_day); }

QVariantList TimerModel::busy() const {
    QVariantList busy;
    for (const Piece &piece : m_rows) {
        busy.append(QVariantMap{
            {QStringLiteral("start"), piece.start},
            {QStringLiteral("end"), piece.end},
        });
    }
    return busy;
}

QStringList TimerModel::unreadable() const {
    QStringList lines;
    if (!m_document) {
        return lines;
    }
    for (const qsizetype line : unreadableLines(*m_document)) {
        lines.append(m_document->lines.at(line));
    }
    return lines;
}

void TimerModel::start(const QString &project, const QString &note) {
    const QDateTime now = m_now;
    update([&](const Document &document) {
        return topdo::startTimer(document, {.project = project, .area = false, .note = note}, now);
    });
}

void TimerModel::stop() {
    const QDateTime now = m_now;
    update([now](const Document &document) { return topdo::stopTimer(document, now); });
}

void TimerModel::stopAtAway() {
    if (!m_awaySince) {
        return;
    }
    const QDateTime at = *m_awaySince;
    update([at](const Document &document) { return topdo::stopTimer(document, at); });
}

void TimerModel::toggle(const QString &project, const QString &note) {
    if (runs(project, note)) {
        stop();
    } else {
        start(project, note);
    }
}

bool TimerModel::runs(const QString &project, const QString &note) const {
    return m_running && runningProject() == project && (note.isEmpty() || runningNote() == note);
}

bool TimerModel::add(const QString &text) {
    const std::optional<SessionInput> input = parseSessionInput(text, m_day);
    if (!input) {
        return false;
    }
    return update([&input](const Document &document) { return addSession(document, *input); });
}

bool TimerModel::change(int number, const QString &text) {
    if (number < 1 || number > m_sessions.size()) {
        return false;
    }
    const std::optional<SessionInput> input =
        parseSessionInput(text, m_sessions.at(number - 1).date);
    if (!input) {
        return false;
    }
    return edit(number, [&input](const Document &document, qsizetype session) {
        return setSession(document, session, *input);
    });
}

void TimerModel::remove(int number) {
    if (number < 1 || number > m_sessions.size()) {
        return;
    }
    const QString line = sessionLine(inputOf(m_sessions.at(number - 1)));
    if (edit(number, removeSession)) {
        m_removed = line;
    }
}

void TimerModel::undo() {
    if (!m_removed) {
        return;
    }
    const QList<Session> removed = findSessions({.lines = {*m_removed}});
    m_removed.reset();
    update([&removed](const Document &document) {
        return addSession(document, inputOf(removed.first()));
    });
}

double TimerModel::hue(const QString &project) const { return projectHue(project); }

void TimerModel::reload() {
    watch(); // an atomic save replaces the file, which ends the watch on the old one
    const std::expected<Document, QString> loaded = load(m_path);
    if (!loaded) {
        setError(loaded.error());
        return;
    }
    setError({});
    show(*loaded);
}

void TimerModel::show(const Document &document) {
    if (m_document == document) {
        return; // nothing changed, for example the watcher seeing our own save
    }
    m_document = document;
    m_sessions = findSessions(document);
    refresh();
}

// Works out the pieces at the clock's minute, and the rows of the shown day.
void TimerModel::refresh() {
    m_pieces = sessionPieces(m_sessions, m_now);
    m_overlapping = overlappingSessions(m_pieces);
    m_running = runningSession(m_sessions);
    m_projectTimes = timesOf(m_sessions, m_pieces, m_now);
    m_awaySince = m_running && !m_activity.isNull()
                      ? topdo::awaySince(m_sessions.at(*m_running), blockEnds(m_activity), m_now)
                      : std::nullopt;
    QList<Piece> rows;
    std::ranges::copy_if(m_pieces, std::back_inserter(rows), [this](const Piece &piece) {
        return piece.date == m_day;
    });
    m_lanes = lanesOf(rows);
    if (sameRows(rows, m_rows)) {
        m_rows = std::move(rows);
        if (!m_rows.isEmpty()) {
            Q_EMIT dataChanged(index(0), index(static_cast<int>(m_rows.size()) - 1));
        }
    } else {
        beginResetModel();
        m_rows = std::move(rows);
        endResetModel();
    }
    Q_EMIT changed();
}

void TimerModel::tick() {
    const QDateTime now = toMinute(QDateTime::currentDateTime());
    if (now != m_now) {
        m_now = now;
        refresh();
    }
}

// Edits one session. A number that no longer names one, because the file changed since the panel
// last showed it, changes nothing.
bool TimerModel::edit(int number,
                      const std::function<Document(const Document &, qsizetype)> &change) {
    return update([number, &change](const Document &document) {
        const qsizetype session = number - 1;
        if (session < 0 || session >= findSessions(document).size()) {
            return document;
        }
        return change(document, session);
    });
}

// Applies an edit through the store, which starts from the file on disk. Returns whether it
// reached the file.
bool TimerModel::update(const std::function<Document(const Document &)> &change) {
    const std::expected<Document, QString> edited = topdo::update(m_path, change);
    if (!edited) {
        setError(edited.error());
        return false;
    }
    setError({});
    show(*edited);
    return true;
}

void TimerModel::watch() {
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!m_watcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void TimerModel::setError(const QString &error) {
    if (error == m_error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged();
}

} // namespace topdo
