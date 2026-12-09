#include "bridge.h"
#include "document.h"
#include "edits.h"
#include "folds.h"
#include "gtd.h"
#include "listrows.h"
#include "merge.h"
#include "shorthand.h"
#include "todos.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <expected>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

using Answer = std::expected<QJsonObject, QString>;

QJsonValue dateJson(const std::optional<QDate> &day) {
    return day ? QJsonValue(day->toString(Qt::ISODate)) : QJsonValue(QJsonValue::Null);
}

QJsonObject rowJson(const RowShown &row) {
    return {
        {u"number"_s, row.number},
        {u"groupLine"_s, row.groupLine},
        {u"title"_s, row.title},
        {u"text"_s, row.text},
        {u"editText"_s, row.editText},
        {u"priority"_s, row.priority},
        {u"done"_s, row.done},
        {u"depth"_s, row.depth},
        {u"section"_s, row.section},
        {u"due"_s, dateJson(row.due)},
        {u"tags"_s, QJsonArray::fromStringList(row.tags)},
        {u"planned"_s, row.planned},
        {u"foldable"_s, row.foldable},
        {u"folded"_s, row.folded},
        {u"hidden"_s, row.hidden},
        {u"project"_s, row.project},
        {u"start"_s, dateJson(row.start)},
        {u"repeat"_s, row.repeat},
    };
}

Document documentAt(const QJsonObject &request, const QString &key) {
    const QByteArray bytes = request.value(key).toString().toUtf8();
    return parse(bytes);
}

std::expected<QDate, QString> todayOf(const QJsonObject &request) {
    const QDate today = QDate::fromString(request.value(u"today"_s).toString(), Qt::ISODate);
    if (!today.isValid()) {
        return std::unexpected(u"today must be a date, YYYY-MM-DD"_s);
    }
    return today;
}

Answer listView(const QJsonObject &request) {
    const std::expected<QDate, QString> today = todayOf(request);
    if (!today) {
        return std::unexpected(today.error());
    }
    const TodoList list = findTodos(documentAt(request, u"file"_s));
    const View view = viewNamed(request.value(u"view"_s).toString());
    const QString filter = request.value(u"filter"_s).toString();
    const QJsonObject asked = request.value(u"shown"_s).toObject();
    const Shown shown{
        .done = asked.value(u"done"_s).toBool(),
        .earlierDone = asked.value(u"earlierDone"_s).toBool(),
        .later = asked.value(u"later"_s).toBool(),
    };
    // As in the panel: while something is typed, folds don't count, and only a tree folds.
    const bool folding = filter.isEmpty() && isTree(view);
    const Folds folds = folding ? parseFolds(request.value(u"folds"_s).toString()) : Folds{};
    const QList<qsizetype> todos = viewTodos(list, view, filter, shown, *today);
    QJsonArray rows;
    for (const Row &row : foldedRows(list, todos, folds)) {
        rows.append(rowJson(rowShown(list, row, view, folds, *today)));
    }
    return QJsonObject{
        {u"rows"_s, rows},
        {u"later"_s, laterCount(list, view, *today)},
        {u"earlierDone"_s, earlierDoneCount(list, view, *today)},
    };
}

// The todo an edit's "number" names, as an index into the list, if there is one.
std::expected<qsizetype, QString> todoNamed(const TodoList &list, const QJsonObject &edit) {
    const int number = edit.value(u"number"_s).toInt();
    if (number < 1 || number > list.todos.size()) {
        return std::unexpected(u"no todo %1"_s.arg(number));
    }
    return number - 1;
}

// The edited document, for an edit of one todo.
std::expected<Document, QString>
editTodo(const Document &document, const QJsonObject &edit, const QString &line, QDate today) {
    const QString kind = edit.value(u"kind"_s).toString();
    const QStringList kinds{u"done"_s, u"remove"_s, u"text"_s, u"subtask"_s};
    if (!kinds.contains(kind)) {
        return std::unexpected(u"no edit \"%1\""_s.arg(kind));
    }
    const std::expected<qsizetype, QString> todo = todoNamed(findTodos(document), edit);
    if (!todo) {
        return std::unexpected(todo.error());
    }
    if (kind == u"done") {
        return setDone(document, *todo, edit.value(u"done"_s).toBool(), today);
    }
    if (kind == u"remove") {
        return removeTodo(document, *todo);
    }
    if (line.isEmpty()) {
        return std::unexpected(u"%1 needs a text"_s.arg(kind));
    }
    if (kind == u"text") {
        return setText(document, *todo, line);
    }
    return addSubtask(document, *todo, line); // the last kind left: "subtask"
}

// A new todo, with the view's project, context or today: tag, as the panel's input line adds it.
std::expected<Document, QString>
addIn(const Document &document, const QString &viewName, const QString &line, QDate today) {
    if (line.isEmpty()) {
        return std::unexpected(u"add needs a text"_s);
    }
    const View view = viewNamed(viewName);
    const QString written = textIn(view, line, today);
    const bool inProject = view.kind == View::Kind::Project;
    return addTodo(document, written, inProject ? std::optional(view.project) : std::nullopt);
}

Answer applyEdit(const QJsonObject &request) {
    const std::expected<QDate, QString> today = todayOf(request);
    if (!today) {
        return std::unexpected(today.error());
    }
    const Document document = documentAt(request, u"file"_s);
    const QJsonObject edit = request.value(u"edit"_s).toObject();
    const QString line = typedLine(edit.value(u"text"_s).toString(), *today);
    const bool add = edit.value(u"kind"_s).toString() == u"add";
    const QString view = request.value(u"view"_s).toString();
    const std::expected<Document, QString> edited =
        add ? addIn(document, view, line, *today) : editTodo(document, edit, line, *today);
    if (!edited) {
        return std::unexpected(edited.error());
    }
    return QJsonObject{{u"file"_s, QString::fromUtf8(render(*edited))}};
}

QJsonObject merge(const QJsonObject &request) {
    const Document merged = merge3(documentAt(request, u"base"_s),
                                   documentAt(request, u"local"_s),
                                   documentAt(request, u"remote"_s));
    return {{u"file"_s, QString::fromUtf8(render(merged))}};
}

Answer answerTo(const QJsonObject &request) {
    const QString call = request.value(u"call"_s).toString();
    if (call == u"listView") {
        return listView(request);
    }
    if (call == u"applyEdit") {
        return applyEdit(request);
    }
    if (call == u"merge") {
        return merge(request);
    }
    return std::unexpected(u"no call \"%1\""_s.arg(call));
}

} // namespace

QByteArray answer(const QByteArray &request) {
    QJsonParseError problem;
    const QJsonDocument json = QJsonDocument::fromJson(request, &problem);
    if (!json.isObject()) {
        const QJsonObject error{{u"error"_s, u"not a JSON object: "_s + problem.errorString()}};
        return QJsonDocument(error).toJson(QJsonDocument::Compact);
    }
    const Answer answered = answerTo(json.object());
    const QJsonObject out = answered ? *answered : QJsonObject{{u"error"_s, answered.error()}};
    return QJsonDocument(out).toJson(QJsonDocument::Compact);
}

} // namespace topdo
