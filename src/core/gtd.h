#pragma once

#include "todos.h"

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

namespace topdo {

// The lists of GTD (Getting Things Done) over a todo list; see docs/design/gtd.md. A project is a
// section other than section 0, the todos without a project. Every list holds indexes into
// list.todos, in file order unless it says otherwise. Later todos (isLater()) are in none of them.

// The inbox: open top-level todos with no +project and no @context.
QList<qsizetype> inboxTodos(const TodoList &list, QDate today);

// The open @waiting todos: those past their follow-up date (on or before `today`) first.
QList<qsizetype> waitingTodos(const TodoList &list, QDate today);

// The open @someday todos.
QList<qsizetype> somedayTodos(const TodoList &list, QDate today);

// A project's next action: the current milestone (its first actionable top-level todo), or, if
// that has open subtasks, the first actionable one of them, the same way down. Nothing if there
// is no actionable milestone, or the current one's open subtasks all wait.
std::optional<qsizetype> nextActionOf(const TodoList &list, qsizetype section, QDate today);

// A project's open later todo (isLater()) that starts first, or nothing: what its card names
// when it has no next action yet.
std::optional<qsizetype> firstLaterOf(const TodoList &list, qsizetype section, QDate today);

// Every next action: each project's, in project order, then those of the actionable top-level
// todos without a project that have a context, found the same way down their subtasks.
QList<qsizetype> nextActions(const TodoList &list, QDate today);

// Whether a project has open todos that aren't later, and all of them are @someday.
bool isSomedayProject(const TodoList &list, qsizetype section, QDate today);

// Whether a project has open todos that aren't later, isn't a someday project, and has no next
// action.
bool isStalled(const TodoList &list, qsizetype section, QDate today);

// Which todos a todo list of the panel shows; see "The open column" in docs/design/gtd.md.
struct View {
    enum class Kind {
        All,     // the todo column: every group
        Today,   // today's plan: planned for today, flat, in plan order (open then done)
        Project, // one project: the todos of `project`
        Inbox,
        Next,
        Waiting,
        Someday,
    };
    Kind kind = Kind::All;
    QString project; // for Kind::Project, without the "+"

    friend bool operator==(const View &, const View &) = default;
};

// Whether a view lists todos as a tree (All, Project), where todos can be moved and folded, or as
// a flat list.
bool isTree(const View &view);

// What the todo column shows besides open todos, while no filter is typed.
struct Shown {
    bool done = false;        // done todos of the last RecentDoneDays days
    bool earlierDone = false; // with `done`, the earlier done todos too
    bool later = false;       // todos whose start date is still to come
};

// How many days, today included, a done todo counts as recent (docs/design/widget.md, "Todo").
constexpr int RecentDoneDays = 14;

// Whether a done todo was done before the last RecentDoneDays days, or has no completion date.
bool isEarlierDone(const Todo &todo, QDate today);

// The todos a view lists for a filter (as filterTodos() matches it): All and Project as
// filterTodos() orders them, with only the todos `shown` asks for unless a filter is typed; the
// GTD lists as their functions above do, open todos only.
QList<qsizetype> viewTodos(
    const TodoList &list, const View &view, const QString &filter, const Shown &shown, QDate today);

// How many later todos a view keeps folded away: those of every group in All, of the project in
// Project, none in a GTD list.
int laterCount(const TodoList &list, const View &view, QDate today);

// How many earlier done todos (isEarlierDone()) a view keeps folded away, as laterCount() counts.
int earlierDoneCount(const TodoList &list, const View &view, QDate today);

// The heading a todo is grouped under in a view: its group (project) in All, Project, Waiting and
// Someday, its first context in Next, none in the inbox. Empty for no heading.
QString viewGroup(const TodoList &list, qsizetype todo, const View &view);

// How far a project has come: its done todos out of all, at any depth, and the latest completion
// date among them.
struct Progress {
    int done = 0;
    int total = 0;
    std::optional<QDate> lastDone;

    friend bool operator==(const Progress &, const Progress &) = default;
};
Progress progressOf(const TodoList &list, qsizetype section);

// How many of a project's todos were done in each of the last `weeks` weeks, Monday to Sunday,
// the oldest first and this week last. A done todo counts on its completion date.
QList<int> doneWeeksOf(const TodoList &list, qsizetype section, QDate today, int weeks);

} // namespace topdo
