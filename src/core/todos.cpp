#include "todos.h"
#include "todoline.h"

#include <QHash>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

// A todo's priority letter: "(A) " of an open todo (rule 3), or the pri: tag a done one keeps
// (rule 7), "A" to "Z". Empty for none.
QString priorityOf(const TodoLine &line) {
    if (line.priority) {
        return {*line.priority};
    }
    const std::optional<QString> kept = tagValue(line.text, u"pri"_s);
    if (kept && kept->size() == 1 && kept->at(0) >= u'A' && kept->at(0) <= u'Z') {
        return *kept;
    }
    return {};
}

// The first valid "key:YYYY-MM-DD" tag: due: (rule 5), today: (rule 8), wait: (rule 20) or t:
// (rule 21).
std::optional<QDate> firstDate(const QString &text, QLatin1StringView key) {
    for (const QString &word : wordsOf(text)) {
        const std::optional<QDate> date = tagDate(word, key);
        if (date) {
            return date;
        }
    }
    return std::nullopt;
}

// The first valid "today:YYYY-MM-DD[.N]" tag; rule 8.
std::optional<PlanTag> firstPlan(const QString &text) {
    for (const QString &word : wordsOf(text)) {
        const std::optional<PlanTag> plan = parsePlanTag(word);
        if (plan) {
            return plan;
        }
    }
    return std::nullopt;
}

// Whether a word is one of the tags that the title leaves out; rule 9.
bool isTitleTag(const QString &word) {
    if (isRepeatTag(word) || parsePlanTag(word).has_value()) {
        return true;
    }
    for (const QLatin1StringView key : {"id:"_L1, "p:"_L1, "pri:"_L1}) {
        if (word.startsWith(key) && word.size() > key.size()) {
            return true;
        }
    }
    return std::ranges::any_of(
        std::array{"due:"_L1, "wait:"_L1, "t:"_L1},
        [&word](QLatin1StringView key) { return tagDate(word, key).has_value(); });
}

// A +project or @context word: the marker and at least one character.
bool isMarked(const QString &word, QChar marker) { return word.size() > 1 && word.at(0) == marker; }

bool isHiddenWord(const QString &word) {
    return isTitleTag(word) || isMarked(word, u'+') || isMarked(word, u'@');
}

// The words with the marker, without it.
QStringList markedWords(const QString &text, QChar marker) {
    QStringList found;
    for (const QString &word : wordsOf(text)) {
        if (isMarked(word, marker)) {
            found.append(word.sliced(1));
        }
    }
    return found;
}

std::optional<QDate> completionDate(const TodoLine &parts) {
    if (!parts.completed) {
        return std::nullopt;
    }
    const QDate date = QDate::fromString(*parts.completed, Qt::ISODate);
    return date.isValid() ? std::optional(date) : std::nullopt;
}

qsizetype sectionOf(QList<Section> &sections, const QStringList &projects) {
    if (projects.isEmpty()) {
        return 0;
    }
    for (qsizetype i = 1; i < sections.size(); ++i) {
        if (sections.at(i).title == projects.first()) {
            return i;
        }
    }
    sections.append({.title = projects.first()});
    return sections.size() - 1;
}

qsizetype topLevelOf(const QList<Todo> &todos, qsizetype todo) {
    while (todos.at(todo).parent >= 0) {
        todo = todos.at(todo).parent;
    }
    return todo;
}

// Rule 10: a top-level todo's group is its first project; a subtask's is its top-level todo's.
void groupTodos(TodoList &list) {
    for (Todo &todo : list.todos) {
        if (todo.parent < 0) {
            todo.section = sectionOf(list.sections, todo.projects);
        }
    }
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const qsizetype top = topLevelOf(list.todos, i);
        list.todos[i].section = list.todos.at(top).section;
    }
}

// Whether following parents from `todo` comes back to it; rule 6.
bool onCircle(const QList<qsizetype> &parents, qsizetype todo) {
    qsizetype at = parents.at(todo);
    for (qsizetype steps = 0; at >= 0 && steps < parents.size(); ++steps) {
        if (at == todo) {
            return true;
        }
        at = parents.at(at);
    }
    return false;
}

// Links each todo to the first todo whose id its p: tag names.
void linkSubtasks(QList<Todo> &todos, const QStringList &parentIds) {
    QHash<QString, qsizetype> byId;
    for (qsizetype i = 0; i < todos.size(); ++i) {
        if (!todos.at(i).id.isEmpty() && !byId.contains(todos.at(i).id)) {
            byId.insert(todos.at(i).id, i);
        }
    }
    QList<qsizetype> parents(todos.size(), -1);
    for (qsizetype i = 0; i < todos.size(); ++i) {
        parents[i] = parentIds.at(i).isEmpty() ? -1 : byId.value(parentIds.at(i), -1);
    }
    for (qsizetype i = 0; i < todos.size(); ++i) {
        todos[i].parent = onCircle(parents, i) ? -1 : parents.at(i);
    }
}

} // namespace

bool isWaiting(const Todo &todo) { return todo.contexts.contains(WaitingContext); }

bool isSomeday(const Todo &todo) { return todo.contexts.contains(SomedayContext); }

bool isLater(const Todo &todo, QDate today) {
    return !todo.done && todo.start && *todo.start > today;
}

bool isActionable(const Todo &todo, QDate today) {
    return !todo.done && !isWaiting(todo) && !isSomeday(todo) && !isLater(todo, today);
}

TodoList findTodos(const Document &document) {
    TodoList list{.sections = {Section{}}, .todos = {}};
    QStringList parentIds;
    for (qsizetype i = 0; i < document.lines.size(); ++i) {
        const QString &line = document.lines.at(i);
        if (isBlank(line)) {
            continue;
        }
        const TodoLine parts = splitTodoLine(line);
        const std::optional<PlanTag> plan = firstPlan(parts.text);
        list.todos.append({
            .line = i,
            .parent = -1,
            .section = 0,
            .done = parts.done,
            .priority = priorityOf(parts),
            .text = parts.text,
            .title = withoutWords(parts.text, isHiddenWord),
            .projects = markedWords(parts.text, u'+'),
            .contexts = markedWords(parts.text, u'@'),
            .id = tagValue(parts.text, QStringLiteral("id")).value_or(QString()),
            .due = firstDate(parts.text, "due:"_L1),
            .planned = plan ? std::optional(plan->date) : std::nullopt,
            .planOrder = plan ? plan->order : std::nullopt,
            .followUp = firstDate(parts.text, "wait:"_L1),
            .start = firstDate(parts.text, "t:"_L1),
            .repeat = repeatOf(parts.text),
            .completed = completionDate(parts),
        });
        parentIds.append(tagValue(parts.text, QStringLiteral("p")).value_or(QString()));
    }
    linkSubtasks(list.todos, parentIds);
    groupTodos(list);
    return list;
}

} // namespace topdo
