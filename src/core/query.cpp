#include "query.h"
#include "todoline.h"

#include <QHash>

#include <algorithm>

namespace topdo {

QList<qsizetype> milestonesOf(const TodoList &list, qsizetype section) {
    QList<qsizetype> milestones;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (todo.section == section && todo.parent < 0) {
            milestones.append(i);
        }
    }
    return milestones;
}

QList<qsizetype> subtasksOf(const TodoList &list, qsizetype todo) {
    QList<qsizetype> subtasks;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        if (list.todos.at(i).parent == todo) {
            subtasks.append(i);
        }
    }
    return subtasks;
}

namespace {

bool anyContains(const QStringList &words, QStringView part) {
    return std::ranges::any_of(
        words, [part](const QString &word) { return word.contains(part, Qt::CaseInsensitive); });
}

// Whether one word of a filter matches: +word a project, @word a context, any other word the
// title, a project or a context.
bool matchesWord(const Todo &todo, const QString &word) {
    if (word.size() > 1 && word.startsWith(u'+')) {
        return anyContains(todo.projects, QStringView(word).sliced(1));
    }
    if (word.size() > 1 && word.startsWith(u'@')) {
        return anyContains(todo.contexts, QStringView(word).sliced(1));
    }
    return todo.title.contains(word, Qt::CaseInsensitive) || anyContains(todo.projects, word) ||
           anyContains(todo.contexts, word);
}

// Whether every word of the filter matches.
bool matches(const Todo &todo, const QString &filter) {
    const QStringList words = wordsOf(filter);
    return std::ranges::all_of(words,
                               [&todo](const QString &word) { return matchesWord(todo, word); });
}

bool isShown(const Todo &todo, const QString &filter, bool showDone) {
    return filter.isEmpty() ? (showDone || !todo.done) : matches(todo, filter);
}

// Appends a todo and then its subtasks, depth first, keeping those that are shown.
void appendTree(const TodoList &list,
                qsizetype todo,
                const QString &filter,
                bool showDone,
                QList<qsizetype> &shown) {
    if (isShown(list.todos.at(todo), filter, showDone)) {
        shown.append(todo);
    }
    for (const qsizetype subtask : subtasksOf(list, todo)) {
        appendTree(list, subtask, filter, showDone, shown);
    }
}

// The shown todos with the same parent as `todo`, in the same group, in their order.
QList<qsizetype> shownSiblings(const TodoList &list, const QList<qsizetype> &rows, qsizetype todo) {
    const Todo &item = list.todos.at(todo);
    QList<qsizetype> siblings;
    for (const qsizetype row : rows) {
        const Todo &other = list.todos.at(row);
        if (other.parent == item.parent && other.section == item.section) {
            siblings.append(row);
        }
    }
    return siblings;
}

} // namespace

QList<qsizetype> filterTodos(const TodoList &list, const QString &filter, bool showDone) {
    QList<qsizetype> shown;
    for (qsizetype section = 0; section < list.sections.size(); ++section) {
        for (const qsizetype top : milestonesOf(list, section)) {
            appendTree(list, top, filter, showDone, shown);
        }
    }
    return shown;
}

QStringList shownTags(const TodoList &list, qsizetype todo) {
    const Todo &item = list.todos.at(todo);
    const QString group = list.sections.at(item.section).title;
    QStringList tags;
    for (const QString &context : item.contexts) {
        tags.append(u'@' + context);
    }
    for (const QString &project : item.projects) {
        if (project != group) {
            tags.append(u'+' + project);
        }
    }
    return tags;
}

QList<qsizetype> plannedTodos(const TodoList &list, QDate day) {
    QList<qsizetype> planned;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        if (list.todos.at(i).planned == day) {
            planned.append(i);
        }
    }
    const auto before = [&list](qsizetype a, qsizetype b) {
        const Todo &left = list.todos.at(a);
        const Todo &right = list.todos.at(b);
        if (left.done != right.done) {
            return !left.done;
        }
        if (left.planOrder.has_value() != right.planOrder.has_value()) {
            return left.planOrder.has_value();
        }
        if (left.planOrder && right.planOrder) {
            return *left.planOrder < *right.planOrder;
        }
        return false;
    };
    std::ranges::stable_sort(planned, before);
    return planned;
}

std::optional<qsizetype> nextTodo(const TodoList &list, QDate today) {
    for (const qsizetype planned : plannedTodos(list, today)) {
        if (isActionable(list.todos.at(planned), today)) {
            return planned;
        }
    }
    std::optional<qsizetype> earliestDue;
    std::optional<qsizetype> firstOpen;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (!isActionable(todo, today)) {
            continue;
        }
        if (!firstOpen) {
            firstOpen = i;
        }
        const bool dueByToday = todo.due && *todo.due <= today;
        const bool earlier = !earliestDue || todo.due < list.todos.at(*earliestDue).due;
        if (dueByToday && earlier) {
            earliestDue = i;
        }
    }
    return earliestDue ? earliestDue : firstOpen;
}

int depthOf(const TodoList &list, qsizetype todo) {
    int depth = 0;
    for (qsizetype parent = list.todos.at(todo).parent; parent >= 0;
         parent = list.todos.at(parent).parent) {
        ++depth;
    }
    return depth;
}

QList<qsizetype> dayTodos(const TodoList &list, QDate day) {
    QList<qsizetype> due;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (todo.planned != day && !todo.done && todo.due == day) {
            due.append(i);
        }
    }
    return plannedTodos(list, day) + due;
}

std::optional<Place>
nudgedPlace(const TodoList &list, const QList<qsizetype> &rows, qsizetype todo, Nudge nudge) {
    const Todo &item = list.todos.at(todo);
    const QList<qsizetype> siblings = shownSiblings(list, rows, todo);
    const qsizetype at = siblings.indexOf(todo);
    switch (nudge) {
    case Nudge::Up:
        if (at == 0) {
            return std::nullopt;
        }
        return Place{
            .parent = item.parent,
            .section = item.section,
            .before = siblings.at(at - 1),
            .after = std::nullopt,
        };
    case Nudge::Down:
        if (at + 1 == siblings.size()) {
            return std::nullopt;
        }
        return Place{
            .parent = item.parent,
            .section = item.section,
            .before = std::nullopt,
            .after = siblings.at(at + 1),
        };
    case Nudge::In:
        if (at == 0) {
            return std::nullopt;
        }
        return Place{
            .parent = siblings.at(at - 1),
            .section = item.section,
            .before = std::nullopt,
            .after = std::nullopt,
        };
    case Nudge::Out: {
        if (item.parent < 0) {
            return std::nullopt;
        }
        const Todo &parent = list.todos.at(item.parent);
        return Place{
            .parent = parent.parent,
            .section = parent.section,
            .before = std::nullopt,
            .after = item.parent,
        };
    }
    }
    return std::nullopt;
}

namespace {

// Whether `member` is `root` or lies in its subtree.
bool isInside(const TodoList &list, qsizetype member, qsizetype root) {
    for (qsizetype at = member; at >= 0; at = list.todos.at(at).parent) {
        if (at == root) {
            return true;
        }
    }
    return false;
}

// The todo itself, or its ancestor at `depth`.
qsizetype ancestorAt(const TodoList &list, qsizetype todo, int depth) {
    qsizetype at = todo;
    for (int level = depthOf(list, todo); level > depth; --level) {
        at = list.todos.at(at).parent;
    }
    return at;
}

// The place of a todo dropped at `depth` between `above` and `under`, two neighbouring rows of
// one group (or none at its start or end).
Place placeBetween(const TodoList &list,
                   std::optional<qsizetype> above,
                   std::optional<qsizetype> under,
                   qsizetype section,
                   int depth) {
    Place place{.parent = -1, .section = section, .before = std::nullopt, .after = std::nullopt};
    if (depth > 0 && above) { // a level below the top needs a row above, to hang from
        place.parent = ancestorAt(list, *above, depth - 1);
    }
    if (under && depthOf(list, *under) == depth) {
        place.before = under;
    } else if (above && depthOf(list, *above) >= depth) {
        place.after = ancestorAt(list, *above, depth);
    }
    return place;
}

} // namespace

std::optional<Drop> dropPlace(const TodoList &list,
                              const QList<qsizetype> &rows,
                              qsizetype todo,
                              qsizetype row,
                              bool below,
                              int depth) {
    const qsizetype hovered = rows.at(row);
    if (isInside(list, hovered, todo)) {
        return std::nullopt;
    }
    QList<qsizetype> rest; // the rows without the dragged subtree
    for (const qsizetype shown : rows) {
        if (!isInside(list, shown, todo)) {
            rest.append(shown);
        }
    }
    const qsizetype section = list.todos.at(hovered).section;
    const qsizetype gap = rest.indexOf(hovered) + (below ? 1 : 0);
    const auto inGroup = [&list, &rest, section](qsizetype at) -> std::optional<qsizetype> {
        const bool there =
            at >= 0 && at < rest.size() && list.todos.at(rest.at(at)).section == section;
        return there ? std::optional(rest.at(at)) : std::nullopt;
    };
    const std::optional<qsizetype> above = inGroup(gap - 1);
    const std::optional<qsizetype> under = inGroup(gap);
    const int deepest = above ? depthOf(list, *above) + 1 : 0;
    const int shallowest = under ? std::min(depthOf(list, *under), deepest) : 0;
    const int level = std::clamp(depth, shallowest, deepest);
    return Drop{.place = placeBetween(list, above, under, section, level), .depth = level};
}

QList<int> doneCounts(const TodoList &list, QDate today, int weeks) {
    QHash<QDate, int> perDay;
    for (const Todo &todo : list.todos) {
        if (todo.done && todo.completed) {
            ++perDay[*todo.completed];
        }
    }
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    const qsizetype days = qsizetype{7} * weeks;
    const QDate first = monday.addDays(qint64{7} - days);
    QList<int> counts;
    for (QDate day = first; counts.size() < days; day = day.addDays(1)) {
        counts.append(day > today ? -1 : perDay.value(day, 0));
    }
    return counts;
}

QStringList listLines(const Document &document, bool all) {
    const TodoList list = findTodos(document);
    const auto width = static_cast<int>(QString::number(list.todos.size()).size());
    QStringList lines;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (all || !todo.done) {
            const QString number = QString::number(i + 1).rightJustified(width);
            lines.append(number + u"  " + document.lines.at(todo.line));
        }
    }
    return lines;
}

QStringList listTodayLines(const Document &document, QDate day, bool all) {
    const TodoList list = findTodos(document);
    const auto width = static_cast<int>(QString::number(list.todos.size()).size());
    QStringList lines;
    for (const qsizetype index : plannedTodos(list, day)) {
        const Todo &todo = list.todos.at(index);
        if (all || !todo.done) {
            const QString number = QString::number(index + 1).rightJustified(width);
            lines.append(number + u"  " + document.lines.at(todo.line));
        }
    }
    return lines;
}

} // namespace topdo
