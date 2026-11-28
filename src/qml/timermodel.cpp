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
    if (!m_running) {
        return {};
    }
    const int start = m_sessions.at(*m_running).start;
    return QTime(start / 60, start % 60).toString(QStringLiteral("HH:mm"));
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
            {QStringLiteral("minutes"), time.minutes},
            {QStringLiteral("hue"), projectHue(time.project)},
        });
    }
    return projects;
}

int TimerModel::dayMinutes() const { return minutesIn(m_pieces, m_day, m_day); }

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
    update(
        [&](const Document &document) { return topdo::startTimer(document, project, note, now); });
}

void TimerModel::stop() {
    const QDateTime now = m_now;
    update([now](const Document &document) { return topdo::stopTimer(document, now); });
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

int TimerModel::minutes(const QString &project, const QString &from, const QString &to) const {
    const QDate first = QDate::fromString(from, Qt::ISODate);
    const QDate last = QDate::fromString(to, Qt::ISODate);
    return minutesIn(piecesOf(m_sessions, m_pieces, project), first, last);
}

bool TimerModel::timed(const QString &project) const {
    return std::ranges::any_of(m_sessions,
                               [&project](const Session &s) { return s.project == project; });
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
    QList<Piece> rows;
    std::ranges::copy_if(m_pieces, std::back_inserter(rows), [this](const Piece &piece) {
        return piece.date == m_day;
    });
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
