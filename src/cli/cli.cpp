#include "cli.h"
#include "edits.h"
#include "journalsync.h"
#include "query.h"
#include "shorthand.h"
#include "store.h"
#include "syncclient.h"
#include "syncstate.h"
#include "timer.h"
#include "todos.h"

#include <QCommandLineParser>
#include <QDate>
#include <QEventLoop>
#include <QFileInfo>

#include <algorithm>
#include <functional>

namespace topdo {

namespace {

constexpr int Failure = 1;
constexpr int UsageError = 2;

// What every command gets: the todo file, the arguments after the command name, and the options.
struct Request {
    QString path;
    QStringList arguments;
    bool all = false;
    bool today = false;
    std::optional<QString> project; // add: the project to add to
    std::optional<QString> under;   // add: the number of the todo to add a subtask to
};

using Edit = Change;

int fail(QTextStream &err, const QString &message) {
    err << "topdo: " << message << '\n';
    return Failure;
}

int listCommand(const Request &request, QTextStream &out, QTextStream &err) {
    const std::expected<Document, QString> document = load(request.path);
    if (!document) {
        return fail(err, document.error());
    }
    const QStringList lines = request.today
                                  ? listTodayLines(*document, QDate::currentDate(), request.all)
                                  : listLines(*document, request.all);
    for (const QString &line : lines) {
        out << line << '\n';
    }
    return 0;
}

int pathCommand(const Request &request, QTextStream &out) {
    out << request.path << '\n';
    return 0;
}

// Applies the edit to the file on disk, and saves only if it succeeded and changed something.
int editCommand(const Request &request, const Edit &edit, QTextStream &err) {
    const std::expected<Document, QString> edited = update(request.path, edit);
    if (!edited) {
        return fail(err, edited.error());
    }
    return 0;
}

// Syncs one file and waits until it is done.
// Runs a SyncClient or a JournalSync to its end.
template <typename Client, typename Settings>
SyncResult syncBlocking(const Settings &settings) {
    Client client(settings);
    SyncResult result;
    QEventLoop loop;
    QObject::connect(&client, &Client::finished, &loop, [&](const SyncResult &finished) {
        result = finished;
        loop.quit();
    });
    client.sync();
    loop.exec();
    return result;
}

// The exit status of a sync that didn't reach Synced, after saying why; nothing if it did.
std::optional<int> failure(const SyncResult &result, const QString &server, QTextStream &err) {
    switch (result.outcome) {
    case SyncOutcome::Synced:
        return std::nullopt;
    case SyncOutcome::Offline:
        return fail(err, QStringLiteral("cannot reach %1: %2").arg(server, result.message));
    case SyncOutcome::Failed:
        return fail(err, result.message);
    }
    return std::nullopt;
}

// Syncs the todo file, the deadlines file, the timer's file and the projects' outcomes beside it,
// then the journal, with the server in topdo.conf; see docs/design/sync.md. Stops at the first
// file that doesn't sync.
int syncCommand(const Request &request, QTextStream &err) {
    const QString server = configuredSyncServer(defaultConfigFile());
    if (server.isEmpty()) {
        return fail(err,
                    QStringLiteral("no sync server: set sync= in %1").arg(defaultConfigFile()));
    }
    const std::expected<QString, QString> token = readToken(defaultTokenFile());
    if (!token) {
        return fail(err, token.error());
    }
    const QString dir = QFileInfo(request.path).absolutePath();
    for (const QString &file :
         {request.path, deadlineFilePath(dir), timeFilePath(dir), projectsFilePath(dir)}) {
        const SyncResult result = syncBlocking<SyncClient>(SyncSettings{
            .server = QUrl(server),
            .token = *token,
            .file = file,
            .stateDir = defaultStateDir(),
        });
        if (const std::optional<int> status = failure(result, server, err)) {
            return *status;
        }
    }
    const SyncResult journal = syncBlocking<JournalSync>(JournalSyncSettings{
        .server = QUrl(server),
        .token = *token,
        .journalDir = journalDirPath(dir),
        .stateDir = defaultStateDir(),
    });
    return failure(journal, server, err).value_or(0);
}

// The todo numbers given as arguments; anything that isn't a number fails like a missing todo.
std::expected<QList<qsizetype>, QString> parseNumbers(const QStringList &arguments) {
    QList<qsizetype> numbers;
    for (const QString &argument : arguments) {
        bool ok = false;
        const qsizetype number = argument.toLongLong(&ok);
        if (!ok) {
            return std::unexpected(QStringLiteral("no todo %1").arg(argument));
        }
        numbers.append(number);
    }
    return numbers;
}

Edit eachTodo(const QStringList &arguments, const TodoEdit &edit) {
    return [=](const Document &document) -> std::expected<Document, QString> {
        const std::expected<QList<qsizetype>, QString> numbers = parseNumbers(arguments);
        if (!numbers) {
            return std::unexpected(numbers.error());
        }
        return editTodos(document, *numbers, edit);
    };
}

Edit addTo(const QString &text, const std::optional<QString> &project) {
    return [=](const Document &document) -> std::expected<Document, QString> {
        return addTodo(document, text, project);
    };
}

Edit addUnder(const QString &text, const QString &number) {
    const auto addSubtaskTo = [text](const Document &document, qsizetype todo) {
        return addSubtask(document, todo, text);
    };
    return eachTodo({number}, addSubtaskTo);
}

// The words of a todo's text, joined with spaces. Line breaks become spaces too, so that one todo
// stays one line.
QString joinText(const QStringList &words) { return words.join(u' ').simplified(); }

int usageError(const QCommandLineParser &parser, const QString &message, QTextStream &err) {
    err << "topdo: " << message << "\n\n" << parser.helpText();
    return UsageError;
}

int runCommand(const QString &command,
               const Request &request,
               const QCommandLineParser &parser,
               QTextStream &out,
               QTextStream &err) {
    const QStringList &arguments = request.arguments;
    if (command == u"list") {
        return listCommand(request, out, err);
    }
    if (command == u"path") {
        return pathCommand(request, out);
    }
    if (command == u"sync") {
        return syncCommand(request, err);
    }
    if (command == u"timer") {
        const QString dir = QFileInfo(request.path).absolutePath();
        const std::expected<int, QString> status =
            timerCommand(timeFilePath(dir), arguments, out, err);
        return status ? *status : usageError(parser, status.error(), err);
    }
    if (command == u"add") {
        const QString text = expandDates(joinText(arguments), QDate::currentDate());
        if (text.isEmpty()) {
            return usageError(parser, QStringLiteral("add needs the todo's text"), err);
        }
        if (request.under && request.project) {
            return usageError(
                parser, QStringLiteral("add takes --project or --under, not both"), err);
        }
        const Edit edit =
            request.under ? addUnder(text, *request.under) : addTo(text, request.project);
        return editCommand(request, edit, err);
    }
    const bool numbered = command == u"done" || command == u"undone" || command == u"rm";
    if (numbered && arguments.isEmpty()) {
        return usageError(parser, QStringLiteral("%1 needs todo numbers").arg(command), err);
    }
    if (command == u"done") {
        return editCommand(request,
                           eachTodo(arguments,
                                    [](const Document &document, qsizetype todo) {
                                        return setDone(document, todo, true, QDate::currentDate());
                                    }),
                           err);
    }
    if (command == u"undone") {
        return editCommand(request,
                           eachTodo(arguments,
                                    [](const Document &document, qsizetype todo) {
                                        return setDone(document, todo, false, QDate::currentDate());
                                    }),
                           err);
    }
    if (command == u"rm") {
        return editCommand(request, eachTodo(arguments, removeTodo), err);
    }
    if (command == u"edit") {
        const QString text = expandDates(joinText(arguments.mid(1)), QDate::currentDate());
        if (text.isEmpty()) {
            return usageError(parser, QStringLiteral("edit needs a todo number and text"), err);
        }
        const auto setTextTo = [text](const Document &document, qsizetype todo) {
            return setText(document, todo, text);
        };
        return editCommand(request, eachTodo({arguments.first()}, setTextTo), err);
    }
    return usageError(parser, QStringLiteral("unknown command \"%1\"").arg(command), err);
}

} // namespace

int runCli(const QStringList &arguments, QTextStream &out, QTextStream &err) {
    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("A todo list in a todo.txt file.\n\n"
                       "Commands:\n"
                       "  list                 the open todos, numbered, as written\n"
                       "  add <text>...        add a todo\n"
                       "  done <n>...          tick todos\n"
                       "  undone <n>...        untick todos\n"
                       "  edit <n> <text>...   replace a todo's text\n"
                       "  rm <n>...            remove todos with their subtasks\n"
                       "  timer                the running timer, if one runs\n"
                       "  timer start +p|@a [note]\n"
                       "                       start a timer on a project or an area\n"
                       "  timer stop           stop the timer\n"
                       "  timer add [date] HH:MM-HH:MM +p|@a [note]\n"
                       "                       add a session to time.txt\n"
                       "  path                 the path of the todo file\n"
                       "  sync                 sync the todo file with the sync server"));
    parser.addPositionalArgument(QStringLiteral("command"), QStringLiteral("What to do."));
    parser.addOption(
        {QStringLiteral("dir"), QStringLiteral("Use this todo folder."), QStringLiteral("folder")});
    parser.addOption({QStringLiteral("all"), QStringLiteral("list: also show done todos.")});
    parser.addOption(
        {QStringLiteral("today"), QStringLiteral("list: show today's planned todos in order.")});
    parser.addOption({QStringLiteral("project"),
                      QStringLiteral("add: add to this +project."),
                      QStringLiteral("name")});
    parser.addOption({QStringLiteral("under"),
                      QStringLiteral("add: add as a subtask of this todo."),
                      QStringLiteral("n")});
    if (!parser.parse(arguments)) {
        return usageError(parser, parser.errorText(), err);
    }
    QStringList positional = parser.positionalArguments();
    if (positional.isEmpty()) {
        return usageError(parser, QStringLiteral("no command given"), err);
    }
    const QString command = positional.takeFirst();
    const QString dir =
        parser.isSet("dir") ? parser.value("dir") : configuredDir(defaultConfigFile());
    const Request request{
        .path = todoFilePath(dir),
        .arguments = positional,
        .all = parser.isSet("all"),
        .today = parser.isSet("today"),
        .project = parser.isSet("project") ? std::optional(parser.value("project")) : std::nullopt,
        .under = parser.isSet("under") ? std::optional(parser.value("under")) : std::nullopt,
    };
    return runCommand(command, request, parser, out, err);
}

} // namespace topdo
