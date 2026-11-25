#include "folds.h"

#include <QHash>

#include <algorithm>
#include <optional>

namespace topdo {

namespace {

// The row of the folded todo that hides `todo`: its outermost folded ancestor that has a row, or
// nothing. A folded parent that isn't shown (a done one, with done todos hidden) hides nothing, so
// no todo goes without a row to stand for it.
std::optional<qsizetype> hidingRow(const TodoList &list,
                                   qsizetype todo,
                                   const Folds &folds,
                                   const QHash<qsizetype, qsizetype> &rowOf) {
    std::optional<qsizetype> found;
    for (qsizetype up = list.todos.at(todo).parent; up >= 0; up = list.todos.at(up).parent) {
        const auto at = rowOf.constFind(up);
        if (at != rowOf.cend() && folds.todos.contains(list.todos.at(up).id)) {
            found = *at;
        }
    }
    return found;
}

// The rows of one group's shown todos, with the subtasks of folded todos left out.
QList<Row> groupRows(const TodoList &list, const QList<qsizetype> &todos, const Folds &folds) {
    QList<Row> rows;
    QHash<qsizetype, qsizetype> rowOf; // the row of each todo that has one
    for (const qsizetype todo : todos) {
        const std::optional<qsizetype> hider = hidingRow(list, todo, folds, rowOf);
        if (hider) {
            ++rows[*hider].hidden;
            continue;
        }
        rowOf.insert(todo, rows.size());
        rows.append({.todo = todo, .section = list.todos.at(todo).section, .hidden = 0});
    }
    return rows;
}

} // namespace

Folds parseFolds(const QString &text) {
    Folds folds;
    for (const QString &raw : text.split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.startsWith(u'+')) {
            folds.groups.insert(line.sliced(1));
        } else if (line.startsWith(u"id:") && line.size() > 3) {
            folds.todos.insert(line.sliced(3));
        }
    }
    return folds;
}

QString renderFolds(const Folds &folds) {
    QStringList lines;
    for (const QString &group : folds.groups) {
        lines.append(u'+' + group);
    }
    for (const QString &id : folds.todos) {
        lines.append(QStringLiteral("id:") + id);
    }
    std::ranges::sort(lines);
    return lines.isEmpty() ? QString() : lines.join(u'\n') + u'\n';
}

QList<Row> foldedRows(const TodoList &list, const QList<qsizetype> &shown, const Folds &folds) {
    QList<Row> rows;
    qsizetype start = 0;
    while (start < shown.size()) {
        const qsizetype section = list.todos.at(shown.at(start)).section;
        qsizetype end = start;
        while (end < shown.size() && list.todos.at(shown.at(end)).section == section) {
            ++end;
        }
        const QList<qsizetype> group = shown.mid(start, end - start);
        if (folds.groups.contains(list.sections.at(section).title)) {
            rows.append({.todo = -1, .section = section, .hidden = static_cast<int>(group.size())});
        } else {
            rows.append(groupRows(list, group, folds));
        }
        start = end;
    }
    return rows;
}

QList<qsizetype> todosOf(const QList<Row> &rows) {
    QList<qsizetype> todos;
    for (const Row &row : rows) {
        if (row.todo >= 0) {
            todos.append(row.todo);
        }
    }
    return todos;
}

} // namespace topdo
