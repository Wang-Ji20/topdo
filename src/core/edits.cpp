#include "edits.h"
#include "recurring.h"
#include "todoline.h"
#include "todos.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

qsizetype lineOf(const Document &document, qsizetype todo) {
    const TodoList list = findTodos(document);
    return list.todos.at(todo).line;
}

// A "pri:A" word with a valid priority letter.
bool isPriorityTag(const QString &word) {
    return word.size() == 5 && word.startsWith(u"pri:") && word.at(4) >= u'A' && word.at(4) <= u'Z';
}

TodoLine ticked(TodoLine todo, QDate today) {
    todo.done = true;
    todo.completed = today.toString(Qt::ISODate);
    if (todo.priority) {
        todo.text += QStringLiteral(" pri:") + *todo.priority;
        todo.priority.reset();
    }
    return todo;
}

TodoLine unticked(TodoLine todo) {
    todo.done = false;
    todo.completed.reset();
    const QStringList words = wordsOf(todo.text);
    const auto tag = std::ranges::find_if(words, isPriorityTag);
    if (tag != words.end()) {
        todo.priority = tag->at(4);
        todo.text = withoutWords(todo.text, [&tag](const QString &word) { return word == *tag; });
    }
    return todo;
}

// A todo and its subtasks, their subtasks, and so on, as indexes into list.todos in file order.
QList<qsizetype> subtree(const TodoList &list, qsizetype todo) {
    QList<qsizetype> members{todo};
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        for (qsizetype up = list.todos.at(i).parent; up >= 0; up = list.todos.at(up).parent) {
            if (up == todo) {
                members.append(i);
                break;
            }
        }
    }
    std::ranges::sort(members, {}, [&list](qsizetype i) { return list.todos.at(i).line; });
    return members;
}

// The smallest whole number from 1 that no todo uses as its id or names in a p: tag: a p: tag
// that names a missing id would make its todo a subtask of the new id's owner.
QString freeId(const TodoList &list) {
    QSet<QString> used;
    for (const Todo &todo : list.todos) {
        used.insert(todo.id);
        used.insert(tagValue(todo.text, QStringLiteral("p")).value_or(QString()));
    }
    int id = 1;
    while (used.contains(QString::number(id))) {
        ++id;
    }
    return QString::number(id);
}

// A "p:" tag with a value.
bool isParentTag(const QString &word) { return word.size() > 2 && word.startsWith(u"p:"); }

// A +project word: the "+" and at least one character, as findTodos() reads it.
bool isProjectWord(const QString &word) { return word.size() > 1 && word.at(0) == u'+'; }

// The text with its first p: tag naming `id`, or " p:ID" appended.
QString withParent(const QString &text, const QString &id) {
    const QString tag = QStringLiteral("p:") + id;
    QStringList words = wordsOf(text);
    const auto first = std::ranges::find_if(words, isParentTag);
    if (first == words.end()) {
        return text + u' ' + tag;
    }
    *first = tag;
    return words.join(u' ');
}

QString withoutParent(const QString &text) {
    const QStringList words = wordsOf(text);
    if (std::ranges::none_of(words, isParentTag)) {
        return text;
    }
    return withoutWords(text, isParentTag);
}

// The text of a top-level todo in `group`: its first +project word becomes +group and a later one
// goes; for the group without a project, every +project word goes.
QString inGroup(const QString &text, const QString &group) {
    const QStringList words = wordsOf(text);
    const auto first = std::ranges::find_if(words, isProjectWord);
    const QString current = first == words.end() ? QString() : first->sliced(1);
    if (current == group) {
        return text;
    }
    if (group.isEmpty()) {
        return withoutWords(text, isProjectWord);
    }
    const QString word = u'+' + group;
    if (first == words.end()) {
        return text + u' ' + word;
    }
    const qsizetype at = std::distance(words.begin(), first);
    QStringList moved;
    for (qsizetype i = 0; i < words.size(); ++i) {
        if (i == at) {
            moved.append(word);
        } else if (words.at(i) != word) {
            moved.append(words.at(i));
        }
    }
    return moved.join(u' ');
}

// The text of the moved todo at its new level.
QString
placedText(const TodoList &list, const QString &text, const Place &place, const QString &id) {
    if (place.parent >= 0) {
        return withParent(text, id);
    }
    const QString top = withoutParent(text);
    return inGroup(top, list.sections.at(place.section).title);
}

bool onLevel(const Todo &todo, const Place &place) {
    return todo.parent == place.parent && (place.parent >= 0 || todo.section == place.section);
}

// The line before which the moved block goes, counted in the document before the move.
qsizetype insertionLine(const Document &document,
                        const TodoList &list,
                        const QList<qsizetype> &block,
                        const Place &place) {
    if (place.before) {
        return list.todos.at(*place.before).line;
    }
    qsizetype last = -1; // the last line of the blocks it goes after, outside the moved block
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const bool anchor = place.after ? i == *place.after : onLevel(list.todos.at(i), place);
        if (block.contains(i) || !anchor) {
            continue;
        }
        for (const qsizetype member : subtree(list, i)) {
            if (!block.contains(member)) {
                last = std::max(last, list.todos.at(member).line);
            }
        }
    }
    if (last >= 0) {
        return last + 1;
    }
    if (place.parent >= 0) {
        return list.todos.at(place.parent).line + 1;
    }
    return afterLastText(document.lines);
}

// Moves `lines`, in their order, to before line `target`.
Document movedLines(const Document &document, const QList<qsizetype> &lines, qsizetype target) {
    QStringList moving;
    for (const qsizetype line : lines) {
        moving.append(document.lines.at(line));
    }
    Document edited = document;
    for (const qsizetype line : lines | std::views::reverse) {
        edited.lines.remove(line);
    }
    const auto above =
        std::ranges::count_if(lines, [target](qsizetype line) { return line < target; });
    for (qsizetype i = 0; i < moving.size(); ++i) {
        edited.lines.insert(target - above + i, moving.at(i));
    }
    return edited;
}

// The line with " key:value" appended, unless that would make an open todo read as done: "x"
// with " id:1" is "x id:1", a done todo.
std::optional<QString> withTag(const QString &line, const QString &key, const QString &value) {
    QString tagged = line + u' ' + key + u':' + value;
    if (splitTodoLine(tagged).done != splitTodoLine(line).done) {
        return std::nullopt;
    }
    return tagged;
}

// The line with its text replaced, or nothing if that would leave the text empty (the line would
// turn blank and the todo be lost) or make an open todo read as done ("x" with " +Work").
std::optional<QString> withText(TodoLine parts, const QString &text) {
    if (text == parts.text) {
        return joinTodoLine(parts);
    }
    if (isBlank(text)) {
        return std::nullopt;
    }
    const bool done = parts.done;
    parts.text = text;
    QString line = joinTodoLine(parts);
    if (splitTodoLine(line).done != done) {
        return std::nullopt;
    }
    return line;
}

// The moved todo's line at its new level, or nothing if withText() refuses it.
std::optional<QString>
placedLine(const TodoList &list, const QString &line, const Place &place, const QString &id) {
    const TodoLine parts = splitTodoLine(line);
    const QString text = placedText(list, parts.text, place, id);
    return text == parts.text ? std::optional(line) : withText(parts, text);
}

bool isPlanTag(const QString &word) { return parsePlanTag(word).has_value(); }

// The text with its first today: tag set to `tag`, or " " + `tag` appended if it has none.
// Replaces only that word so surrounding whitespace stays as written.
QString withPlanTag(const QString &text, const QString &tag) {
    qsizetype at = 0;
    while (at < text.size()) {
        while (at < text.size() && (text.at(at) == u' ' || text.at(at) == u'\t')) {
            ++at;
        }
        const qsizetype start = at;
        while (at < text.size() && text.at(at) != u' ' && text.at(at) != u'\t') {
            ++at;
        }
        if (start < at) {
            const QString word = text.sliced(start, at - start);
            if (isPlanTag(word)) {
                return word == tag ? text : text.first(start) + tag + text.sliced(at);
            }
        }
    }
    return text + u' ' + tag;
}

// The text planned for `day`: its first today: tag gets the date, or " today:DATE" is appended.
QString plannedText(const QString &text, QDate day) {
    return withPlanTag(text, QStringLiteral("today:") + day.toString(Qt::ISODate));
}

QString unplannedText(const QString &text) {
    const QStringList words = wordsOf(text);
    return std::ranges::any_of(words, isPlanTag) ? withoutWords(text, isPlanTag) : text;
}

// The todos planned for `day` in plan order: open before done, numbered .N ascending, then
// unnumbered, ties broken by file order.
QList<qsizetype> orderedPlanned(const TodoList &list, QDate day) {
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

// The document with the copy of a repeating todo that is being ticked, right after its block;
// rule 23. Unchanged for a todo that doesn't repeat.
Document withRepeat(const Document &document, qsizetype todo, QDate today) {
    const TodoList list = findTodos(document);
    const std::optional<QString> copy =
        repeatedLine(document.lines.at(list.todos.at(todo).line), today);
    if (!copy) {
        return document;
    }
    const qsizetype last = list.todos.at(subtree(list, todo).last()).line;
    Document edited = document;
    edited.lines.insert(last + 1, *copy);
    return edited;
}

// The key of a tag setText() keeps ("id", "p" or "today"), or nothing for any other word.
std::optional<QString> keptKey(const QString &word) {
    for (const QString &key : {u"id"_s, u"p"_s, u"today"_s}) {
        if (word.startsWith(key + u':') && word.size() > key.size() + 1) {
            return key;
        }
    }
    return std::nullopt;
}

// `text` with the kept tags of `before` whose key it doesn't have, at the end.
QString withKeptTags(const QString &before, const QString &text) {
    QSet<QString> written;
    for (const QString &word : wordsOf(text)) {
        if (const std::optional<QString> key = keptKey(word)) {
            written.insert(*key);
        }
    }
    QString kept = text;
    for (const QString &word : wordsOf(before)) {
        const std::optional<QString> key = keptKey(word);
        if (key && !written.contains(*key)) {
            kept += u' ' + word;
        }
    }
    return kept;
}

} // namespace

Document setDone(const Document &document, qsizetype todo, bool done, QDate today) {
    const qsizetype line = lineOf(document, todo);
    const TodoLine parts = splitTodoLine(document.lines.at(line));
    if (parts.done == done) {
        return document;
    }
    const QString changed = joinTodoLine(done ? ticked(parts, today) : unticked(parts));
    // Unticking "x " with no text gives a blank line, and "x x y" gives "x y", done again: an open
    // todo can't be written that way, so it stays done.
    if (isBlank(changed) || splitTodoLine(changed).done != done) {
        return document;
    }
    Document edited = done ? withRepeat(document, todo, today) : document;
    edited.lines[line] = changed;
    return edited;
}

Document setText(const Document &document, qsizetype todo, const QString &text) {
    const qsizetype line = lineOf(document, todo);
    TodoLine parts = splitTodoLine(document.lines.at(line));
    parts.text = withKeptTags(parts.text, text);
    Document edited = document;
    edited.lines[line] = joinTodoLine(parts);
    return edited;
}

Document setPriority(const Document &document, qsizetype todo, std::optional<QChar> priority) {
    const qsizetype line = lineOf(document, todo);
    TodoLine parts = splitTodoLine(document.lines.at(line));
    if (parts.done) {
        return document;
    }
    parts.priority = priority;
    Document edited = document;
    edited.lines[line] = joinTodoLine(parts);
    return edited;
}

QString editableText(const QString &text) {
    return withoutWords(text, [](const QString &word) { return keptKey(word).has_value(); });
}

Block todoBlock(const Document &document, qsizetype todo) {
    const TodoList list = findTodos(document);
    Block block;
    for (const qsizetype member : subtree(list, todo)) {
        const qsizetype line = list.todos.at(member).line;
        block.append({.line = line, .text = document.lines.at(line)});
    }
    return block;
}

Document removeTodo(const Document &document, qsizetype todo) {
    const Block block = todoBlock(document, todo);
    Document edited = document;
    for (const RemovedLine &removed : block | std::views::reverse) {
        edited.lines.remove(removed.line);
    }
    return edited;
}

Document restoreBlock(const Document &document, const Block &block) {
    Document edited = document;
    for (const RemovedLine &removed : block) {
        const qsizetype line = std::min(removed.line, edited.lines.size());
        edited.lines.insert(line, removed.text);
    }
    return edited;
}

Document
addTodo(const Document &document, const QString &text, const std::optional<QString> &project) {
    QString line = text;
    if (project) {
        const QString word = u'+' + *project;
        if (!wordsOf(text).contains(word)) {
            line += u' ' + word;
        }
    }
    Document edited = document;
    edited.lines.insert(afterLastText(document.lines), line);
    return edited;
}

Document addSubtask(const Document &document, qsizetype todo, const QString &text) {
    const TodoList list = findTodos(document);
    const Todo &parent = list.todos.at(todo);
    const QString id = parent.id.isEmpty() ? freeId(list) : parent.id;
    const qsizetype last = list.todos.at(subtree(list, todo).constLast()).line;
    const QString parentLine = document.lines.at(parent.line);
    const std::optional<QString> tagged =
        parent.id.isEmpty() ? withTag(parentLine, QStringLiteral("id"), id) : parentLine;
    const std::optional<QString> subtask = withTag(text, QStringLiteral("p"), id);
    if (!tagged || !subtask) {
        return document;
    }
    Document edited = document;
    edited.lines[parent.line] = *tagged;
    edited.lines.insert(last + 1, *subtask);
    return edited;
}

Document moveTodo(const Document &document, qsizetype todo, const Place &place) {
    const TodoList list = findTodos(document);
    Document edited = document;
    QString id;
    if (place.parent >= 0) {
        const Todo &parent = list.todos.at(place.parent);
        id = parent.id.isEmpty() ? freeId(list) : parent.id;
        const QString parentLine = document.lines.at(parent.line);
        const std::optional<QString> tagged =
            parent.id.isEmpty() ? withTag(parentLine, QStringLiteral("id"), id) : parentLine;
        if (!tagged) {
            return document;
        }
        edited.lines[parent.line] = *tagged;
    }
    const qsizetype line = list.todos.at(todo).line;
    const std::optional<QString> placed = placedLine(list, document.lines.at(line), place, id);
    if (!placed) {
        return document;
    }
    edited.lines[line] = *placed;
    const QList<qsizetype> block = subtree(list, todo);
    QList<qsizetype> lines;
    for (const qsizetype member : block) {
        lines.append(list.todos.at(member).line);
    }
    return movedLines(edited, lines, insertionLine(document, list, block, place));
}

qsizetype movedLine(const Document &document, qsizetype todo, const Place &place) {
    const TodoList list = findTodos(document);
    const QList<qsizetype> block = subtree(list, todo);
    const qsizetype target = insertionLine(document, list, block, place);
    const qsizetype line = list.todos.at(todo).line;
    qsizetype above = 0;  // block lines above the target, which leave from above it
    qsizetype before = 0; // block lines before the todo's, which stay before it in the block
    for (const qsizetype member : block) {
        const qsizetype memberLine = list.todos.at(member).line;
        above += memberLine < target ? 1 : 0;
        before += memberLine < line ? 1 : 0;
    }
    return target - above + before;
}

Document setPlanned(const Document &document, qsizetype todo, std::optional<QDate> day) {
    const qsizetype line = lineOf(document, todo);
    const TodoLine parts = splitTodoLine(document.lines.at(line));
    const QString text = day ? plannedText(parts.text, *day) : unplannedText(parts.text);
    const std::optional<QString> planned = withText(parts, text);
    if (!planned) {
        return document;
    }
    Document edited = document;
    edited.lines[line] = *planned;
    return edited;
}

Document reorderPlanned(const Document &document, QDate day, qsizetype todo, qsizetype position) {
    const TodoList list = findTodos(document);
    const QList<qsizetype> planned = orderedPlanned(list, day);
    QList<qsizetype> open;
    QList<qsizetype> done;
    for (const qsizetype index : planned) {
        if (list.todos.at(index).done) {
            done.append(index);
        } else {
            open.append(index);
        }
    }
    const qsizetype from = open.indexOf(todo);
    if (from < 0) {
        return document;
    }
    const qsizetype to = std::clamp(position, qsizetype{0}, open.size() - 1);
    if (from == to) {
        return document;
    }
    open.move(from, to);
    const QList<qsizetype> ordered = open + done;
    const QString prefix = QStringLiteral("today:") + day.toString(Qt::ISODate) + u'.';
    Document edited = document;
    for (qsizetype i = 0; i < ordered.size(); ++i) {
        const qsizetype line = list.todos.at(ordered.at(i)).line;
        const TodoLine parts = splitTodoLine(edited.lines.at(line));
        const QString tag = prefix + QString::number(i + 1);
        const QString text = withPlanTag(parts.text, tag);
        if (const std::optional<QString> updated = withText(parts, text)) {
            edited.lines[line] = *updated;
        }
    }
    return edited;
}

Document setContext(const Document &document, qsizetype todo, const QString &context, bool on) {
    const qsizetype line = lineOf(document, todo);
    const TodoLine parts = splitTodoLine(document.lines.at(line));
    const QString word = u'@' + context;
    const bool has = wordsOf(parts.text).contains(word);
    if (has == on) {
        return document;
    }
    const auto isWord = [&word](const QString &each) { return each == word; };
    const QString text = on ? parts.text + u' ' + word : withoutWords(parts.text, isWord);
    const std::optional<QString> changed = withText(parts, text);
    if (!changed) {
        return document;
    }
    Document edited = document;
    edited.lines[line] = *changed;
    return edited;
}

Document renameProject(const Document &document, const QString &from, const QString &to) {
    // The word alone, between spaces or line ends (format.md, rule 4), so that +AidWalk2 stays.
    const QRegularExpression word(u"(?<=^| )\\+"_s + QRegularExpression::escape(from) +
                                  u"(?= |$)"_s);
    Document renamed = document;
    for (QString &line : renamed.lines) {
        line.replace(word, u'+' + to);
    }
    return renamed;
}

std::expected<Document, QString>
editTodos(const Document &document, const QList<qsizetype> &numbers, const TodoEdit &edit) {
    const qsizetype count = findTodos(document).todos.size();
    QList<qsizetype> indexes;
    for (const qsizetype number : numbers) {
        if (number < 1 || number > count) {
            return std::unexpected(QStringLiteral("no todo %1").arg(number));
        }
        indexes.append(number - 1);
    }
    std::ranges::sort(indexes, std::greater{});
    const auto repeats = std::ranges::unique(indexes);
    indexes.erase(repeats.begin(), repeats.end());
    Document edited = document;
    for (const qsizetype index : indexes) {
        edited = edit(edited, index);
    }
    return edited;
}

} // namespace topdo
