#pragma once

#include "document.h"
#include "recurring.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

// A group of the panel: the todos whose first project is `title`. Section 0 holds the todos
// without a project; its title is empty, and it always exists, even when it holds no todos.
struct Section {
    QString title; // the project without its "+"

    friend bool operator==(const Section &, const Section &) = default;
};

// A todo line; see docs/design/format.md, rules 1 to 11.
struct Todo {
    qsizetype line = 0;    // index in Document::lines
    qsizetype parent = -1; // index in TodoList::todos; -1 for a top-level todo
    qsizetype section = 0; // index in TodoList::sections
    bool done = false;
    QString priority; // its priority letter, from "(A) " (rule 3) or a pri: tag (rule 7); or empty
    QString text;     // everything after the priority and the dates, as written
    QString title;    // the text without the due:, id:, p:, pri:, today:, wait:, t: and rec: tags,
                      // projects and contexts
    QStringList projects; // the +project words, without the "+", in text order
    QStringList contexts; // the @context words, without the "@", in text order
    QString id;           // the value of its id: tag, or empty
    std::optional<QDate> due;
    std::optional<QDate> planned;   // the date of its today: tag, the day it is planned for
    std::optional<int> planOrder;   // optional .N order (1..999) of its today: tag
    std::optional<QDate> followUp;  // the date of its wait: tag, to follow up a @waiting todo
    std::optional<QDate> start;     // the date of its t: tag, the day it stops being later
    std::optional<Repeat> repeat;   // its rec: tag
    std::optional<QDate> completed; // a done todo's completion date, if it has a valid one

    friend bool operator==(const Todo &, const Todo &) = default;
};

struct TodoList {
    QList<Section> sections;
    QList<Todo> todos;

    friend bool operator==(const TodoList &, const TodoList &) = default;
};

// The contexts of the GTD lists (format.md, rules 18 and 19), without the "@".
inline constexpr QLatin1StringView WaitingContext("waiting");
inline constexpr QLatin1StringView SomedayContext("someday");

// Whether the todo waits on someone else (@waiting) or may be done some day (@someday).
bool isWaiting(const Todo &todo);
bool isSomeday(const Todo &todo);

// Whether an open todo is later: its start date (t:) comes after today; format.md, rule 21.
bool isLater(const Todo &todo, QDate today);

// Whether an open todo is one to act on: neither @waiting, @someday nor later. Only these count in
// the badge and can be the next todo.
bool isActionable(const Todo &todo, QDate today);

// Finds the todos of a document, their subtasks and their projects.
TodoList findTodos(const Document &document);

} // namespace topdo
