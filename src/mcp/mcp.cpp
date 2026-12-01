#include "mcp.h"
#include "edits.h"
#include "query.h"
#include "store.h"
#include "timelog.h"
#include "todos.h"

#include <QDateTime>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <expected>

namespace topdo {

namespace {

// JSON-RPC error codes.
constexpr int ParseError = -32700;
constexpr int InvalidRequest = -32600;
constexpr int MethodNotFound = -32601;
constexpr int InvalidParams = -32602;

// The MCP versions topdo speaks, newest first.
QStringList knownVersions() { return {"2025-06-18", "2025-03-26", "2024-11-05"}; }

// A protocol error, as JSON-RPC answers it.
struct RpcError {
    int code = 0;
    QString message;
};

QJsonObject response(const QJsonValue &id, const QJsonValue &result) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
}

QJsonObject errorResponse(const QJsonValue &id, const RpcError &error) {
    const QJsonObject body{{"code", error.code}, {"message", error.message}};
    return {{"jsonrpc", "2.0"}, {"id", id}, {"error", body}};
}

// A tool's answer: text for the assistant, marked as an error if the call failed.
QJsonObject toolResult(const QString &text, bool isError = false) {
    const QJsonObject content{{"type", "text"}, {"text", text}};
    return {{"content", QJsonArray{content}}, {"isError", isError}};
}

QJsonObject schema(const QJsonObject &properties, const QStringList &required) {
    return {
        {"type", "object"},
        {"properties", properties},
        {"required", QJsonArray::fromStringList(required)},
    };
}

QJsonObject tool(const QString &name, const QString &description, const QJsonObject &input) {
    return {{"name", name}, {"description", description}, {"inputSchema", input}};
}

QJsonArray toolList() {
    const QJsonObject numbers{
        {"type", "array"},
        {"items", QJsonObject{{"type", "integer"}}},
        {"description", "Todo numbers, as list_todos shows them."},
    };
    const QJsonObject integer{{"type", "integer"}};
    const QJsonObject text{{"type", "string"}};
    const QJsonObject boolean{{"type", "boolean"}};
    return {
        tool("list_todos",
             "List the open todos (all of them with all: true), or today's planned todos in plan "
             "order with today: true, one per line: the todo's number, then its todo.txt line.",
             schema({{"all", boolean}, {"today", boolean}}, {})),
        tool("plan_todos",
             "Plan todos for a day (YYYY-MM-DD, today if left out), or unplan them with "
             "unplan: true.",
             schema({{"numbers", numbers}, {"day", text}, {"unplan", boolean}}, {"numbers"})),
        tool("reorder_today",
             "Move an open todo planned for today to a 1-based position in today's plan.",
             schema({{"number", integer}, {"position", integer}}, {"number", "position"})),
        tool("add_todo",
             "Add a todo. Give project to add it to a +project, or under to add it as a subtask "
             "of that todo number. The text may hold todo.txt markers such as due:2026-12-01.",
             schema({{"text", text}, {"project", text}, {"under", integer}}, {"text"})),
        tool("complete_todos", "Mark todos as done.", schema({{"numbers", numbers}}, {"numbers"})),
        tool("reopen_todos",
             "Mark done todos as open again.",
             schema({{"numbers", numbers}}, {"numbers"})),
        tool("edit_todo",
             "Replace a todo's text, keeping its done mark, priority and dates. The new text "
             "replaces all of it, tags such as id:, p: and due: included: repeat the ones to "
             "keep.",
             schema({{"number", integer}, {"text", text}}, {"number", "text"})),
        tool("remove_todos",
             "Remove todos with their subtasks. The numbers of the todos after them change.",
             schema({{"numbers", numbers}}, {"numbers"})),
        tool("timer_start",
             "Start the timer on a project, from now, with an optional note; it stops the "
             "running timer first. The session is a line of time.txt.",
             schema({{"project", text}, {"note", text}}, {"project"})),
        tool("timer_stop", "Stop the running timer.", schema({}, {})),
        tool("time_report",
             "The time spent per project from one day to another (YYYY-MM-DD, both included; "
             "today if left out), from the timer's sessions: the totals, then each day.",
             schema({{"from", text}, {"to", text}}, {})),
    };
}

std::expected<QString, RpcError> stringArgument(const QJsonObject &arguments, const QString &key) {
    const QJsonValue value = arguments.value(key);
    if (!value.isString()) {
        return std::unexpected(
            RpcError{.code = InvalidParams, .message = key + " must be a string"});
    }
    return value.toString();
}

bool isInteger(const QJsonValue &value) {
    return value.isDouble() && value.toDouble() == static_cast<double>(value.toInteger());
}

std::expected<qsizetype, RpcError> integerArgument(const QJsonObject &arguments,
                                                   const QString &key) {
    const QJsonValue value = arguments.value(key);
    if (!isInteger(value)) {
        return std::unexpected(
            RpcError{.code = InvalidParams, .message = key + " must be an integer"});
    }
    return value.toInteger();
}

std::expected<QList<qsizetype>, RpcError> numbersArgument(const QJsonObject &arguments) {
    const QJsonValue value = arguments.value("numbers");
    const QJsonArray array = value.toArray();
    const bool integers = std::ranges::all_of(array, isInteger);
    if (!value.isArray() || array.isEmpty() || !integers) {
        return std::unexpected(
            RpcError{.code = InvalidParams, .message = "numbers must be integers"});
    }
    QList<qsizetype> numbers;
    for (const auto &number : array) {
        numbers.append(number.toInteger());
    }
    return numbers;
}

QString joinedNumbers(const QList<qsizetype> &numbers) {
    QStringList words;
    for (const qsizetype number : numbers) {
        words.append(QString::number(number));
    }
    return words.join(u", ");
}

// The lines of `after` that aren't in `before`: what an add wrote.
QStringList newLines(const Document &before, const Document &after) {
    QStringList added = after.lines;
    for (const QString &line : before.lines) {
        added.removeOne(line);
    }
    return added;
}

// A day argument, YYYY-MM-DD, or today if it is left out.
std::expected<QDate, RpcError> dayArgument(const QJsonObject &arguments, const QString &key) {
    if (!arguments.contains(key)) {
        return QDate::currentDate();
    }
    const QDate day = QDate::fromString(arguments.value(key).toString(), Qt::ISODate);
    if (!day.isValid()) {
        return std::unexpected(
            RpcError{.code = InvalidParams, .message = key + " must be YYYY-MM-DD"});
    }
    return day;
}

// A project by its name, an area with its "@", so the two can't be mistaken.
QString trayName(const ProjectTime &time) { return time.area ? u'@' + time.project : time.project; }

// time_report's answer: one line per project and area with its time, the most first, and "all",
// then a blank line and one line per day and tray.
QString timeReport(const Document &document, QDate from, QDate to) {
    const QList<Session> sessions = findSessions(document);
    const QList<Piece> pieces = sessionPieces(sessions, QDateTime::currentDateTime());
    const QList<ProjectTime> total = timePerProject(sessions, pieces, from, to);
    if (total.isEmpty()) {
        return QStringLiteral("no time from %1 to %2")
            .arg(from.toString(Qt::ISODate), to.toString(Qt::ISODate));
    }
    QStringList lines;
    for (const ProjectTime &time : total) {
        lines.append(trayName(time) + u"  " + length(time.minutes));
    }
    lines.append(u"all  " + length(minutesIn(pieces, from, to)));
    lines.append(QString());
    for (QDate day = from; day <= to; day = day.addDays(1)) {
        for (const ProjectTime &time : timePerProject(sessions, pieces, day, day)) {
            lines.append(day.toString(Qt::ISODate) + u"  " + trayName(time) + u"  " +
                         length(time.minutes));
        }
    }
    return lines.join(u'\n');
}

// The tools, on the todo file at `path` and the timer's file beside it. Each reads the file
// afresh through the store.
class Tools {
  public:
    Tools(QString path, QString timePath)
        : m_path(std::move(path)), m_timePath(std::move(timePath)) {}

    std::expected<QJsonObject, RpcError> startTimer(const QJsonObject &arguments) const {
        const std::expected<QString, RpcError> project = stringArgument(arguments, "project");
        if (!project) {
            return std::unexpected(project.error());
        }
        const QString trimmed = project->trimmed();
        const QString name = trimmed.startsWith(u'+') ? trimmed.sliced(1) : trimmed;
        if (name.isEmpty() || name.contains(u' ')) {
            return toolResult("timer_start needs a project name without spaces", true);
        }
        const QString note = arguments.value("note").toString().simplified();
        const QDateTime now = QDateTime::currentDateTime();
        const std::expected<Document, QString> edited =
            update(m_timePath, [&](const Document &document) -> std::expected<Document, QString> {
                return topdo::startTimer(
                    document, {.project = name, .area = false, .note = note}, now);
            });
        if (!edited) {
            return toolResult(edited.error(), true);
        }
        const QList<Session> sessions = findSessions(*edited);
        const qsizetype running = runningSession(sessions).value_or(0);
        return toolResult(u"started: " + edited->lines.at(sessions.at(running).line));
    }

    [[nodiscard]] QJsonObject stopTimer() const {
        const QDateTime now = QDateTime::currentDateTime();
        const std::expected<Document, QString> edited =
            update(m_timePath, [&](const Document &document) -> std::expected<Document, QString> {
                if (!runningSession(findSessions(document))) {
                    return std::unexpected(QStringLiteral("no timer runs"));
                }
                return topdo::stopTimer(document, now);
            });
        return edited ? toolResult(QStringLiteral("stopped")) : toolResult(edited.error(), true);
    }

    std::expected<QJsonObject, RpcError> report(const QJsonObject &arguments) const {
        const std::expected<QDate, RpcError> from = dayArgument(arguments, "from");
        const std::expected<QDate, RpcError> to = dayArgument(arguments, "to");
        if (!from || !to) {
            return std::unexpected(from ? to.error() : from.error());
        }
        const std::expected<Document, QString> document = load(m_timePath);
        if (!document) {
            return toolResult(document.error(), true);
        }
        return toolResult(timeReport(*document, *from, *to));
    }

    [[nodiscard]] QJsonObject list(const QJsonObject &arguments) const {
        const std::expected<Document, QString> document = load(m_path);
        if (!document) {
            return toolResult(document.error(), true);
        }
        const bool all = arguments.value("all").toBool();
        const QStringList lines = arguments.value("today").toBool()
                                      ? listTodayLines(*document, QDate::currentDate(), all)
                                      : listLines(*document, all);
        return toolResult(lines.isEmpty() ? QStringLiteral("no todos") : lines.join(u'\n'));
    }

    std::expected<QJsonObject, RpcError> plan(const QJsonObject &arguments) const {
        const std::expected<QList<qsizetype>, RpcError> numbers = numbersArgument(arguments);
        if (!numbers) {
            return std::unexpected(numbers.error());
        }
        const bool unplan = arguments.value("unplan").toBool();
        const std::expected<QDate, RpcError> day =
            unplan ? std::expected<QDate, RpcError>(QDate()) : dayArgument(arguments, "day");
        if (!day) {
            return std::unexpected(day.error());
        }
        const std::optional<QDate> target = unplan ? std::nullopt : std::optional(*day);
        const auto change = [target](const Document &document, qsizetype todo) {
            return setPlanned(document, todo, target);
        };
        const QString verb = unplan ? QStringLiteral("unplanned") : QStringLiteral("planned");
        return editEach(*numbers, change, verb + u": " + joinedNumbers(*numbers));
    }

    std::expected<QJsonObject, RpcError> reorderToday(const QJsonObject &arguments) const {
        const std::expected<qsizetype, RpcError> number = integerArgument(arguments, "number");
        const std::expected<qsizetype, RpcError> position = integerArgument(arguments, "position");
        if (!number || !position) {
            return std::unexpected(number ? position.error() : number.error());
        }
        if (*position < 1) {
            return toolResult("position must be at least 1", true);
        }
        const QDate today = QDate::currentDate();
        const std::expected<Document, QString> edited =
            update(m_path, [&](const Document &document) -> std::expected<Document, QString> {
                const TodoList list = findTodos(document);
                if (*number < 1 || *number > list.todos.size()) {
                    return std::unexpected(QStringLiteral("no todo %1").arg(*number));
                }
                const Todo &todo = list.todos.at(*number - 1);
                if (todo.done || todo.planned != today) {
                    return std::unexpected(
                        QStringLiteral("todo %1 is not an open todo planned for today")
                            .arg(*number));
                }
                return reorderPlanned(document, today, *number - 1, *position - 1);
            });
        if (!edited) {
            return toolResult(edited.error(), true);
        }
        return toolResult(QStringLiteral("reordered: %1 -> %2").arg(*number).arg(*position));
    }

    std::expected<QJsonObject, RpcError> add(const QJsonObject &arguments) const {
        const std::expected<QString, RpcError> text = stringArgument(arguments, "text");
        if (!text) {
            return std::unexpected(text.error());
        }
        const QString line = text->simplified();
        if (line.isEmpty()) {
            return toolResult("add_todo needs the todo's text", true);
        }
        const bool hasProject = arguments.contains("project");
        const bool hasUnder = arguments.contains("under");
        if (hasProject && hasUnder) {
            return toolResult("add_todo takes project or under, not both", true);
        }
        Change change = [line](const Document &document) -> std::expected<Document, QString> {
            return addTodo(document, line, std::nullopt);
        };
        if (hasProject) {
            const std::expected<QString, RpcError> project = stringArgument(arguments, "project");
            if (!project) {
                return std::unexpected(project.error());
            }
            change = [line, name = *project](const Document &document) {
                return std::expected<Document, QString>(addTodo(document, line, name));
            };
        }
        if (hasUnder) {
            const std::expected<qsizetype, RpcError> under = integerArgument(arguments, "under");
            if (!under) {
                return std::unexpected(under.error());
            }
            change = [line, number = *under](const Document &document) {
                const auto addTo = [&line](const Document &edited, qsizetype todo) {
                    return addSubtask(edited, todo, line);
                };
                return editTodos(document, {number}, addTo);
            };
        }
        return addWith(change, line);
    }

    std::expected<QJsonObject, RpcError> setDone(const QJsonObject &arguments, bool done) const {
        const std::expected<QList<qsizetype>, RpcError> numbers = numbersArgument(arguments);
        if (!numbers) {
            return std::unexpected(numbers.error());
        }
        const auto tick = [done](const Document &document, qsizetype todo) {
            return topdo::setDone(document, todo, done, QDate::currentDate());
        };
        const QString verb = done ? QStringLiteral("completed") : QStringLiteral("reopened");
        return editEach(*numbers, tick, verb + u": " + joinedNumbers(*numbers));
    }

    std::expected<QJsonObject, RpcError> edit(const QJsonObject &arguments) const {
        const std::expected<qsizetype, RpcError> number = integerArgument(arguments, "number");
        const std::expected<QString, RpcError> text = stringArgument(arguments, "text");
        if (!number || !text) {
            return std::unexpected(number ? text.error() : number.error());
        }
        const QString line = text->simplified();
        if (line.isEmpty()) {
            return toolResult("edit_todo needs the todo's new text", true);
        }
        const auto setTextTo = [&line](const Document &document, qsizetype todo) {
            return setText(document, todo, line);
        };
        const std::expected<Document, QString> edited =
            update(m_path, [&](const Document &document) {
                return editTodos(document, {*number}, setTextTo);
            });
        if (!edited) {
            return toolResult(edited.error(), true);
        }
        const TodoList list = findTodos(*edited);
        const QString written = edited->lines.at(list.todos.at(*number - 1).line);
        return toolResult(u"edited: " + written);
    }

    std::expected<QJsonObject, RpcError> remove(const QJsonObject &arguments) const {
        const std::expected<QList<qsizetype>, RpcError> numbers = numbersArgument(arguments);
        if (!numbers) {
            return std::unexpected(numbers.error());
        }
        const QString done = u"removed: " + joinedNumbers(*numbers) +
                             u"; the numbers of the todos after them have changed";
        return editEach(*numbers, removeTodo, done);
    }

  private:
    [[nodiscard]] QJsonObject
    editEach(const QList<qsizetype> &numbers, const TodoEdit &edit, const QString &done) const {
        const std::expected<Document, QString> edited = update(
            m_path, [&](const Document &document) { return editTodos(document, numbers, edit); });
        return edited ? toolResult(done) : toolResult(edited.error(), true);
    }

    [[nodiscard]] QJsonObject addWith(const Change &change, const QString &text) const {
        Document before;
        const std::expected<Document, QString> edited =
            update(m_path, [&](const Document &document) {
                before = document;
                return change(document);
            });
        if (!edited) {
            return toolResult(edited.error(), true);
        }
        const QStringList added = newLines(before, *edited);
        const auto written = std::ranges::find_if(
            added, [&text](const QString &line) { return line.startsWith(text); });
        return toolResult(u"added: " + (written != added.end() ? *written : text));
    }

    QString m_path;
    QString m_timePath;
};

std::expected<QJsonObject, RpcError> callTool(const Tools &tools, const QJsonObject &params) {
    const QString name = params.value("name").toString();
    const QJsonObject arguments = params.value("arguments").toObject();
    if (name == u"list_todos") {
        return tools.list(arguments);
    }
    if (name == u"plan_todos") {
        return tools.plan(arguments);
    }
    if (name == u"reorder_today") {
        return tools.reorderToday(arguments);
    }
    if (name == u"add_todo") {
        return tools.add(arguments);
    }
    if (name == u"complete_todos") {
        return tools.setDone(arguments, true);
    }
    if (name == u"reopen_todos") {
        return tools.setDone(arguments, false);
    }
    if (name == u"edit_todo") {
        return tools.edit(arguments);
    }
    if (name == u"remove_todos") {
        return tools.remove(arguments);
    }
    if (name == u"timer_start") {
        return tools.startTimer(arguments);
    }
    if (name == u"timer_stop") {
        return tools.stopTimer();
    }
    if (name == u"time_report") {
        return tools.report(arguments);
    }
    return std::unexpected(RpcError{.code = InvalidParams, .message = u"unknown tool " + name});
}

QJsonObject initializeResult(const QJsonObject &params) {
    const QString asked = params.value("protocolVersion").toString();
    const QStringList known = knownVersions();
    const QString version = known.contains(asked) ? asked : known.first();
    return {
        {"protocolVersion", version},
        {"capabilities", QJsonObject{{"tools", QJsonObject{}}}},
        {"serverInfo", QJsonObject{{"name", "topdo"}, {"version", TOPDO_VERSION}}},
    };
}

std::expected<QJsonValue, RpcError>
dispatch(const Tools &tools, const QString &method, const QJsonObject &params) {
    if (method == u"initialize") {
        return initializeResult(params);
    }
    if (method == u"ping") {
        return QJsonObject{};
    }
    if (method == u"tools/list") {
        return QJsonObject{{"tools", toolList()}};
    }
    if (method == u"tools/call") {
        return callTool(tools, params);
    }
    return std::unexpected(
        RpcError{.code = MethodNotFound, .message = u"unknown method " + method});
}

// The answer to one line of input; nothing for a notification.
std::optional<QJsonObject> answer(const Tools &tools, const QByteArray &line) {
    QJsonParseError parseError;
    const QJsonDocument message = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return errorResponse(QJsonValue::Null,
                             {.code = ParseError, .message = parseError.errorString()});
    }
    const QJsonObject request = message.object();
    const QJsonValue method = request.value("method");
    if (!message.isObject() || !method.isString()) {
        return errorResponse(request.value("id"),
                             {.code = InvalidRequest, .message = "not a JSON-RPC request"});
    }
    if (!request.contains("id")) {
        return std::nullopt; // a notification: no answer
    }
    const QJsonValue id = request.value("id");
    const auto result = dispatch(tools, method.toString(), request.value("params").toObject());
    return result ? response(id, *result) : errorResponse(id, result.error());
}

} // namespace

int runMcp(const QStringList &arguments, QTextStream &in, QTextStream &out, QTextStream &err) {
    const qsizetype dirAt = arguments.indexOf("--dir");
    const bool dirGiven = dirAt >= 0 && dirAt + 1 < arguments.size();
    const QString dir = dirGiven ? arguments.at(dirAt + 1) : configuredDir(defaultConfigFile());
    const Tools tools(todoFilePath(dir), timeFilePath(dir));
    err << "topdo mcp: serving " << todoFilePath(dir) << '\n';
    err.flush();
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (line.trimmed().isEmpty()) {
            continue;
        }
        const std::optional<QJsonObject> reply = answer(tools, line.toUtf8());
        if (reply) {
            out << QJsonDocument(*reply).toJson(QJsonDocument::Compact) << '\n';
            out.flush();
        }
    }
    return 0;
}

} // namespace topdo
