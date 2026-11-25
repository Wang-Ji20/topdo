#include "todomodel.h"
#include "edits.h"
#include "query.h"
#include "store.h"

#include <QFileInfo>

#include <algorithm>

namespace topdo {

namespace {

// One todo is one line: line breaks in text from the panel become spaces, as in the CLI.
QString oneLine(const QString &text) { return text.simplified(); }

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

// The line of each row.
QStringList rowLines(const Document &document, const TodoList &list, const QList<qsizetype> &rows) {
    QStringList lines;
    for (const qsizetype todo : rows) {
        lines.append(document.lines.at(list.todos.at(todo).line));
    }
    return lines;
}

// The rows without the changed ones.
QList<qsizetype> keptRows(const QList<qsizetype> &rows, qsizetype at, qsizetype changed) {
    QList<qsizetype> kept = rows;
    kept.remove(at, changed);
    return kept;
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

} // namespace

TodoModel::TodoModel(QObject *parent)
    : QAbstractListModel(parent), m_path(todoFilePath(configuredDir(defaultConfigFile()))) {
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &TodoModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &TodoModel::reload);
    reload();
}

int TodoModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant TodoModel::data(const QModelIndex &index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const qsizetype todo = m_rows.at(index.row());
    const Todo &item = m_list.todos.at(todo);
    switch (static_cast<Role>(role)) {
    case NumberRole:
        return static_cast<int>(todo + 1);
    case TitleRole:
        return item.title;
    case TextRole:
        return item.text;
    case DoneRole:
        return item.done;
    case DepthRole:
        return depthOf(m_list, todo);
    case SectionRole:
        return m_list.sections.at(item.section).title;
    case DueRole:
        return item.due ? QVariant(*item.due) : QVariant();
    case TagsRole:
        return shownTags(m_list, todo);
    case PlannedRole:
        return item.planned == QDate::currentDate();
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
    };
}

void TodoModel::setPath(const QString &path) {
    if (path == m_path) {
        return;
    }
    m_path = path;
    Q_EMIT pathChanged();
    reload();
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

int TodoModel::openCount() const {
    const auto isOpenTopLevel = [](const Todo &todo) { return !todo.done && todo.parent < 0; };
    return static_cast<int>(std::ranges::count_if(m_list.todos, isOpenTopLevel));
}

int TodoModel::doneCount() const {
    return static_cast<int>(std::ranges::count_if(m_list.todos, &Todo::done));
}

int TodoModel::lateCount() const {
    const QDate today = QDate::currentDate();
    const auto isLate = [today](const Todo &todo) {
        return !todo.done && todo.due && *todo.due < today;
    };
    return static_cast<int>(std::ranges::count_if(m_list.todos, isLate));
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
    for (const qsizetype todo : dayTodos(m_list, QDate::currentDate())) {
        const Todo &item = m_list.todos.at(todo);
        todos.append(QVariantMap{
            {QStringLiteral("title"), item.title},
            {QStringLiteral("done"), item.done},
        });
    }
    return todos;
}

void TodoModel::add(const QString &text) {
    const QString line = oneLine(text);
    if (line.isEmpty()) {
        return;
    }
    edit([line](const Document &document) { return addTodo(document, line, std::nullopt); });
}

void TodoModel::addSubtask(int number, const QString &text) {
    const QString line = oneLine(text);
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
    const QString line = oneLine(text);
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
    if (!m_filter.isEmpty()) {
        return -1; // a filtered list doesn't show the levels
    }
    std::optional<qsizetype> line;
    const auto change = [this, &placeOf, &line](const Document &document, qsizetype todo) {
        const TodoList list = findTodos(document);
        const QList<qsizetype> rows = filterTodos(list, m_filter, m_showDone);
        const std::optional<Place> place = placeOf(list, rows, todo);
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
    const auto onLine = [this, &line](qsizetype todo) {
        return m_list.todos.at(todo).line == *line;
    };
    const auto landed = std::ranges::find_if(m_rows, onLine);
    return landed == m_rows.end() ? -1 : static_cast<int>(std::distance(m_rows.begin(), landed));
}

int TodoModel::move(int number, Direction direction) {
    return moveTo(number,
                  [direction](const TodoList &list, const QList<qsizetype> &rows, qsizetype todo) {
                      return nudgedPlace(list, rows, todo, nudgeOf(direction));
                  });
}

int TodoModel::dropDepth(int number, int row, bool below, int depth) const {
    const qsizetype todo = number - 1;
    if (!m_filter.isEmpty() || todo < 0 || todo >= m_list.todos.size() || row < 0 ||
        row >= m_rows.size()) {
        return -1;
    }
    const std::optional<Drop> drop = dropPlace(m_list, m_rows, todo, row, below, depth);
    return drop ? drop->depth : -1;
}

int TodoModel::drop(int number, int row, bool below, int depth) {
    return moveTo(number,
                  [row, below, depth](const TodoList &list,
                                      const QList<qsizetype> &rows,
                                      qsizetype todo) -> std::optional<Place> {
                      if (row < 0 || row >= rows.size()) {
                          return std::nullopt;
                      }
                      const std::optional<Drop> drop =
                          dropPlace(list, rows, todo, row, below, depth);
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

// Changes only the rows that differ, instead of a reset: a reset sends the view back to its top.
void TodoModel::showRows(const Document &document, const TodoList &list) {
    const QList<qsizetype> rows = filterTodos(list, m_filter, m_showDone);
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
    if (!m_watcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void TodoModel::setError(const QString &error) {
    if (error == m_error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged();
}

} // namespace topdo
