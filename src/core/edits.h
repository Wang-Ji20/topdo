#pragma once

#include "document.h"

#include <QDate>
#include <QList>
#include <QString>

#include <expected>
#include <functional>
#include <optional>

namespace topdo {

// Edits of a todo file; see docs/design/format.md, rules 12 to 16. Each takes a document and
// returns the edited copy. `todo` is an index into findTodos(document).todos. Text is a single
// line, without "\n".

// Ticks or unticks a todo. Ticking writes "x <today> " in front and moves a priority to pri:; a
// repeating todo also gets its copy for the next date right after its block (rule 23).
Document setDone(const Document &document, qsizetype todo, bool done, QDate today);

// Replaces the text after the priority and the dates, keeping the old id:, p: and today: tags
// whose key the new text lacks (format.md, rule 12).
Document setText(const Document &document, qsizetype todo, const QString &text);

// Writes `priority` as "(A) " in front of an open todo, or with nothing removes its priority; a
// done todo stays as it is (format.md, rule 12).
Document setPriority(const Document &document, qsizetype todo, std::optional<QChar> priority);

// The text an edit box shows: without the tags setText() keeps, which tie a todo to its parent,
// its subtasks and its day's plan.
QString editableText(const QString &text);

// Plans a todo for `day`, or with nothing unplans it; rule 12. Planning writes " today:DATE" or
// changes the date of the first today: tag; unplanning removes every today: tag. Changes nothing
// if the text would end up empty or the line would read as done.
Document setPlanned(const Document &document, qsizetype todo, std::optional<QDate> day);

// Moves an open todo planned for `day` to 0-based `position` among that day's open planned todos,
// rewriting only the today: tags of lines whose .N suffix changes (format.md, rules 8 and 12).
// Changes nothing if `todo` is not an open todo planned for `day` or is already at `position`.
Document reorderPlanned(const Document &document, QDate day, qsizetype todo, qsizetype position);

// Gives a todo the context `@context` (without the "@"), or with `on` false takes it away;
// format.md, rule 20. Adding appends " @context" unless the text has it; removing drops every
// such word. Changes nothing if the text would end up empty or the line would read as done.
Document setContext(const Document &document, qsizetype todo, const QString &context, bool on);

// Renames a project: every word "+from" on any line, done ones included, becomes "+to"; nothing
// else changes. Works on todo.txt and ddl.txt alike. `to` is a project name without spaces.
Document renameProject(const Document &document, const QString &from, const QString &to);

// Removes a todo with its subtasks, their subtasks, and so on.
Document removeTodo(const Document &document, qsizetype todo);

// The lines removeTodo() removes, and where they were, so that they can be put back.
struct RemovedLine {
    qsizetype line = 0;
    QString text;

    friend bool operator==(const RemovedLine &, const RemovedLine &) = default;
};
using Block = QList<RemovedLine>; // in file order

Block todoBlock(const Document &document, qsizetype todo);

// Puts removed lines back at their old lines, or at the end if the file is now shorter.
Document restoreBlock(const Document &document, const Block &block);

// Adds a todo after the last line that isn't blank, with " +project" appended unless the text has
// that project already.
Document
addTodo(const Document &document, const QString &text, const std::optional<QString> &project);

// Adds "text p:ID" after the last subtask of a todo, giving the todo an id: tag if it has none.
// Changes nothing if a tag would make a line read as done, as "x" with " id:1" does.
Document addSubtask(const Document &document, qsizetype todo, const QString &text);

// Where moveTodo() puts a todo: a level, given by a parent or a group, and a place on it.
struct Place {
    qsizetype parent = -1; // the new parent's index, or -1 for the top level
    qsizetype section = 0; // for the top level: the group, an index into TodoList::sections
    std::optional<qsizetype> before; // a todo of that level to go right before
    std::optional<qsizetype> after;  // or one to go right after, with its subtasks; neither: last
};

// Moves a todo with its subtasks to `place`, rewriting its p: tag (and, at the top level of
// another group, its project), and giving a new parent an id: if it has none; rule 15. The new
// parent and `before` lie outside the moved todo's subtree. A move that would leave the todo's text
// empty, or turn an open todo into a done one, changes nothing.
Document moveTodo(const Document &document, qsizetype todo, const Place &place);

// The line moveTodo() puts the todo on, so that the panel can keep it highlighted.
qsizetype movedLine(const Document &document, qsizetype todo, const Place &place);

// An edit of one todo, given by its index.
using TodoEdit = std::function<Document(const Document &, qsizetype)>;

// Applies `edit` to each todo that `numbers` name, counting from 1 as `topdo list` does. The
// numbers refer to the document as given: they are applied from the highest down, each once, so a
// removal doesn't shift the ones still to come. Fails with "no todo N", changing nothing, if a
// number names no todo.
std::expected<Document, QString>
editTodos(const Document &document, const QList<qsizetype> &numbers, const TodoEdit &edit);

} // namespace topdo
