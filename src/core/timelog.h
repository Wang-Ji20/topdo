#pragma once

#include "document.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

constexpr int MinutesPerDay = 24 * 60;

// A line of time.txt; see docs/design/timer.md, rules 1 to 5. Times are minutes since midnight. Its
// tray is a project or, with `area`, an area of docs/design/wrapup.md.
struct Session {
    qsizetype line = 0; // index in Document::lines
    QDate date;
    int start = 0;
    std::optional<int> end; // up to MinutesPerDay; none while the session runs
    QString project;        // the first +word or @word, without the "+" or "@"
    bool area = false;      // whether that word is an @word
    QString note;           // the other words

    friend bool operator==(const Session &, const Session &) = default;
};

struct ProjectNote {
    QString project; // without the "+" or "@"
    bool area = false;
    QString note;

    friend bool operator==(const ProjectNote &, const ProjectNote &) = default;
};

// The first +word or @word of the words is the tray, the others, joined with spaces, the note;
// rule 5. Nothing without either.
std::optional<ProjectNote> projectAndNote(const QStringList &words);

// The sessions of a time.txt document, in file order.
QList<Session> findSessions(const Document &document);

// The lines that are neither blank nor a session; rule 6.
QList<qsizetype> unreadableLines(const Document &document);

// The running session the timer shows: the one without an end that starts last. Rule 4.
std::optional<qsizetype> runningSession(const QList<Session> &sessions);

// A stretch of a session within one day, with the end of a running session worked out: now, or
// the start of the next running session, whichever comes first (rule 4).
struct Piece {
    qsizetype session = 0; // index in the sessions
    QDate date;
    int start = 0;
    int end = 0;
    bool running = false;

    friend bool operator==(const Piece &, const Piece &) = default;
};

// Every session cut into its days, by date and start. A piece is never empty: a running session
// that hasn't begun by `now` has none.
QList<Piece> sessionPieces(const QList<Session> &sessions, const QDateTime &now);

// The minutes of the pieces from `from` to `to`, both included.
int minutesIn(const QList<Piece> &pieces, QDate from, QDate to);

// The pieces of one project; an area of the same name doesn't count.
QList<Piece>
piecesOf(const QList<Session> &sessions, const QList<Piece> &pieces, const QString &project);

struct ProjectTime {
    QString project;
    bool area = false;
    int minutes = 0;

    friend bool operator==(const ProjectTime &, const ProjectTime &) = default;
};

// The time per tray from `from` to `to`, both included: the projects, then the areas, each the
// most first, ties by name.
QList<ProjectTime>
timePerProject(const QList<Session> &sessions, const QList<Piece> &pieces, QDate from, QDate to);

// The sessions that share some time with another one: written by hand over each other.
QSet<qsizetype> overlappingSessions(const QList<Piece> &pieces);

// What the panel's TIME input, `topdo timer add` and the edits write: a session without its line.
struct SessionInput {
    QDate date;
    int start = 0;
    std::optional<int> end;
    QString project;
    bool area = false;
    QString note;

    friend bool operator==(const SessionInput &, const SessionInput &) = default;
};

// The line of a session: "YYYY-MM-DD HH:MM-HH:MM +Project note", or "@area" for an area.
QString sessionLine(const SessionInput &input);

// A typed session: an optional date YYYY-MM-DD (otherwise `day`), start and end as H:MM or HH:MM
// joined by "-", then the words with a +project or an @area. Without an end, "9:30-", a running
// session: a timer started back then. Nothing if a part is missing or the times break rule 3.
std::optional<SessionInput> parseSessionInput(const QString &text, QDate day);

// The hue of a project's colour, from 0 to 1: the same for a name on every device and every day.
double projectHue(const QString &project);

// Where the user left a running session, as "A forgotten timer" in docs/design/timer.md has it:
// the end of the last ActivityWatch block that ends in the session, or without one its start.
// Nothing while that is less than 30 minutes before now, or a block still runs.
std::optional<QDateTime>
awaySince(const Session &running, const QList<QDateTime> &blockEnds, const QDateTime &now);

// "1:24": a running timer's length on the badge.
QString clockLength(int minutes);

// "1 h 24", "40 min": a length elsewhere in the panel and in the CLI.
QString length(int minutes);

// Edits of time.txt; rule 8: each changes only its own lines. `session` is an index into
// findSessions(document).

// Adds a session after the last line that isn't blank.
Document addSession(const Document &document, const SessionInput &input);

Document setSession(const Document &document, qsizetype session, const SessionInput &input);

Document removeSession(const Document &document, qsizetype session);

// Sorts a session into another tray: its first +word or @word becomes `tray`, with "@" for an
// area; nothing else on the line changes. See docs/design/wrapup.md, "① Sort".
Document
setSessionTray(const Document &document, qsizetype session, const QString &tray, bool area);

// Ends every running session where its piece ends at `at`, split at midnight into one line per
// day (rule 3). A session left without time is removed.
Document stopTimer(const Document &document, const QDateTime &at);

// Stops the timer at `now`, then adds a running session on the tray from now.
Document startTimer(const Document &document, const ProjectNote &tray, const QDateTime &now);

} // namespace topdo
