#include "listrows.h"
#include "edits.h"
#include "query.h"
#include "todoline.h"

#include <QHash>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

// The tags shown beside a todo in the flat TODAY view: its contexts and every project (including
// its group's, since there are no project headings).
QStringList todayTags(const TodoList &list, qsizetype todo) {
    const Todo &item = list.todos.at(todo);
    const QString group = list.sections.at(item.section).title;
    QStringList tags;
    for (const QString &context : item.contexts) {
        tags.append(u'@' + context);
    }
    if (!group.isEmpty() && !item.projects.contains(group)) {
        tags.append(u'+' + group);
    }
    for (const QString &project : item.projects) {
        tags.append(u'+' + project);
    }
    return tags;
}

// What a folded group's line shows.
RowShown groupLine(const TodoList &list, const Row &row) {
    RowShown shown;
    shown.groupLine = true;
    shown.folded = true;
    shown.section = list.sections.at(row.section).title;
    shown.hidden = row.hidden;
    return shown;
}

} // namespace

View viewNamed(const QString &name) {
    if (name.startsWith(u'+') && name.size() > 1) {
        return {.kind = View::Kind::Project, .project = name.sliced(1)};
    }
    const QHash<QString, View::Kind> kinds = {
        {u"today"_s, View::Kind::Today},
        {u"inbox"_s, View::Kind::Inbox},
        {u"next"_s, View::Kind::Next},
        {u"waiting"_s, View::Kind::Waiting},
        {u"someday"_s, View::Kind::Someday},
    };
    return {.kind = kinds.value(name, View::Kind::All), .project = {}};
}

QString textIn(const View &view, const QString &text, QDate today) {
    const auto withWord = [&text](const QString &word) {
        return QStringList(text.split(u' ')).contains(word) ? text : text + u' ' + word;
    };
    switch (view.kind) {
    case View::Kind::Today: {
        const bool hasPlan = std::ranges::any_of(
            wordsOf(text), [](const QString &word) { return parsePlanTag(word).has_value(); });
        return hasPlan ? text : text + u" today:"_s + today.toString(Qt::ISODate);
    }
    case View::Kind::Waiting:
        return withWord(u'@' + WaitingContext);
    case View::Kind::Someday:
        return withWord(u'@' + SomedayContext);
    case View::Kind::All:
    case View::Kind::Project:
    case View::Kind::Inbox:
    case View::Kind::Next:
        return text;
    }
    return text;
}

QString repeatText(const Repeat &repeat) {
    const auto unit = [&repeat] {
        switch (repeat.unit) {
        case Repeat::Unit::Day:
            return u'd';
        case Repeat::Unit::Week:
            return u'w';
        case Repeat::Unit::Month:
            return u'm';
        case Repeat::Unit::Year:
            return u'y';
        }
        return u'd';
    };
    return QString::number(repeat.count) + QChar(unit());
}

RowShown
rowShown(const TodoList &list, const Row &row, const View &view, const Folds &folds, QDate today) {
    if (row.todo < 0) {
        return groupLine(list, row);
    }
    const qsizetype todo = row.todo;
    const Todo &item = list.todos.at(todo);
    const bool tree = isTree(view);
    const bool foldable = tree && !subtasksOf(list, todo).isEmpty();
    return {
        .number = static_cast<int>(todo + 1),
        .groupLine = false,
        .title = item.title,
        .text = item.text,
        .editText = editableText(item.text),
        .priority = item.done ? QString() : item.priority,
        .done = item.done,
        .depth = tree ? depthOf(list, todo) : 0,
        .section = viewGroup(list, todo, view),
        .due = item.due,
        .tags = view.kind == View::Kind::Today ? todayTags(list, todo) : shownTags(list, todo),
        .planned = item.planned == today,
        .foldable = foldable,
        .folded = foldable && folds.todos.contains(item.id),
        .hidden = row.hidden,
        .project = list.sections.at(item.section).title,
        .start = item.start && isLater(item, today) ? item.start : std::nullopt,
        .repeat = item.repeat ? repeatText(*item.repeat) : QString(),
    };
}

} // namespace topdo
