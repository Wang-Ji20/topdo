#pragma once

#include "activitywatch.h"
#include "deadlinemodel.h"
#include "todomodel.h"

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

namespace topdo {

// The projects of the todo file for the panel's project column, after GTD: one card per active
// project, the sizes of the GTD lists, and renaming a project. Also one project's milestones (its
// top-level todos) and their steps (their subtasks). See docs/design/gtd.md and
// docs/design/project-today.md.
class ProjectModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(topdo::TodoModel *todos READ todos WRITE setTodos NOTIFY todosChanged)
    // The deadlines, for each project's nearest one; may be unset.
    Q_PROPERTY(
        topdo::DeadlineModel *deadlines READ deadlines WRITE setDeadlines NOTIFY deadlinesChanged)
    // One map per active project (open todos, not a someday project): name, done and total
    // (progressOf()), lastDone (days since the latest completion, or -1), weeks (done per week,
    // the last 8, oldest first), next (the next action's title, or empty), nextTags (its
    // contexts, with "@"), stalled, and deadline (the nearest deadline that names it: a map of
    // title and days, or an empty map) with pace (open todos a day to make it, or 0). The
    // nearest deadline first, then the latest progress.
    Q_PROPERTY(QVariantList cards READ cards NOTIFY changed)
    // Whether to ask ActivityWatch, every 5 minutes, for the time spent on each project; off by
    // default, so tests stay off the network. Cards then also have todaySeconds and weekSeconds,
    // from the window titles that name the project (secondsNaming()).
    Q_PROPERTY(bool trackTime READ trackTime WRITE setTrackTime NOTIFY trackTimeChanged)
    // Whether ActivityWatch answered the last question.
    Q_PROPERTY(bool tracked READ tracked NOTIFY changed)
    // The sizes of the GTD lists, and the waiting todos past their follow-up date.
    Q_PROPERTY(int inboxCount READ inboxCount NOTIFY changed)
    Q_PROPERTY(int nextCount READ nextCount NOTIFY changed)
    Q_PROPERTY(int waitingCount READ waitingCount NOTIFY changed)
    Q_PROPERTY(int waitingPastCount READ waitingPastCount NOTIFY changed)
    Q_PROPERTY(int somedayCount READ somedayCount NOTIFY changed)
    // The project asked for, without its "+". If the file has no such project, the model shows
    // the first project.
    Q_PROPERTY(QString project READ project WRITE setProject NOTIFY projectChanged)
    // Every project of the file, in the order they first appear.
    Q_PROPERTY(QStringList projects READ projects NOTIFY changed)
    // The project shown; empty if the file has no projects.
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // One map per milestone: number, title, done, and steps (a list of maps: number, title, done).
    Q_PROPERTY(QVariantList milestones READ milestones NOTIFY changed)
    // The index in milestones of the first open milestone, or -1.
    Q_PROPERTY(int current READ current NOTIFY changed)

  public:
    explicit ProjectModel(QObject *parent = nullptr);

    [[nodiscard]] TodoModel *todos() const { return m_todos; }
    void setTodos(TodoModel *todos);
    [[nodiscard]] QString project() const { return m_project; }
    void setProject(const QString &project);
    [[nodiscard]] QStringList projects() const { return m_projects; }
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] QVariantList milestones() const { return m_milestones; }
    [[nodiscard]] int current() const { return m_current; }
    [[nodiscard]] DeadlineModel *deadlines() const { return m_deadlines; }
    void setDeadlines(DeadlineModel *deadlines);
    [[nodiscard]] QVariantList cards() const { return m_cards; }
    [[nodiscard]] bool trackTime() const { return m_trackTime; }
    void setTrackTime(bool trackTime);
    [[nodiscard]] bool tracked() const { return m_trackTime && m_activity.reachable(); }
    [[nodiscard]] int inboxCount() const { return m_inbox; }
    [[nodiscard]] int nextCount() const { return m_next; }
    [[nodiscard]] int waitingCount() const { return m_waiting; }
    [[nodiscard]] int waitingPastCount() const { return m_waitingPast; }
    [[nodiscard]] int somedayCount() const { return m_someday; }

    // Renames a project in todo.txt and ddl.txt. Returns false, changing nothing, if the new name
    // is empty, has a space or a "+", or is the old one.
    Q_INVOKABLE bool rename(const QString &from, const QString &to);

  Q_SIGNALS:
    void todosChanged();
    void deadlinesChanged();
    void trackTimeChanged();
    void projectChanged();
    void changed();

  private:
    void refresh();
    void refreshCards(const TodoList &list);
    void fetchTime();

    QPointer<TodoModel> m_todos;
    QPointer<DeadlineModel> m_deadlines;
    QVariantList m_cards;
    bool m_trackTime = false;
    ActivityWatch m_activity;
    QTimer m_timeClock;
    int m_inbox = 0;
    int m_next = 0;
    int m_waiting = 0;
    int m_waitingPast = 0;
    int m_someday = 0;
    QString m_project;
    QStringList m_projects;
    QString m_name;
    QVariantList m_milestones;
    int m_current = -1;
};

} // namespace topdo
