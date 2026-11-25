#pragma once

#include "todos.h"

#include <QList>
#include <QSet>
#include <QString>

namespace topdo {

// What the todo column folds; see docs/design/widget.md, "Folding". A fold is how the list is
// looked at, not part of it, so it lives in a state file of its own, never in todo.txt.
struct Folds {
    QSet<QString> groups; // folded groups, by project; "" is the group without a project
    QSet<QString> todos;  // todos whose subtasks are folded, by id: a todo with subtasks has one

    friend bool operator==(const Folds &, const Folds &) = default;
};

// The folds file: one fold per line, "+Project" for a group ("+" alone for the group without a
// project) and "id:1" for a todo. Other lines are skipped.
Folds parseFolds(const QString &text);

// The folds file's text, sorted, a fold per line, with a final newline.
QString renderFolds(const Folds &folds);

// A row of the todo column: a todo, or the line that stands for a folded group's todos.
struct Row {
    qsizetype todo = -1;   // an index into TodoList::todos, or -1 for a folded group's line
    qsizetype section = 0; // its group, an index into TodoList::sections
    int hidden = 0;        // the shown todos that a folded todo or group line stands for

    friend bool operator==(const Row &, const Row &) = default;
};

// The rows for `shown`, todos as filterTodos() lists them, with the folds applied: a folded todo's
// subtasks leave, with their subtasks, and a folded group's todos give way to one line.
QList<Row> foldedRows(const TodoList &list, const QList<qsizetype> &shown, const Folds &folds);

// The todos of rows, without the lines of folded groups.
QList<qsizetype> todosOf(const QList<Row> &rows);

} // namespace topdo
