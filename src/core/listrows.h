#pragma once

#include "folds.h"
#include "gtd.h"
#include "todos.h"

#include <QDate>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

// What the todo column shows, shared by the panel's TodoModel and the web page's bridge
// (docs/design/web.md), so both show a list alike.

// The view a name stands for: "today", "inbox", "next", "waiting", "someday", "+Project", and any
// other name, "" included, for All.
View viewNamed(const QString &name);

// The text a todo added in a view is written as: with the view's context or today: tag. A project
// view adds its project through addTodo().
QString textIn(const View &view, const QString &text, QDate today);

// A repeat as the panel shows it beside the title: "+2w" as "2w"; the "+" is the file's detail.
QString repeatText(const Repeat &repeat);

// One row of the todo column: a todo, or the line that stands for a folded group's todos.
struct RowShown {
    int number = 0;         // the todo's number, from 1; 0 for a group's line
    bool groupLine = false; // whether the row is a folded group's line
    QString title;          // Todo::title
    QString text;           // Todo::text
    QString editText;       // its text without the tags an edit keeps: editableText()
    QString priority;       // an open todo's priority letter, or empty
    bool done = false;
    int depth = 0;   // its level in a tree view; 0 in a flat one
    QString section; // the heading it is grouped under: viewGroup()
    std::optional<QDate> due;
    QStringList tags;           // the words shown beside the title, with "@" and "+"
    bool planned = false;       // whether it is planned for today
    bool foldable = false;      // whether it is a todo with subtasks in a tree view
    bool folded = false;        // whether it is a folded todo or a folded group's line
    int hidden = 0;             // how many todos a folded todo or group line stands for
    QString project;            // its group's project (format.md, rule 10), or empty
    std::optional<QDate> start; // its start date while it is later (format.md, rule 21)
    QString repeat;             // its rec: repeat as repeatText() shows it, or empty

    friend bool operator==(const RowShown &, const RowShown &) = default;
};

// What a row shows in a view. `folds` are the folds that apply: none while a filter is typed.
RowShown
rowShown(const TodoList &list, const Row &row, const View &view, const Folds &folds, QDate today);

} // namespace topdo
