#pragma once

#include "document.h"
#include "edits.h"
#include "folds.h"
#include "gtd.h"
#include "todos.h"

#include <QAbstractListModel>
#include <QDate>
#include <QFileSystemWatcher>
#include <QQmlEngine>
#include <QTimer>

#include <functional>

namespace topdo {

// The todos of the todo file, as the panel lists them, plus what the badge shows. Edits go
// through the store; the model watches the file, so edits from elsewhere (the CLI, a text editor)
// show at once. Todos are addressed by number, counting from 1 as `topdo list` does.
class TodoModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    // The todo file; by default the one in the configured todo folder.
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    // The folds file; by default ~/.local/state/topdo/folds. Tests set it.
    Q_PROPERTY(QString foldsPath READ foldsPath WRITE setFoldsPath NOTIFY foldsChanged)
    // The folded groups, by project ("" for the group without one), for the group headings.
    Q_PROPERTY(QStringList foldedGroups READ foldedGroups NOTIFY foldsChanged)
    // Which todos the list shows (see View in gtd.h): "" for every group, "today" for today's
    // plan, "+Name" for one project, or "inbox", "next", "waiting" or "someday". Anything else
    // shows every group.
    Q_PROPERTY(QString view READ view WRITE setView NOTIFY viewChanged)
    // Text to filter the list by; see filterTodos().
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(bool showDone READ showDone WRITE setShowDone NOTIFY showDoneChanged)
    // With showDone, whether the list shows the earlier done todos too; see Shown in gtd.h.
    Q_PROPERTY(bool showEarlierDone READ showEarlierDone WRITE setShowEarlierDone NOTIFY
                   showEarlierDoneChanged)
    // Earlier done todos of the view; see earlierDoneCount() in gtd.h.
    Q_PROPERTY(int earlierDoneCount READ earlierDoneCount NOTIFY todosChanged)
    // Whether the list shows later todos, those whose start date t: is still to come.
    Q_PROPERTY(bool showLater READ showLater WRITE setShowLater NOTIFY showLaterChanged)
    // Later todos of the view; see laterCount() in gtd.h.
    Q_PROPERTY(int laterCount READ laterCount NOTIFY todosChanged)
    Q_PROPERTY(int openCount READ openCount NOTIFY todosChanged) // open top-level todos
    // Done todos, at any depth, of the view: all, a project's, or none in a GTD list.
    Q_PROPERTY(int doneCount READ doneCount NOTIFY todosChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY todosChanged) // all todos, at any depth
    Q_PROPERTY(int lateCount READ lateCount NOTIFY todosChanged)   // open todos due before today
    // Open todos planned for today (format.md, rule 8), for the TODAY tab count.
    Q_PROPERTY(int plannedCount READ plannedCount NOTIFY todosChanged)
    Q_PROPERTY(
        QString nextTitle READ nextTitle NOTIFY todosChanged) // the badge's todo; see nextTodo()
    Q_PROPERTY(QDate nextDue READ nextDue NOTIFY todosChanged)
    // The day's todos for the today column (dayTodos() in query.h), each a map with its title,
    // done state, and whether it is planned for today rather than only due.
    Q_PROPERTY(QVariantList todayTodos READ todayTodos NOTIFY todosChanged)
    // The plans of yesterday, today and tomorrow, by "yyyy-MM-dd" key: the todos planned for that
    // day, each a map with its title and done state. A night, until 05:00, looks back on yesterday
    // and ahead to today (docs/design/today-focus.md, "Good night").
    Q_PROPERTY(QVariantMap plans READ plans NOTIFY todosChanged)
    // The done dots: todos done per day for 26 weeks, Monday first; see doneCounts() in query.h.
    Q_PROPERTY(QList<int> doneWeeks READ doneWeeks NOTIFY todosChanged)
    // Whether undoRemove() has a removal to undo.
    Q_PROPERTY(bool canUndoRemove READ canUndoRemove NOTIFY canUndoRemoveChanged)
    // The last failure to read or write the file, or empty.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

  public:
    enum Role {
        NumberRole = Qt::UserRole + 1,
        TitleRole,
        TextRole,
        DoneRole,
        DepthRole,
        SectionRole,
        DueRole,
        TagsRole,    // shownTags(): contexts and projects other than the group's, with "@" and "+"
        PlannedRole, // whether it is planned for today
        GroupLineRole, // whether the row is the line of a folded group, not a todo
        FoldableRole,  // whether it is a todo with subtasks
        FoldedRole,    // whether it is a folded todo or a folded group's line
        HiddenRole,    // how many todos a folded todo or group line stands for
        ProjectRole,   // its group's project (format.md, rule 10), or empty: what Ctrl+S times
        StartRole,     // its start date while it is later (format.md, rule 21), or nothing
        RepeatRole,    // its rec: repeat without the "+", "1w", or empty
        EditTextRole,  // its text without the tags an edit keeps: editableText() in edits.h
        PriorityRole,  // an open todo's priority letter, "A" to "Z", or empty
    };
    Q_ENUM(Role)

    // The keys of "Moving todos" in docs/design/widget.md; see Nudge in query.h.
    enum class Direction {
        Up,
        Down,
        In,
        Out,
    };
    Q_ENUM(Direction)

    explicit TodoModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString path() const { return m_path; }
    void setPath(const QString &path);
    [[nodiscard]] QString foldsPath() const { return m_foldsPath; }
    void setFoldsPath(const QString &path);
    [[nodiscard]] QStringList foldedGroups() const;
    [[nodiscard]] QString view() const { return m_viewName; }
    void setView(const QString &view);
    [[nodiscard]] QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    [[nodiscard]] bool showDone() const { return m_showDone; }
    void setShowDone(bool showDone);
    [[nodiscard]] bool showEarlierDone() const { return m_showEarlierDone; }
    void setShowEarlierDone(bool showEarlierDone);
    [[nodiscard]] int earlierDoneCount() const;
    [[nodiscard]] bool showLater() const { return m_showLater; }
    void setShowLater(bool showLater);
    [[nodiscard]] int laterCount() const;
    [[nodiscard]] int openCount() const;
    [[nodiscard]] int doneCount() const;
    [[nodiscard]] int totalCount() const { return static_cast<int>(m_list.todos.size()); }
    [[nodiscard]] int lateCount() const;
    [[nodiscard]] int plannedCount() const;
    [[nodiscard]] QString nextTitle() const;
    [[nodiscard]] QDate nextDue() const;
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QVariantList todayTodos() const;
    [[nodiscard]] QVariantMap plans() const;
    [[nodiscard]] QList<int> doneWeeks() const;
    [[nodiscard]] bool canUndoRemove() const { return !m_removed.isEmpty(); }
    // All todos of the file, for views other than this list, such as ProjectModel.
    [[nodiscard]] const TodoList &list() const { return m_list; }

    // Adds a todo; in a project's view it gets the project, in the waiting or someday view the
    // context (format.md, rules 13, 18 and 19).
    Q_INVOKABLE void add(const QString &text);
    Q_INVOKABLE void addSubtask(int number, const QString &text);
    Q_INVOKABLE void setDone(int number, bool done);
    Q_INVOKABLE void setText(int number, const QString &text);
    Q_INVOKABLE void remove(int number);
    // Plans a todo for today, or unplans it if it is planned for today.
    Q_INVOKABLE void togglePlanned(int number);
    // Renames a project on every line; see renameProject() in edits.h.
    Q_INVOKABLE void renameProject(const QString &from, const QString &to);
    // Ctrl+W and Ctrl+M: adds or removes @waiting, or @someday.
    Q_INVOKABLE void toggleWaiting(int number);
    Q_INVOKABLE void toggleSomeday(int number);
    // Ctrl+1 to Ctrl+3 and Ctrl+0: sets an open todo's priority, "A" to "Z", or clears it with "".
    Q_INVOKABLE void setPriority(int number, const QString &priority);
    // Moves a todo among its shown siblings, or a level in or out, while no filter is set, in a
    // view that lists a tree (isTree()).
    // Returns the row it lands on, or -1 if it didn't move.
    Q_INVOKABLE int move(int number, Direction direction);
    // A drag of a todo over row `row`, in the gap above it or, with `below`, under it, at
    // `depth` levels; see dropPlace() in query.h. dropDepth() gives the level it would land at,
    // for the drop line, or -1 where it can't land; drop() moves it and returns its row, or -1.
    [[nodiscard]] Q_INVOKABLE int dropDepth(int number, int row, bool below, int depth) const;
    Q_INVOKABLE int drop(int number, int row, bool below, int depth);
    // Ctrl+←: folds the subtasks of the todo of row `row`, or, for a todo without subtasks or one
    // already folded, its group. Ctrl+→: unfolds the todo, or the group of a group line.
    Q_INVOKABLE void fold(int row);
    Q_INVOKABLE void unfold(int row);
    // A click on a group's heading.
    Q_INVOKABLE void setGroupFolded(const QString &group, bool folded);
    // Puts the last removed todo back, with its subtasks and notes.
    Q_INVOKABLE void undoRemove();

    // The input line; see docs/design/completion.md. The words a "+project" or "@context" word can
    // complete to, from every todo of the file and the texts `more`, such as the deadlines'.
    [[nodiscard]] Q_INVOKABLE QStringList completions(const QString &word,
                                                      const QStringList &more = {}) const;
    // How Enter would write what is typed: for a new subtask of todo `subtaskOf`, an edit of todo
    // `editing`, or else a new todo in this view. A map: title, group, tags, priority, due, start,
    // planned, followUp, repeat (in words) and notDates; empty if the text holds only plain words.
    [[nodiscard]] Q_INVOKABLE QVariantMap preview(const QString &text,
                                                  int subtaskOf,
                                                  int editing) const;
    // The fields, parent and subtasks of todo `number` (1-based), for the detail page
    // (docs/design/todo-detail.md). Empty if `number` no longer names a todo.
    [[nodiscard]] Q_INVOKABLE QVariantMap detail(int number) const;
    // Puts todo `number`'s title, or with `whole` its line as in the file, on the clipboard
    // (docs/design/interaction.md, "Copying text"). Nothing if `number` no longer names a todo.
    Q_INVOKABLE void copy(int number, bool whole) const;

  Q_SIGNALS:
    void pathChanged();
    void viewChanged();
    void filterChanged();
    void showDoneChanged();
    void showEarlierDoneChanged();
    void showLaterChanged();
    void todosChanged();
    void errorChanged();
    void canUndoRemoveChanged();
    void foldsChanged();

  private:
    void reload();
    bool edit(const std::function<Document(const Document &)> &change);
    bool editTodo(int number, const std::function<Document(const Document &, qsizetype)> &change);
    // Where a todo goes, given the list and the rows the panel shows for it.
    using PlaceOf =
        std::function<std::optional<Place>(const TodoList &, const QList<Row> &, qsizetype)>;
    int moveTo(int number, const PlaceOf &placeOf);
    int movePlanned(int number, qsizetype target);
    void show(const Document &document);
    void refilter();
    void showRows(const Document &document, const TodoList &list);
    [[nodiscard]] QList<Row> rowsFor(const TodoList &list) const;
    void applyFolds();
    void toggleContext(int number, const QString &context);
    [[nodiscard]] bool canMove() const {
        return m_filter.isEmpty() && (isTree(m_view) || m_view.kind == View::Kind::Today);
    }
    void watch();
    void setError(const QString &error);
    // What the list shows depends on the date (later todos, plans, late counts): at midnight it
    // shows the new day.
    void startDayTimer();
    void newDay();

    QString m_path;
    QString m_viewName;
    View m_view;
    QString m_filter;
    bool m_showDone = false;
    bool m_showEarlierDone = false;
    bool m_showLater = false;
    QString m_error;
    std::optional<Document> m_document; // empty until the first load
    TodoList m_list;
    QString m_foldsPath;
    Folds m_folds;
    QList<Row> m_rows;      // what each row shows
    QStringList m_rowLines; // the line of each row, to find the rows an edit changed
    QFileSystemWatcher m_watcher;
    QTimer m_dayTimer;
    // What remove() took out, the latest last. Kept while the model lives: for the widget, as
    // long as Plasma runs.
    QList<Block> m_removed;
};

} // namespace topdo
