#include "timer.h"
#include "store.h"
#include "timelog.h"

#include <QDateTime>

namespace topdo {

namespace {

constexpr int Failure = 1;

int fail(QTextStream &err, const QString &message) {
    err << "topdo: " << message << '\n';
    return Failure;
}

int apply(const QString &timeFile, const Change &change, QTextStream &err) {
    const std::expected<Document, QString> edited = update(timeFile, change);
    return edited ? 0 : fail(err, edited.error());
}

// Prints the running session as written and how long it has run: "2026-11-28 14:10- +A  1:24".
int showCommand(const QString &timeFile, QTextStream &out, QTextStream &err) {
    const std::expected<Document, QString> document = load(timeFile);
    if (!document) {
        return fail(err, document.error());
    }
    const QList<Session> sessions = findSessions(*document);
    const std::optional<qsizetype> running = runningSession(sessions);
    if (!running) {
        return Failure;
    }
    const QList<Piece> pieces = sessionPieces(sessions, QDateTime::currentDateTime());
    int minutes = 0;
    for (const Piece &piece : pieces) {
        minutes += piece.session == *running ? piece.end - piece.start : 0;
    }
    const qsizetype line = sessions.at(*running).line;
    out << document->lines.at(line) << "  " << clockLength(minutes) << '\n';
    return 0;
}

int stopCommand(const QString &timeFile, QTextStream &err) {
    const auto stop = [](const Document &document) -> std::expected<Document, QString> {
        if (!runningSession(findSessions(document))) {
            return std::unexpected(QStringLiteral("no timer runs"));
        }
        return stopTimer(document, QDateTime::currentDateTime());
    };
    return apply(timeFile, stop, err);
}

int startCommand(const QString &timeFile,
                 const QString &project,
                 const QString &note,
                 QTextStream &err) {
    const auto start = [&](const Document &document) -> std::expected<Document, QString> {
        return startTimer(document, project, note, QDateTime::currentDateTime());
    };
    return apply(timeFile, start, err);
}

int addCommand(const QString &timeFile, const SessionInput &input, QTextStream &err) {
    const auto add = [&](const Document &document) -> std::expected<Document, QString> {
        return addSession(document, input);
    };
    return apply(timeFile, add, err);
}

} // namespace

std::expected<int, QString> timerCommand(const QString &timeFile,
                                         const QStringList &arguments,
                                         QTextStream &out,
                                         QTextStream &err) {
    if (arguments.isEmpty()) {
        return showCommand(timeFile, out, err);
    }
    const QString &action = arguments.first();
    const QStringList rest = arguments.sliced(1);
    if (action == u"stop" && rest.isEmpty()) {
        return stopCommand(timeFile, err);
    }
    if (action == u"start") {
        const std::optional<ProjectNote> words = projectAndNote(rest);
        if (!words) {
            return std::unexpected(QStringLiteral("timer start needs a +project"));
        }
        return startCommand(timeFile, words->project, words->note, err);
    }
    if (action == u"add") {
        const std::optional<SessionInput> input =
            parseSessionInput(rest.join(u' '), QDate::currentDate());
        if (!input) {
            return std::unexpected(
                QStringLiteral("timer add needs [YYYY-MM-DD] HH:MM-HH:MM +project"));
        }
        return addCommand(timeFile, *input, err);
    }
    return std::unexpected(
        QStringLiteral("unknown timer command \"%1\"").arg(arguments.join(u' ')));
}

} // namespace topdo
