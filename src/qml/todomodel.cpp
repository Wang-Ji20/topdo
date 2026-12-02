#include "todomodel.h"
#include "completion.h"
#include "edits.h"
#include "query.h"
#include "shorthand.h"
#include "store.h"
#include "todoline.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

// The line a todo typed in the panel is written as: one line, its line breaks spaces as in the CLI,
// with date shorthands as dates (docs/design/input-line.md).
QString typedLine(const QString &text) {
    return expandDates(text.simplified(), QDate::currentDate());
}

// The rows that differ between two versions of the list: `removed` rows from `at` give way to
// `inserted` new ones. The rows before and after keep their place.
struct RowChange {
    qsizetype at = 0;
    qsizetype removed = 0;
    qsizetype inserted = 0;
};

// Rows match by their line's text, which an edit of another line leaves alone. A tick changes the
// text, so the ticked row is one removed and, if still shown, one inserted.
RowChange changedRows(const QStringList &before, const QStringList &after) {
    const qsizetype shorter = std::min(before.size(), after.size());
    qsizetype prefix = 0;
    while (prefix < shorter && before.at(prefix) == after.at(prefix)) {
        ++prefix;
    }
    qsizetype suffix = 0;
    while (suffix < shorter - prefix &&
           before.at(before.size() - 1 - suffix) == after.at(after.size() - 1 - suffix)) {
        ++suffix;
    }
    return {
        .at = prefix,
        .removed = before.size() - prefix - suffix,
        .inserted = after.size() - prefix - suffix,
    };
}

// The line of each row; for a folded group's line, a key that no todo line can be.
QStringList rowLines(const Document &document, const TodoList &list, const QList<Row> &rows) {
    QStringList lines;
    for (const Row &row : rows) {
        if (row.todo < 0) {
            lines.append(QChar(u'\n') + list.sections.at(row.section).title);
        } else {
            lines.append(document.lines.at(list.todos.at(row.todo).line));
        }
    }
    return lines;
}

// The rows without the changed ones.
QList<Row> keptRows(const QList<Row> &rows, qsizetype at, qsizetype changed) {
    QList<Row> kept = rows;
    kept.remove(at, changed);
    return kept;
}

// The place of row `row` among the todos of rows, or nothing for a folded group's line: the core
// functions that move todos see the todos alone.
std::optional<qsizetype> todoIndex(const QList<Row> &rows, int row) {
    if (row < 0 || row >= rows.size() || rows.at(row).todo < 0) {
        return std::nullopt;
    }
    return std::ranges::count_if(rows.first(row), [](const Row &each) { return each.todo >= 0; });
}

// The view a name stands for; see TodoModel::view.
View viewNamed(const QString &name) {
    if (name.startsWith(u'+') && name.size() > 1) {
        return {.kind = View::Kind::Project, .project = name.sliced(1)};
    }
    const QHash<QString, View::Kind> kinds = {
        {QStringLiteral("today"), View::Kind::Today},
        {QStringLiteral("inbox"), View::Kind::Inbox},
        {QStringLiteral("next"), View::Kind::Next},
        {QStringLiteral("waiting"), View::Kind::Waiting},
        {QStringLiteral("someday"), View::Kind::Someday},
    };
    return {.kind = kinds.value(name, View::Kind::All), .project = {}};
}

// The text a todo added in a view is written as: with the view's project, context or today: tag.
QString textIn(const View &view, const QString &text) {
    const auto withWord = [&text](const QString &word) {
        return QStringList(text.split(u' ')).contains(word) ? text : text + u' ' + word;
    };
    switch (view.kind) {
    case View::Kind::Today: {
        const bool hasPlan = std::ranges::any_of(
            wordsOf(text), [](const QString &word) { return parsePlanTag(word).has_value(); });
        return hasPlan ? text : text + u" today:"_s + QDate::currentDate().toString(Qt::ISODate);
    }
    case View::Kind::Waiting:
        return withWord(u'@' + WaitingContext);
    case View::Kind::Someday:
        return withWord(u'@' + SomedayContext);
    case View::Kind::All:
    case View::Kind::Project: // addTodo() adds the project
    case View::Kind::Inbox:
    case View::Kind::Next:
        return text;
    }
    return text;
}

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

// Where a dragged todo in the flat TODAY view lands among open planned todos, or nothing if it
// cannot drop there (over itself or over a done todo).
std::optional<qsizetype> plannedDropTarget(
    const TodoList &list, const QList<Row> &rows, qsizetype todo, int row, bool below) {
    if (row < 0 || row >= rows.size() || rows.at(row).todo < 0) {
        return std::nullopt;
    }
    const qsizetype hovered = rows.at(row).todo;
    if (hovered == todo || list.todos.at(todo).done || list.todos.at(hovered).done) {
        return std::nullopt;
    }
    qsizetype from = -1;
    qsizetype openCount = 0;
    for (const Row &entry : rows) {
        const qsizetype each = entry.todo;
        if (each < 0 || list.todos.at(each).done) {
            continue;
        }
        if (each == todo) {
            from = openCount;
        }
        ++openCount;
    }
    if (from < 0) {
        return std::nullopt;
    }
    const qsizetype gap = row + (below ? 1 : 0);
    const qsizetype target = gap > from ? gap - 1 : gap;
    return std::clamp(target, qsizetype{0}, openCount - 1);
}

// A reading for QML: dates as QDate, nothing as an invalid QVariant.
// The preview line's small parts after the title: the group, tags, priority, dates and repeat.
QStringList readingParts(const Reading &reading, QDate today) {
    const auto day = [](QDate date) { return QLocale().toString(date, u"ddd MM-dd"_s); };
    QStringList parts;
    if (!reading.group.isEmpty()) {
        parts.append(reading.group.toUpper());
    }
    parts.append(reading.tags);
    if (reading.priority) {
        parts.append(QString(*reading.priority));
    }
    if (reading.due) {
        parts.append(u"due "_s + day(*reading.due));
    }
    if (reading.start) {
        parts.append(u"starts "_s + day(*reading.start));
    }
    if (reading.planned) {
        parts.append(*reading.planned == today ? u"for today"_s
                                               : u"for "_s + day(*reading.planned));
    }
    if (reading.followUp) {
        parts.append(u"follow up "_s + day(*reading.followUp));
    }
    if (reading.repeat) {
        parts.append(repeatInWords(*reading.repeat));
    }
    return parts;
}

QVariantMap readingMap(const Reading &reading, QDate today) {
    const auto date = [](const std::optional<QDate> &day) {
        return day ? QVariant(*day) : QVariant();
    };
    return {
        {u"title"_s, reading.title},
        {u"group"_s, reading.group},
        {u"tags"_s, reading.tags},
        {u"priority"_s, reading.priority ? QString(*reading.priority) : QString()},
        {u"due"_s, date(reading.due)},
        {u"start"_s, date(reading.start)},
        {u"planned"_s, date(reading.planned)},
        {u"followUp"_s, date(reading.followUp)},
        {u"repeat"_s, reading.repeat ? repeatInWords(*reading.repeat) : QString()},
        {u"notDates"_s, reading.notDates},
        {u"parts"_s, readingParts(reading, today)},
    };
}

// What a folded group's line shows in the roles of a todo row.
QVariant groupLineData(const TodoList &list, const Row &row, TodoModel::Role role) {
    switch (role) {
    case TodoModel::NumberRole:
    case TodoModel::DepthRole:
        return 0;
    case TodoModel::SectionRole:
        return list.sections.at(row.section).title;
    case TodoModel::GroupLineRole:
    case TodoModel::FoldedRole:
        return true;
    case TodoModel::HiddenRole:
        return row.hidden;
    case TodoModel::TagsRole:
        return QStringList();
    case TodoModel::TitleRole:
    case TodoModel::TextRole:
    case TodoModel::EditTextRole:
    case TodoModel::PriorityRole:
    case TodoModel::ProjectRole:
    case TodoModel::RepeatRole:
        return QString();
    case TodoModel::DoneRole:
    case TodoModel::PlannedRole:
    case TodoModel::FoldableRole:
        return false;
    case TodoModel::DueRole:
    case TodoModel::StartRole:
        return {};
    }
    return {};
}

// A repeat as the panel shows it beside the title: "+2w" as "2w"; the "+" is the file's detail.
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

Nudge nudgeOf(TodoModel::Direction direction) {
    switch (direction) {
    case TodoModel::Direction::Up:
        return Nudge::Up;
    case TodoModel::Direction::Down:
        return Nudge::Down;
    case TodoModel::Direction::In:
        return Nudge::In;
    case TodoModel::Direction::Out:
        return Nudge::Out;
    }
    return Nudge::Up;
}

QString todoPriority(const TodoLine &line) {
    if (line.priority) {
        return {*line.priority};
    }
    const std::optional<QString> kept = tagValue(line.text, u"pri"_s);
    if (kept && kept->size() == 1 && kept->at(0) >= u'A' && kept->at(0) <= u'Z') {
        return *kept;
    }
    return {};
}

QStringList prefixedWords(const QStringList &words, QChar prefix) {
    QStringList out;
    out.reserve(words.size());
    for (const QString &word : words) {
        out.append(prefix + word);
    }
    return out;
}

void collectSubtasks(const TodoList &list, qsizetype parent, int depth, QVariantList &out) {
    for (const qsizetype child : subtasksOf(list, parent)) {
        const Todo &item = list.todos.at(child);
        out.append(QVariantMap{
            {u"number"_s, static_cast<int>(child + 1)},
            {u"title"_s, item.title},
            {u"done"_s, item.done},
            {u"depth"_s, depth},
            {u"due"_s, item.due ? QVariant(*item.due) : QVariant()},
        });
        collectSubtasks(list, child, depth + 1, out);
    }
}

} // namespace

TodoModel::TodoModel(QObject *parent)
    : QAbstractListModel(parent),
      m_path(todoFilePath(configuredDir(defaultConfigFile()))),
      m_foldsPath(defaultFoldsFile()),
      m_folds(loadFolds(m_foldsPath).value_or(Folds{})) {
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &TodoModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &TodoModel::reload);
    m_dayTimer.setSingleShot(true);
    connect(&m_dayTimer, &QTimer::timeout, this, &TodoModel::newDay);
    startDayTimer();
    reload();
}

int TodoModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant TodoModel::data(const QModelIndex &index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    if (row.todo < 0) {
        return groupLineData(m_list, row, static_cast<Role>(role));
    }
    const qsizetype todo = row.todo;
    const Todo &item = m_list.todos.at(todo);
    const bool foldable = !subtasksOf(m_list, todo).isEmpty();
    switch (static_cast<Role>(role)) {
    case NumberRole:
        return static_cast<int>(todo + 1);
    case TitleRole:
        return item.title;
    case TextRole:
        return item.text;
    case EditTextRole:
        return editableText(item.text);
    case PriorityRole: {
        if (!m_document || item.done) {
            return QString();
        }
        const TodoLine line = splitTodoLine(m_document->lines.at(item.line));
        return todoPriority(line);
    }
    case DoneRole:
        return item.done;
    case DepthRole:
        return isTree(m_view) ? depthOf(m_list, todo) : 0;
    case SectionRole:
        return viewGroup(m_list, todo, m_view);
    case DueRole:
        return item.due ? QVariant(*item.due) : QVariant();
    case TagsRole:
        return m_view.kind == View::Kind::Today ? todayTags(m_list, todo) : shownTags(m_list, todo);
    case PlannedRole:
        return item.planned == QDate::currentDate();
    case GroupLineRole:
        return false;
    case FoldableRole:
        return foldable && isTree(m_view);
    case FoldedRole:
        return foldable && isTree(m_view) && m_filter.isEmpty() && m_folds.todos.contains(item.id);
    case HiddenRole:
        return row.hidden;
    case ProjectRole:
        return m_list.sections.at(item.section).title;
    case StartRole:
        return item.start && isLater(item, QDate::currentDate()) ? QVariant(*item.start)
                                                                 : QVariant();
    case RepeatRole:
        return item.repeat ? repeatText(*item.repeat) : QString();
    }
    return {};
}

QHash<int, QByteArray> TodoModel::roleNames() const {
    return {
        {NumberRole, "number"},
        {TitleRole, "title"},
        {TextRole, "text"},
        {DoneRole, "done"},
        {DepthRole, "depth"},
        {SectionRole, "section"},
        {DueRole, "due"},
        {TagsRole, "tags"},
        {PlannedRole, "planned"},
        {GroupLineRole, "groupLine"},
        {FoldableRole, "foldable"},
        {FoldedRole, "folded"},
        {HiddenRole, "hidden"},
        {ProjectRole, "project"},
        {StartRole, "start"},
        {RepeatRole, "repeat"},
        {EditTextRole, "editText"},
        {PriorityRole, "priority"},
    };
}

void TodoModel::setView(const QString &view) {
    if (view == m_viewName) {
        return;
    }
    m_viewName = view;
    m_view = viewNamed(view);
    Q_EMIT viewChanged();
    refilter();
    Q_EMIT todosChanged(); // doneCount follows the view
}

void TodoModel::setPath(const QString &path) {
    if (path == m_path) {
        return;
    }
    m_path = path;
    Q_EMIT pathChanged();
    reload();
}

void TodoModel::setFoldsPath(const QString &path) {
    if (path == m_foldsPath) {
        return;
    }
    m_foldsPath = path;
    m_folds = loadFolds(path).value_or(Folds{});
    Q_EMIT foldsChanged();
    refilter();
}

QStringList TodoModel::foldedGroups() const {
    QStringList groups(m_folds.groups.cbegin(), m_folds.groups.cend());
    groups.sort();
    return groups;
}

void TodoModel::setFilter(const QString &filter) {
    if (filter == m_filter) {
        return;
    }
    m_filter = filter;
    Q_EMIT filterChanged();
    refilter();
}

void TodoModel::setShowDone(bool showDone) {
    if (showDone == m_showDone) {
        return;
    }
    m_showDone = showDone;
    Q_EMIT showDoneChanged();
    refilter();
}

void TodoModel::setShowEarlierDone(bool showEarlierDone) {
    if (showEarlierDone == m_showEarlierDone) {
        return;
    }
    m_showEarlierDone = showEarlierDone;
    Q_EMIT showEarlierDoneChanged();
    refilter();
}

int TodoModel::earlierDoneCount() const {
    return topdo::earlierDoneCount(m_list, m_view, QDate::currentDate());
}

void TodoModel::setShowLater(bool showLater) {
    if (showLater == m_showLater) {
        return;
    }
    m_showLater = showLater;
    Q_EMIT showLaterChanged();
    refilter();
}

int TodoModel::laterCount() const {
    return topdo::laterCount(m_list, m_view, QDate::currentDate());
}

int TodoModel::openCount() const {
    const auto isOpenTopLevel = [today = QDate::currentDate()](const Todo &todo) {
        return isActionable(todo, today) && todo.parent < 0;
    };
    return static_cast<int>(std::ranges::count_if(m_list.todos, isOpenTopLevel));
}

int TodoModel::doneCount() const {
    switch (m_view.kind) {
    case View::Kind::All:
        return static_cast<int>(std::ranges::count_if(m_list.todos, &Todo::done));
    case View::Kind::Project:
        return static_cast<int>(std::ranges::count_if(m_list.todos, [this](const Todo &todo) {
            return todo.done && m_list.sections.at(todo.section).title == m_view.project;
        }));
    case View::Kind::Today:
    case View::Kind::Inbox:
    case View::Kind::Next:
    case View::Kind::Waiting:
    case View::Kind::Someday:
        return 0; // the GTD lists hold open todos only; TODAY shows done ones dimmed directly
    }
    return 0;
}

int TodoModel::lateCount() const {
    const QDate today = QDate::currentDate();
    const auto isLate = [today](const Todo &todo) {
        return isActionable(todo, today) && todo.due && *todo.due < today;
    };
    return static_cast<int>(std::ranges::count_if(m_list.todos, isLate));
}

int TodoModel::plannedCount() const {
    const QDate today = QDate::currentDate();
    const auto isPlannedOpen = [today](const Todo &todo) {
        return !todo.done && todo.planned == today;
    };
    return static_cast<int>(std::ranges::count_if(m_list.todos, isPlannedOpen));
}

QString TodoModel::nextTitle() const {
    const std::optional<qsizetype> next = nextTodo(m_list, QDate::currentDate());
    return next ? m_list.todos.at(*next).title : QString();
}

QDate TodoModel::nextDue() const {
    const std::optional<qsizetype> next = nextTodo(m_list, QDate::currentDate());
    return next ? m_list.todos.at(*next).due.value_or(QDate()) : QDate();
}

QList<int> TodoModel::doneWeeks() const {
    constexpr int Weeks = 26; // half a year: docs/design/project-today.md, "Done dots"
    return doneCounts(m_list, QDate::currentDate(), Weeks);
}

QVariantList TodoModel::todayTodos() const {
    QVariantList todos;
    const QDate today = QDate::currentDate();
    for (const qsizetype todo : dayTodos(m_list, today)) {
        const Todo &item = m_list.todos.at(todo);
        todos.append(QVariantMap{
            {QStringLiteral("title"), item.title},
            {QStringLiteral("done"), item.done},
            {QStringLiteral("planned"), item.planned == today},
        });
    }
    return todos;
}

QVariantMap TodoModel::plans() const {
    QVariantMap plans;
    const QDate today = QDate::currentDate();
    for (const QDate day : {today.addDays(-1), today, today.addDays(1)}) {
        QVariantList todos;
        for (const qsizetype index : plannedTodos(m_list, day)) {
            const Todo &item = m_list.todos.at(index);
            todos.append(QVariantMap{
                {QStringLiteral("title"), item.title},
                {QStringLiteral("done"), item.done},
            });
        }
        plans.insert(day.toString(Qt::ISODate), todos);
    }
    return plans;
}

void TodoModel::add(const QString &text) {
    const QString line = typedLine(text);
    if (line.isEmpty()) {
        return;
    }
    const QString written = textIn(m_view, line);
    const std::optional<QString> project =
        m_view.kind == View::Kind::Project ? std::optional(m_view.project) : std::nullopt;
    edit([written, project](const Document &document) {
        return addTodo(document, written, project);
    });
}

void TodoModel::addSubtask(int number, const QString &text) {
    const QString line = typedLine(text);
    if (line.isEmpty()) {
        return;
    }
    editTodo(number, [line](const Document &document, qsizetype todo) {
        return topdo::addSubtask(document, todo, line);
    });
}

void TodoModel::setDone(int number, bool done) {
    editTodo(number, [done](const Document &document, qsizetype todo) {
        return topdo::setDone(document, todo, done, QDate::currentDate());
    });
}

void TodoModel::setText(int number, const QString &text) {
    const QString line = typedLine(text);
    if (line.isEmpty()) {
        return;
    }
    editTodo(number, [line](const Document &document, qsizetype todo) {
        return topdo::setText(document, todo, line);
    });
}

void TodoModel::remove(int number) {
    std::optional<Block> block;
    const bool saved = editTodo(number, [&block](const Document &document, qsizetype todo) {
        block = todoBlock(document, todo);
        return removeTodo(document, todo);
    });
    if (!saved || !block) {
        return;
    }
    m_removed.append(*block);
    Q_EMIT canUndoRemoveChanged();
}

// Moves a todo to the place `placeOf` finds for it in the file as it is on disk, with the rows
// the panel shows for it. Returns the row the todo lands on, or -1 if it didn't move.
int TodoModel::moveTo(int number, const PlaceOf &placeOf) {
    if (!canMove()) {
        return -1; // a filtered or flat list doesn't show the levels
    }
    std::optional<qsizetype> line;
    const auto change = [this, &placeOf, &line](const Document &document, qsizetype todo) {
        const TodoList list = findTodos(document);
        const std::optional<Place> place = placeOf(list, rowsFor(list), todo);
        if (!place) {
            return document;
        }
        Document moved = moveTodo(document, todo, *place);
        if (moved != document) {
            line = movedLine(document, todo, *place);
        }
        return moved;
    };
    if (!editTodo(number, change) || !line) {
        return -1;
    }
    const auto onLine = [this, &line](const Row &row) {
        return row.todo >= 0 && m_list.todos.at(row.todo).line == *line;
    };
    const auto landed = std::ranges::find_if(m_rows, onLine);
    return landed == m_rows.end() ? -1 : static_cast<int>(std::distance(m_rows.begin(), landed));
}

int TodoModel::movePlanned(int number, qsizetype target) {
    if (!canMove()) {
        return -1;
    }
    const QDate today = QDate::currentDate();
    bool changed = false;
    const auto edit = [today, target, &changed](const Document &document, qsizetype todo) {
        Document edited = reorderPlanned(document, today, todo, target);
        changed = edited != document;
        return edited;
    };
    if (!editTodo(number, edit) || !changed) {
        return -1;
    }
    const qsizetype todo = number - 1;
    const auto landed =
        std::ranges::find_if(m_rows, [todo](const Row &row) { return row.todo == todo; });
    return landed == m_rows.end() ? -1 : static_cast<int>(std::distance(m_rows.begin(), landed));
}

int TodoModel::move(int number, Direction direction) {
    if (m_view.kind == View::Kind::Today) {
        if (direction != Direction::Up && direction != Direction::Down) {
            return -1;
        }
        const qsizetype todo = number - 1;
        const auto at =
            std::ranges::find_if(m_rows, [todo](const Row &row) { return row.todo == todo; });
        if (at == m_rows.end() || m_list.todos.at(todo).done) {
            return -1;
        }
        const qsizetype index = std::distance(m_rows.begin(), at);
        const qsizetype target = direction == Direction::Up ? index - 1 : index + 1;
        return movePlanned(number, target);
    }
    return moveTo(number,
                  [direction](const TodoList &list, const QList<Row> &rows, qsizetype todo) {
                      return nudgedPlace(list, todosOf(rows), todo, nudgeOf(direction));
                  });
}

int TodoModel::dropDepth(int number, int row, bool below, int depth) const {
    const qsizetype todo = number - 1;
    if (!canMove() || todo < 0 || todo >= m_list.todos.size()) {
        return -1;
    }
    if (m_view.kind == View::Kind::Today) {
        return plannedDropTarget(m_list, m_rows, todo, row, below) ? 0 : -1;
    }
    const std::optional<qsizetype> at = todoIndex(m_rows, row);
    if (!at) {
        return -1; // over a folded group's line, among others
    }
    const std::optional<Drop> drop = dropPlace(m_list, todosOf(m_rows), todo, *at, below, depth);
    return drop ? drop->depth : -1;
}

int TodoModel::drop(int number, int row, bool below, int depth) {
    if (m_view.kind == View::Kind::Today) {
        const qsizetype todo = number - 1;
        if (!canMove() || todo < 0 || todo >= m_list.todos.size()) {
            return -1;
        }
        const std::optional<qsizetype> target = plannedDropTarget(m_list, m_rows, todo, row, below);
        return target ? movePlanned(number, *target) : -1;
    }
    return moveTo(number,
                  [row, below, depth](const TodoList &list,
                                      const QList<Row> &rows,
                                      qsizetype todo) -> std::optional<Place> {
                      const std::optional<qsizetype> at = todoIndex(rows, row);
                      if (!at) {
                          return std::nullopt;
                      }
                      const std::optional<Drop> drop =
                          dropPlace(list, todosOf(rows), todo, *at, below, depth);
                      return drop ? std::optional(drop->place) : std::nullopt;
                  });
}

void TodoModel::togglePlanned(int number) {
    editTodo(number, [](const Document &document, qsizetype todo) {
        const QDate today = QDate::currentDate();
        const bool planned = findTodos(document).todos.at(todo).planned == today;
        return setPlanned(document, todo, planned ? std::nullopt : std::optional(today));
    });
}

void TodoModel::toggleContext(int number, const QString &context) {
    editTodo(number, [&context](const Document &document, qsizetype todo) {
        const bool has = findTodos(document).todos.at(todo).contexts.contains(context);
        return setContext(document, todo, context, !has);
    });
}

void TodoModel::renameProject(const QString &from, const QString &to) {
    edit([&from, &to](const Document &document) {
        return topdo::renameProject(document, from, to);
    });
}

void TodoModel::toggleWaiting(int number) { toggleContext(number, WaitingContext); }

void TodoModel::toggleSomeday(int number) { toggleContext(number, SomedayContext); }

void TodoModel::setPriority(int number, const QString &priority) {
    const bool letter = priority.size() == 1 && priority.at(0) >= u'A' && priority.at(0) <= u'Z';
    if (!letter && !priority.isEmpty()) {
        return;
    }
    const std::optional<QChar> chosen = letter ? std::optional(priority.at(0)) : std::nullopt;
    editTodo(number, [chosen](const Document &document, qsizetype todo) {
        return topdo::setPriority(document, todo, chosen);
    });
}

void TodoModel::fold(int row) {
    if (!isTree(m_view) || row < 0 || row >= m_rows.size() || m_rows.at(row).todo < 0) {
        return; // a group line is folded already
    }
    const qsizetype todo = m_rows.at(row).todo;
    const Todo &item = m_list.todos.at(todo);
    const bool foldable = !subtasksOf(m_list, todo).isEmpty();
    if (foldable && !m_folds.todos.contains(item.id)) {
        m_folds.todos.insert(item.id);
    } else {
        m_folds.groups.insert(m_list.sections.at(item.section).title);
    }
    applyFolds();
}

void TodoModel::unfold(int row) {
    if (row < 0 || row >= m_rows.size()) {
        return;
    }
    const Row &shown = m_rows.at(row);
    if (shown.todo < 0) {
        m_folds.groups.remove(m_list.sections.at(shown.section).title);
    } else {
        m_folds.todos.remove(m_list.todos.at(shown.todo).id);
    }
    applyFolds();
}

void TodoModel::setGroupFolded(const QString &group, bool folded) {
    if (folded) {
        m_folds.groups.insert(group);
    } else {
        m_folds.groups.remove(group);
    }
    applyFolds();
}

// Saves the folds and shows the rows they leave.
void TodoModel::applyFolds() {
    const std::expected<void, QString> saved = saveFolds(m_foldsPath, m_folds);
    setError(saved ? QString() : saved.error());
    Q_EMIT foldsChanged();
    refilter();
}

// The block goes back at its old line. If the file changed above it since, that line may now be
// elsewhere in the list; no line is lost either way.
void TodoModel::undoRemove() {
    if (m_removed.isEmpty()) {
        return;
    }
    const Block block = m_removed.constLast();
    const bool saved =
        edit([&block](const Document &document) { return restoreBlock(document, block); });
    if (!saved) {
        return; // keep it, to try again
    }
    m_removed.removeLast();
    Q_EMIT canUndoRemoveChanged();
}

QStringList TodoModel::completions(const QString &word, const QStringList &more) const {
    QStringList open;
    QStringList others = more;
    for (const Todo &todo : m_list.todos) {
        (todo.done ? others : open).append(todo.text);
    }
    return topdo::completions(open, others, word);
}

QVariantMap TodoModel::preview(const QString &text, int subtaskOf, int editing) const {
    const QDate today = QDate::currentDate();
    const std::optional<Reading> typed = readInput(text, today, std::nullopt);
    if (!typed) {
        return {};
    }
    // A subtask, new or edited, is in its top-level todo's group (format.md, rule 10).
    const int parent = editing > 0 ? editing : subtaskOf;
    if (parent > 0 && parent <= m_list.todos.size()) {
        const Todo &todo = m_list.todos.at(parent - 1);
        const bool inGroup = subtaskOf > 0 || todo.parent >= 0;
        const QString group = m_list.sections.at(todo.section).title;
        const std::optional<Reading> reading =
            readInput(text, today, inGroup ? std::optional(group) : std::nullopt);
        return reading ? readingMap(*reading, today) : QVariantMap();
    }
    // A new todo: with the words the view adds, as add() and addTodo() write it.
    QString written = textIn(m_view, text.simplified());
    if (m_view.kind == View::Kind::Project &&
        !written.split(u' ').contains(u'+' + m_view.project)) {
        written += u" +"_s + m_view.project;
    }
    const std::optional<Reading> reading = readInput(written, today, std::nullopt);
    return reading ? readingMap(*reading, today) : QVariantMap();
}

QVariantMap TodoModel::detail(int number) const {
    const qsizetype todo = number - 1;
    if (!m_document || todo < 0 || todo >= m_list.todos.size()) {
        return {};
    }
    const Todo &item = m_list.todos.at(todo);
    const TodoLine line = splitTodoLine(m_document->lines.at(item.line));
    const QDate today = QDate::currentDate();
    QVariantList subtasks;
    collectSubtasks(m_list, todo, 0, subtasks);
    const int parentNumber = item.parent >= 0 ? static_cast<int>(item.parent + 1) : 0;
    const QString parentTitle = item.parent >= 0 ? m_list.todos.at(item.parent).title : QString();
    return {
        {u"number"_s, number},
        {u"title"_s, item.title},
        {u"text"_s, item.text},
        {u"editText"_s, editableText(item.text)},
        {u"done"_s, item.done},
        {u"priority"_s, todoPriority(line)},
        {u"created"_s, line.created.value_or(QString())},
        {u"completed"_s, item.completed ? QVariant(*item.completed) : QVariant()},
        {u"group"_s, m_list.sections.at(item.section).title},
        {u"projects"_s, prefixedWords(item.projects, u'+')},
        {u"contexts"_s, prefixedWords(item.contexts, u'@')},
        {u"due"_s, item.due ? QVariant(*item.due) : QVariant()},
        {u"planned"_s, item.planned ? QVariant(*item.planned) : QVariant()},
        {u"plannedToday"_s, item.planned == today},
        {u"start"_s, item.start ? QVariant(*item.start) : QVariant()},
        {u"followUp"_s, item.followUp ? QVariant(*item.followUp) : QVariant()},
        {u"repeat"_s, item.repeat ? repeatText(*item.repeat) : QString()},
        {u"waiting"_s, isWaiting(item)},
        {u"someday"_s, isSomeday(item)},
        {u"parentNumber"_s, parentNumber},
        {u"parentTitle"_s, parentTitle},
        {u"subtasks"_s, subtasks},
    };
}

void TodoModel::copy(int number, bool whole) const {
    const qsizetype todo = number - 1;
    if (!m_document || todo < 0 || todo >= m_list.todos.size()) {
        return;
    }
    const Todo &item = m_list.todos.at(todo);
    QClipboard *clipboard = QGuiApplication::clipboard();
    clipboard->setText(whole ? m_document->lines.at(item.line) : item.title);
}

void TodoModel::reload() {
    watch(); // an atomic save replaces the file, which ends the watch on the old one
    const std::expected<Document, QString> loaded = load(m_path);
    if (!loaded) {
        setError(loaded.error());
        return;
    }
    setError({});
    show(*loaded);
}

// Applies an edit through the store, which starts from the file on disk.
// Returns whether the edit reached the file.
bool TodoModel::edit(const std::function<Document(const Document &)> &change) {
    const std::expected<Document, QString> edited = update(m_path, change);
    if (!edited) {
        setError(edited.error());
        return false;
    }
    setError({});
    show(*edited);
    return true;
}

// Edits one todo. A number that no longer names a todo, because the file changed since the panel
// last showed it, changes nothing.
bool TodoModel::editTodo(int number,
                         const std::function<Document(const Document &, qsizetype)> &change) {
    return edit([number, &change](const Document &document) {
        const TodoList list = findTodos(document);
        const qsizetype todo = number - 1;
        if (todo < 0 || todo >= list.todos.size()) {
            return document;
        }
        return change(document, todo);
    });
}

void TodoModel::show(const Document &document) {
    if (m_document == document) {
        return; // nothing changed, for example the watcher seeing our own save
    }
    m_document = document;
    showRows(document, findTodos(document));
    Q_EMIT todosChanged();
}

void TodoModel::refilter() {
    if (!m_document) {
        return; // nothing loaded yet
    }
    showRows(*m_document, m_list);
}

// The rows the panel shows for a list: the todos the view lists (viewTodos()), folded in a tree
// view. While something is typed, folds don't count: every match shows.
QList<Row> TodoModel::rowsFor(const TodoList &list) const {
    const QList<qsizetype> shown =
        viewTodos(list,
                  m_view,
                  m_filter,
                  {.done = m_showDone, .earlierDone = m_showEarlierDone, .later = m_showLater},
                  QDate::currentDate());
    const bool folded = m_filter.isEmpty() && isTree(m_view);
    return foldedRows(list, shown, folded ? m_folds : Folds{});
}

// Changes only the rows that differ, instead of a reset: a reset sends the view back to its top.
void TodoModel::showRows(const Document &document, const TodoList &list) {
    const QList<Row> rows = rowsFor(list);
    const QStringList before = m_rowLines;
    m_rowLines = rowLines(document, list, rows);
    const RowChange change = changedRows(before, m_rowLines);
    if (change.removed > 0) {
        beginRemoveRows(
            {}, static_cast<int>(change.at), static_cast<int>(change.at + change.removed - 1));
        m_rows = keptRows(m_rows, change.at, change.removed);
        endRemoveRows();
    }
    // The kept rows show the same lines, but their numbers, depths or groups may have changed.
    m_list = list;
    m_rows = keptRows(rows, change.at, change.inserted);
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(index(0), index(static_cast<int>(m_rows.size() - 1)));
    }
    if (change.inserted > 0) {
        beginInsertRows(
            {}, static_cast<int>(change.at), static_cast<int>(change.at + change.inserted - 1));
        m_rows = rows;
        endInsertRows();
    }
}

void TodoModel::watch() {
    const QString dir = QFileInfo(m_path).absolutePath();
    // A folder that doesn't exist can't be watched, and the file that sync or the CLI writes into
    // it later would go unseen (a phone's first start). Making the empty folder costs nothing.
    QDir().mkpath(dir);
    if (!m_watcher.directories().contains(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void TodoModel::startDayTimer() {
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime midnight(now.date().addDays(1), QTime(0, 0));
    // A second past midnight, so that the timer never wakes on the old day.
    m_dayTimer.start(std::chrono::milliseconds(now.msecsTo(midnight) + 1000));
}

void TodoModel::newDay() {
    refilter();
    Q_EMIT todosChanged();
    startDayTimer();
}

void TodoModel::setError(const QString &error) {
    if (error == m_error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged();
}

} // namespace topdo
