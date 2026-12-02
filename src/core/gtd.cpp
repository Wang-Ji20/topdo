#include "gtd.h"
#include "query.h"

#include <algorithm>
#include <functional>

namespace topdo {

namespace {

// An open todo of the section that isn't later: one the GTD lists see (format.md, rule 21).
bool isPresentIn(const Todo &todo, qsizetype section, QDate today) {
    return !todo.done && todo.section == section && !isLater(todo, today);
}

// The next action at or under an actionable todo: itself if it has no open subtasks, otherwise
// the next action of its first actionable subtask.
std::optional<qsizetype> actionUnder(const TodoList &list, qsizetype todo, QDate today) {
    const QList<qsizetype> subtasks = subtasksOf(list, todo);
    const auto isOpen = [&list](qsizetype each) { return !list.todos.at(each).done; };
    if (std::ranges::none_of(subtasks, isOpen)) {
        return todo;
    }
    const auto isAction = [&list, today](qsizetype each) {
        return isActionable(list.todos.at(each), today);
    };
    const auto first = std::ranges::find_if(subtasks, isAction);
    if (first == subtasks.end()) {
        return std::nullopt; // what is left waits, or is later
    }
    return actionUnder(list, *first, today);
}

} // namespace

QList<qsizetype> inboxTodos(const TodoList &list, QDate today) {
    QList<qsizetype> inbox;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        const bool bare = todo.projects.isEmpty() && todo.contexts.isEmpty();
        if (!todo.done && todo.parent < 0 && bare && !isLater(todo, today)) {
            inbox.append(i);
        }
    }
    return inbox;
}

QList<qsizetype> waitingTodos(const TodoList &list, QDate today) {
    QList<qsizetype> waiting;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (!todo.done && isWaiting(todo) && !isLater(todo, today)) {
            waiting.append(i);
        }
    }
    const auto isPast = [&list, today](qsizetype each) {
        const std::optional<QDate> followUp = list.todos.at(each).followUp;
        return followUp && *followUp <= today;
    };
    std::ranges::stable_partition(waiting, isPast);
    return waiting;
}

QList<qsizetype> somedayTodos(const TodoList &list, QDate today) {
    QList<qsizetype> someday;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &todo = list.todos.at(i);
        if (!todo.done && isSomeday(todo) && !isLater(todo, today)) {
            someday.append(i);
        }
    }
    return someday;
}

std::optional<qsizetype> nextActionOf(const TodoList &list, qsizetype section, QDate today) {
    const QList<qsizetype> milestones = milestonesOf(list, section);
    const auto isAction = [&list, today](qsizetype each) {
        return isActionable(list.todos.at(each), today);
    };
    const auto current = std::ranges::find_if(milestones, isAction);
    if (current == milestones.end()) {
        return std::nullopt;
    }
    return actionUnder(list, *current, today);
}

std::optional<qsizetype> firstLaterOf(const TodoList &list, qsizetype section, QDate today) {
    std::optional<qsizetype> first;
    for (qsizetype todo = 0; todo < list.todos.size(); ++todo) {
        const Todo &item = list.todos.at(todo);
        if (item.section != section || item.done || !isLater(item, today)) {
            continue;
        }
        if (!first || item.start < list.todos.at(*first).start) {
            first = todo;
        }
    }
    return first;
}

QList<qsizetype> nextActions(const TodoList &list, QDate today) {
    QList<qsizetype> actions;
    for (qsizetype section = 1; section < list.sections.size(); ++section) {
        const std::optional<qsizetype> action = nextActionOf(list, section, today);
        if (action) {
            actions.append(*action);
        }
    }
    for (const qsizetype milestone : milestonesOf(list, 0)) {
        const Todo &todo = list.todos.at(milestone);
        if (!isActionable(todo, today) || todo.contexts.isEmpty()) {
            continue;
        }
        const std::optional<qsizetype> action = actionUnder(list, milestone, today);
        if (action) {
            actions.append(*action);
        }
    }
    return actions;
}

bool isSomedayProject(const TodoList &list, qsizetype section, QDate today) {
    const auto isPresent = [section, today](const Todo &todo) {
        return isPresentIn(todo, section, today);
    };
    const auto isPresentNotSomeday = [section, today](const Todo &todo) {
        return isPresentIn(todo, section, today) && !isSomeday(todo);
    };
    return std::ranges::any_of(list.todos, isPresent) &&
           std::ranges::none_of(list.todos, isPresentNotSomeday);
}

bool isStalled(const TodoList &list, qsizetype section, QDate today) {
    const auto isPresent = [section, today](const Todo &todo) {
        return isPresentIn(todo, section, today);
    };
    return std::ranges::any_of(list.todos, isPresent) && !isSomedayProject(list, section, today) &&
           !nextActionOf(list, section, today);
}

bool isTree(const View &view) {
    return view.kind == View::Kind::All || view.kind == View::Kind::Project;
}

namespace {

bool isInProject(const TodoList &list, qsizetype todo, const QString &project) {
    return list.sections.at(list.todos.at(todo).section).title == project;
}

// How many todos for which `folded` holds a view keeps folded away: those of every group in All,
// of the project in Project, none in a GTD list or today's plan.
int foldedCount(const TodoList &list,
                const View &view,
                const std::function<bool(const Todo &)> &folded) {
    int count = 0;
    for (qsizetype todo = 0; todo < list.todos.size(); ++todo) {
        if (!folded(list.todos.at(todo))) {
            continue;
        }
        switch (view.kind) {
        case View::Kind::All:
            ++count;
            break;
        case View::Kind::Project:
            count += isInProject(list, todo, view.project) ? 1 : 0;
            break;
        case View::Kind::Today:
        case View::Kind::Inbox:
        case View::Kind::Next:
        case View::Kind::Waiting:
        case View::Kind::Someday:
            break;
        }
    }
    return count;
}

} // namespace

bool isEarlierDone(const Todo &todo, QDate today) {
    return todo.done && (!todo.completed || *todo.completed <= today.addDays(-RecentDoneDays));
}

QList<qsizetype> viewTodos(const TodoList &list,
                           const View &view,
                           const QString &filter,
                           const Shown &shown,
                           QDate today) {
    QList<qsizetype> matching = filterTodos(list, filter, shown.done);
    if (filter.isEmpty()) {
        matching.removeIf([&list, &shown, today](qsizetype todo) {
            const Todo &item = list.todos.at(todo);
            return (!shown.later && isLater(item, today)) ||
                   (!shown.earlierDone && isEarlierDone(item, today));
        });
    }
    QList<qsizetype> listed;
    switch (view.kind) {
    case View::Kind::All:
        return matching;
    case View::Kind::Today:
        listed = plannedTodos(list, today);
        if (!filter.isEmpty()) {
            const QList<qsizetype> matched = filterTodos(list, filter, true);
            listed.removeIf([&matched](qsizetype todo) { return !matched.contains(todo); });
        }
        return listed;
    case View::Kind::Project:
        for (const qsizetype todo : matching) {
            if (isInProject(list, todo, view.project)) {
                listed.append(todo);
            }
        }
        return listed;
    case View::Kind::Inbox:
        listed = inboxTodos(list, today);
        break;
    case View::Kind::Next:
        listed = nextActions(list, today);
        break;
    case View::Kind::Waiting:
        listed = waitingTodos(list, today);
        break;
    case View::Kind::Someday:
        listed = somedayTodos(list, today);
        break;
    }
    const auto isMatching = [&matching](qsizetype todo) { return !matching.contains(todo); };
    listed.removeIf(isMatching);
    return listed;
}

int laterCount(const TodoList &list, const View &view, QDate today) {
    return foldedCount(list, view, [today](const Todo &todo) { return isLater(todo, today); });
}

int earlierDoneCount(const TodoList &list, const View &view, QDate today) {
    return foldedCount(
        list, view, [today](const Todo &todo) { return isEarlierDone(todo, today); });
}

QString viewGroup(const TodoList &list, qsizetype todo, const View &view) {
    const Todo &item = list.todos.at(todo);
    switch (view.kind) {
    case View::Kind::All:
    case View::Kind::Project:
    case View::Kind::Waiting:
    case View::Kind::Someday:
        return list.sections.at(item.section).title;
    case View::Kind::Next:
        return item.contexts.isEmpty() ? QString() : u'@' + item.contexts.first();
    case View::Kind::Today:
    case View::Kind::Inbox:
        return {};
    }
    return {};
}

Progress progressOf(const TodoList &list, qsizetype section) {
    Progress progress;
    for (const Todo &todo : list.todos) {
        if (todo.section != section) {
            continue;
        }
        ++progress.total;
        if (!todo.done) {
            continue;
        }
        ++progress.done;
        if (todo.completed && (!progress.lastDone || *todo.completed > *progress.lastDone)) {
            progress.lastDone = todo.completed;
        }
    }
    return progress;
}

QList<int> doneWeeksOf(const TodoList &list, qsizetype section, QDate today, int weeks) {
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    const QDate first = monday.addDays(qint64{-7} * (weeks - 1));
    QList<int> counts(weeks, 0);
    for (const Todo &todo : list.todos) {
        if (todo.section != section || !todo.done || !todo.completed) {
            continue;
        }
        const qint64 week = first.daysTo(*todo.completed) / 7;
        if (*todo.completed >= first && *todo.completed <= today && week < weeks) {
            ++counts[week];
        }
    }
    return counts;
}

} // namespace topdo
