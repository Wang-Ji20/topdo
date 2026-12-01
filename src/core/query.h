#pragma once

#include "edits.h"
#include "todos.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

// What the panel and the badge show of a todo list; see docs/design/widget.md.

// The todos the panel lists, as indexes into list.todos: by group, each todo right before its
// subtasks, todos at the same level in file order (format.md, rule 10). With a filter, the todos
// whose title, projects or contexts contain it (ignoring case), done or not; without one, the open
// todos, and the done ones too if showDone is set.
QList<qsizetype> filterTodos(const TodoList &list, const QString &filter, bool showDone);

// The tags the panel shows beside a todo's title: its @contexts, then its +projects other than
// its group's.
QStringList shownTags(const TodoList &list, qsizetype todo);

// The todo the badge shows: the first open actionable todo planned for today (in plan order),
// otherwise the actionable todo (isActionable()) with the earliest due date on or before today
// (late ones first), otherwise the first actionable todo. Nothing if there is none.
std::optional<qsizetype> nextTodo(const TodoList &list, QDate today);

// How deep a todo is nested: 0 for a top-level todo, 1 for its subtasks, and so on.
int depthOf(const TodoList &list, qsizetype todo);

// The todos planned for `day` (format.md, rule 8): open ones first, then done ones; within each,
// numbered .N tags in ascending order first, then unnumbered ones, ties broken by file order.
QList<qsizetype> plannedTodos(const TodoList &list, QDate day);

// The todos of a day, as the today column lists them under the events: those planned for `day`
// (plannedTodos()), then the open ones due that day and not planned (in file order).
QList<qsizetype> dayTodos(const TodoList &list, QDate day);

// How many todos were done on each day of the last `weeks` weeks, for the done dots of the today
// column (docs/design/project-today.md): week by week from the Monday `weeks - 1` weeks before
// today's, Monday to Sunday, -1 for the days after today. A done todo counts on its completion
// date; one without a valid date doesn't count.
QList<int> doneCounts(const TodoList &list, QDate today, int weeks);

// The top-level todos of a section, in file order: the milestones of a project. See
// docs/design/project-today.md.
QList<qsizetype> milestonesOf(const TodoList &list, qsizetype section);

// The direct subtasks of a todo, in file order: the steps of a milestone.
QList<qsizetype> subtasksOf(const TodoList &list, qsizetype todo);

// The keys that move a todo in the panel; see docs/design/widget.md, "Moving todos".
enum class Nudge {
    Up,   // before its previous sibling
    Down, // after its next sibling
    In,   // the last subtask of its previous sibling
    Out,  // the sibling right after its parent
};

// Where a nudge moves a shown todo. Siblings are the todos of `rows` (as filterTodos() gives them)
// with the same parent in the same group. Nothing if the todo has nowhere to go that way.
std::optional<Place>
nudgedPlace(const TodoList &list, const QList<qsizetype> &rows, qsizetype todo, Nudge nudge);

// A drop of a dragged todo: where it goes, and the level the panel draws the drop line at.
struct Drop {
    Place place;
    int depth = 0;
};

// Where a todo dragged over shown row `row` lands: in the gap above that row, or below it with
// `below`, at `depth` kept between the level of the row under the gap and one deeper than the row
// above it. It joins the group of row `row`. Rows of the dragged todo's own subtree don't count;
// over one of them, nothing. See docs/design/widget.md, "Moving todos".
std::optional<Drop> dropPlace(const TodoList &list,
                              const QList<qsizetype> &rows,
                              qsizetype todo,
                              qsizetype row,
                              bool below,
                              int depth);

// The lines of `topdo list` (docs/design/cli.md): "<number>  <line as written>" for each open
// todo, or each todo with `all`, the numbers right-aligned to the widest.
QStringList listLines(const Document &document, bool all);

// The lines of `topdo list --today`: the todos planned for `day` in plan order, open ones or all
// with `all`, keeping their file-order numbers right-aligned to the widest todo number.
QStringList listTodayLines(const Document &document, QDate day, bool all);

} // namespace topdo
