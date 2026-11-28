#include "timelog.h"
#include "todoline.h"

#include <QRegularExpression>

#include <algorithm>

namespace topdo {

namespace {

// A moment on the wall clock as minutes since a fixed day, so that a running session can be cut
// at midnight without time zones: time.txt holds local times as written.
using Stamp = qint64;

Stamp stampOf(QDate date, int minute) { return (date.toJulianDay() * MinutesPerDay) + minute; }

Stamp stampOf(const QDateTime &moment) {
    const QTime time = moment.time();
    return stampOf(moment.date(), (time.hour() * 60) + time.minute());
}

QDate dayOf(Stamp stamp) { return QDate::fromJulianDay(stamp / MinutesPerDay); }

// "HH:MM" as minutes, up to 24:00 when `allowMidnight`; "H:MM" too when `typed`.
std::optional<int> minuteOf(const QString &text, bool allowMidnight, bool typed) {
    static const QRegularExpression written(QStringLiteral(R"(^(\d{2}):(\d{2})$)"));
    static const QRegularExpression loose(QStringLiteral(R"(^(\d{1,2}):(\d{2})$)"));
    const QRegularExpressionMatch match = (typed ? loose : written).match(text);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const int hour = match.captured(1).toInt();
    const int minute = match.captured(2).toInt();
    if (minute > 59) {
        return std::nullopt;
    }
    const int total = (hour * 60) + minute;
    const int last = allowMidnight ? MinutesPerDay : MinutesPerDay - 1;
    return total <= last ? std::optional(total) : std::nullopt;
}

struct Times {
    int start = 0;
    std::optional<int> end;
};

// "09:30-11:05", or "14:10-" for a running session when `allowRunning`; rule 3.
std::optional<Times> timesOf(const QString &word, bool typed, bool allowRunning) {
    const qsizetype dash = word.indexOf(u'-');
    if (dash < 0) {
        return std::nullopt;
    }
    const std::optional<int> start = minuteOf(word.first(dash), false, typed);
    if (!start) {
        return std::nullopt;
    }
    const QString endText = word.sliced(dash + 1);
    if (endText.isEmpty()) {
        return allowRunning ? std::optional(Times{.start = *start, .end = std::nullopt})
                            : std::nullopt;
    }
    const std::optional<int> end = minuteOf(endText, true, typed);
    if (!end || *end <= *start) {
        return std::nullopt;
    }
    return Times{.start = *start, .end = end};
}

} // namespace

std::optional<ProjectNote> projectAndNote(const QStringList &words) {
    const auto isTray = [](const QString &word) {
        return word.size() > 1 && (word.at(0) == u'+' || word.at(0) == u'@');
    };
    const auto found = std::ranges::find_if(words, isTray);
    if (found == words.end()) {
        return std::nullopt;
    }
    QStringList rest = words;
    rest.removeAt(std::distance(words.begin(), found));
    return ProjectNote{
        .project = found->sliced(1), .area = found->at(0) == u'@', .note = rest.join(u' ')};
}

namespace {

std::optional<QDate> dateOf(const QString &word) {
    const QDate date = QDate::fromString(word, Qt::ISODate);
    return date.isValid() && word.size() == 10 ? std::optional(date) : std::nullopt;
}

std::optional<Session> readSession(const QString &line, qsizetype index) {
    const QStringList words = wordsOf(line);
    if (words.size() < 3 || !line.startsWith(words.first())) {
        return std::nullopt;
    }
    const std::optional<QDate> date = dateOf(words.at(0));
    const std::optional<Times> times = timesOf(words.at(1), false, true);
    const std::optional<ProjectNote> rest = projectAndNote(words.sliced(2));
    if (!date || !times || !rest) {
        return std::nullopt;
    }
    return Session{
        .line = index,
        .date = *date,
        .start = times->start,
        .end = times->end,
        .project = rest->project,
        .area = rest->area,
        .note = rest->note,
    };
}

QString clockOf(int minute) {
    return QStringLiteral("%1:%2")
        .arg(minute / 60, 2, 10, QChar(u'0'))
        .arg(minute % 60, 2, 10, QChar(u'0'));
}

// Where a running session's time ends: `now`, or the start of the next running session; rule 4.
Stamp runningEnd(const QList<Session> &sessions, const Session &running, Stamp now) {
    const Stamp start = stampOf(running.date, running.start);
    Stamp end = now;
    for (const Session &other : sessions) {
        const Stamp otherStart = stampOf(other.date, other.start);
        if (!other.end && otherStart > start) {
            end = std::min(end, otherStart);
        }
    }
    return end;
}

// The stretch from `start` to `end` cut at every midnight.
QList<Piece> cutIntoDays(qsizetype session, Stamp start, Stamp end, bool running) {
    QList<Piece> pieces;
    for (Stamp dayStart = stampOf(dayOf(start), 0); dayStart < end; dayStart += MinutesPerDay) {
        const Stamp from = std::max(start, dayStart);
        const Stamp to = std::min(end, dayStart + MinutesPerDay);
        if (from < to) {
            pieces.append({
                .session = session,
                .date = dayOf(dayStart),
                .start = static_cast<int>(from - dayStart),
                .end = static_cast<int>(to - dayStart),
                .running = running,
            });
        }
    }
    return pieces;
}

qsizetype lineOf(const Document &document, qsizetype session) {
    return findSessions(document).at(session).line;
}

SessionInput inputOf(const Session &session, const Piece &piece) {
    return {
        .date = piece.date,
        .start = piece.start,
        .end = piece.end,
        .project = session.project,
        .area = session.area,
        .note = session.note,
    };
}

} // namespace

QList<Session> findSessions(const Document &document) {
    QList<Session> sessions;
    for (qsizetype i = 0; i < document.lines.size(); ++i) {
        const std::optional<Session> session = readSession(document.lines.at(i), i);
        if (session) {
            sessions.append(*session);
        }
    }
    return sessions;
}

QList<qsizetype> unreadableLines(const Document &document) {
    QList<qsizetype> lines;
    for (qsizetype i = 0; i < document.lines.size(); ++i) {
        const QString &line = document.lines.at(i);
        if (!isBlank(line) && !readSession(line, i)) {
            lines.append(i);
        }
    }
    return lines;
}

std::optional<qsizetype> runningSession(const QList<Session> &sessions) {
    std::optional<qsizetype> latest;
    for (qsizetype i = 0; i < sessions.size(); ++i) {
        const Session &session = sessions.at(i);
        if (session.end) {
            continue;
        }
        const Stamp start = stampOf(session.date, session.start);
        if (!latest || start >= stampOf(sessions.at(*latest).date, sessions.at(*latest).start)) {
            latest = i;
        }
    }
    return latest;
}

QList<Piece> sessionPieces(const QList<Session> &sessions, const QDateTime &now) {
    const Stamp nowStamp = stampOf(now);
    QList<Piece> pieces;
    for (qsizetype i = 0; i < sessions.size(); ++i) {
        const Session &session = sessions.at(i);
        const Stamp start = stampOf(session.date, session.start);
        const Stamp end = session.end ? stampOf(session.date, *session.end)
                                      : runningEnd(sessions, session, nowStamp);
        pieces.append(cutIntoDays(i, start, end, !session.end));
    }
    std::ranges::stable_sort(
        pieces, {}, [](const Piece &piece) { return stampOf(piece.date, piece.start); });
    return pieces;
}

int minutesIn(const QList<Piece> &pieces, QDate from, QDate to) {
    int minutes = 0;
    for (const Piece &piece : pieces) {
        if (piece.date >= from && piece.date <= to) {
            minutes += piece.end - piece.start;
        }
    }
    return minutes;
}

QList<Piece>
piecesOf(const QList<Session> &sessions, const QList<Piece> &pieces, const QString &project) {
    QList<Piece> found;
    for (const Piece &piece : pieces) {
        const Session &session = sessions.at(piece.session);
        if (!session.area && session.project == project) {
            found.append(piece);
        }
    }
    return found;
}

QList<ProjectTime>
timePerProject(const QList<Session> &sessions, const QList<Piece> &pieces, QDate from, QDate to) {
    QList<ProjectTime> times;
    for (const Piece &piece : pieces) {
        if (piece.date < from || piece.date > to) {
            continue;
        }
        const Session &session = sessions.at(piece.session);
        const auto isTray = [&session](const ProjectTime &time) {
            return time.project == session.project && time.area == session.area;
        };
        const auto found = std::ranges::find_if(times, isTray);
        if (found == times.end()) {
            times.append({.project = session.project,
                          .area = session.area,
                          .minutes = piece.end - piece.start});
        } else {
            found->minutes += piece.end - piece.start;
        }
    }
    std::ranges::sort(times, [](const ProjectTime &a, const ProjectTime &b) {
        if (a.area != b.area) {
            return !a.area;
        }
        return a.minutes != b.minutes ? a.minutes > b.minutes : a.project < b.project;
    });
    return times;
}

QSet<qsizetype> overlappingSessions(const QList<Piece> &pieces) {
    QSet<qsizetype> found;
    for (qsizetype i = 0; i < pieces.size(); ++i) {
        for (qsizetype j = i + 1; j < pieces.size(); ++j) {
            const Piece &a = pieces.at(i);
            const Piece &b = pieces.at(j);
            if (a.session != b.session && a.date == b.date && a.start < b.end && b.start < a.end) {
                found.insert(a.session);
                found.insert(b.session);
            }
        }
    }
    return found;
}

QString sessionLine(const SessionInput &input) {
    const QString end = input.end ? clockOf(*input.end) : QString();
    const QChar marker = input.area ? u'@' : u'+';
    QString line = QStringLiteral("%1 %2-%3 %4%5")
                       .arg(input.date.toString(Qt::ISODate), clockOf(input.start), end)
                       .arg(marker)
                       .arg(input.project);
    if (!input.note.isEmpty()) {
        line += u' ' + input.note;
    }
    return line;
}

std::optional<SessionInput> parseSessionInput(const QString &text, QDate day) {
    QStringList words = wordsOf(text);
    if (!words.isEmpty()) {
        const std::optional<QDate> date = dateOf(words.first());
        if (date) {
            day = *date;
            words.removeFirst();
        }
    }
    if (words.isEmpty()) {
        return std::nullopt;
    }
    const std::optional<Times> times = timesOf(words.first(), true, true);
    const std::optional<ProjectNote> rest = projectAndNote(words.sliced(1));
    if (!times || !rest) {
        return std::nullopt;
    }
    return SessionInput{
        .date = day,
        .start = times->start,
        .end = times->end,
        .project = rest->project,
        .area = rest->area,
        .note = rest->note,
    };
}

std::optional<QDateTime>
awaySince(const Session &running, const QList<QDateTime> &blockEnds, const QDateTime &now) {
    constexpr qint64 AwayMinutes = 30;
    const QDateTime start(running.date, QTime(running.start / 60, running.start % 60));
    QDateTime left = start;
    for (const QDateTime &end : blockEnds) {
        if (end > left) {
            left = end;
        }
    }
    if (left.secsTo(now) < AwayMinutes * 60) {
        return std::nullopt;
    }
    return left;
}

double projectHue(const QString &project) {
    // FNV-1a over the UTF-8 bytes: simple, and the same everywhere, unlike qHash, which is seeded.
    quint32 hash = 2166136261U;
    for (const char byte : project.toUtf8()) {
        hash = (hash ^ static_cast<quint8>(byte)) * 16777619U;
    }
    return static_cast<double>(hash % 360) / 360;
}

QString clockLength(int minutes) {
    return QStringLiteral("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar(u'0'));
}

QString length(int minutes) {
    if (minutes < 60) {
        return QStringLiteral("%1 min").arg(minutes);
    }
    return QStringLiteral("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar(u'0'));
}

Document addSession(const Document &document, const SessionInput &input) {
    Document edited = document;
    edited.lines.insert(afterLastText(document.lines), sessionLine(input));
    return edited;
}

Document setSession(const Document &document, qsizetype session, const SessionInput &input) {
    Document edited = document;
    edited.lines[lineOf(document, session)] = sessionLine(input);
    return edited;
}

Document removeSession(const Document &document, qsizetype session) {
    Document edited = document;
    edited.lines.remove(lineOf(document, session));
    return edited;
}

Document
setSessionTray(const Document &document, qsizetype session, const QString &tray, bool area) {
    // The tray word, alone between spaces, after the date and the times; rule 5.
    static const QRegularExpression word(QStringLiteral(R"(^(\S+ \S+(?: .*?)??) [+@]\S+(?= |$))"));
    Document edited = document;
    QString &line = edited.lines[lineOf(document, session)];
    const QRegularExpressionMatch match = word.match(line);
    const QString marked = (area ? u'@' : u'+') + tray;
    line.replace(
        match.capturedEnd(1) + 1, match.capturedLength(0) - match.capturedLength(1) - 1, marked);
    return edited;
}

Document stopTimer(const Document &document, const QDateTime &at) {
    const QList<Session> sessions = findSessions(document);
    const QList<Piece> pieces = sessionPieces(sessions, at);
    Document edited = document;
    // From the last line up, so that the lines still to edit keep their index.
    for (qsizetype i = sessions.size() - 1; i >= 0; --i) {
        const Session &session = sessions.at(i);
        if (session.end) {
            continue;
        }
        QStringList lines;
        for (const Piece &piece : pieces) {
            if (piece.session == i) {
                lines.append(sessionLine(inputOf(session, piece)));
            }
        }
        edited.lines.remove(session.line);
        for (qsizetype j = 0; j < lines.size(); ++j) {
            edited.lines.insert(session.line + j, lines.at(j));
        }
    }
    return edited;
}

Document startTimer(const Document &document, const ProjectNote &tray, const QDateTime &now) {
    const QTime time = now.time();
    const SessionInput input{
        .date = now.date(),
        .start = (time.hour() * 60) + time.minute(),
        .end = std::nullopt,
        .project = tray.project,
        .area = tray.area,
        .note = tray.note,
    };
    return addSession(stopTimer(document, now), input);
}

} // namespace topdo
