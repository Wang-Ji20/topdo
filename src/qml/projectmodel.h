#pragma once

#include "activitysource.h"
#include "deadlinemodel.h"
#include "outcomes.h"
#include "todomodel.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <functional>

namespace topdo {

// The projects of the todo file for the panel's project column, after GTD: one card per active
// project, the sizes of the GTD lists, renaming a project, and the projects' outcomes in
// projects.txt, which it watches. See docs/design/gtd.md and docs/design/project-page.md.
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
    // nearest deadline first, then the latest progress. And outcome: the line of projects.txt, or
    // empty.
    Q_PROPERTY(QVariantList cards READ cards NOTIFY changed)
    // The projects' outcomes; by default projects.txt in the configured todo folder.
    Q_PROPERTY(
        QString outcomesPath READ outcomesPath WRITE setOutcomesPath NOTIFY outcomesPathChanged)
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
    // The stalled projects (isStalled()), for the weekly review.
    Q_PROPERTY(QStringList stalled READ stalled NOTIFY changed)
    // The review file; by default ~/.local/state/topdo/review. Tests set it.
    Q_PROPERTY(QString reviewPath READ reviewPath WRITE setReviewPath NOTIFY reviewChanged)
    // The day of the last weekly review as "yyyy-MM-dd", and the days since, or empty and -1.
    Q_PROPERTY(QString lastReview READ lastReview NOTIFY reviewChanged)
    Q_PROPERTY(int reviewDays READ reviewDays NOTIFY reviewChanged)

  public:
    explicit ProjectModel(QObject *parent = nullptr);

    [[nodiscard]] TodoModel *todos() const { return m_todos; }
    void setTodos(TodoModel *todos);
    [[nodiscard]] DeadlineModel *deadlines() const { return m_deadlines; }
    void setDeadlines(DeadlineModel *deadlines);
    [[nodiscard]] QVariantList cards() const { return m_cards; }
    [[nodiscard]] QString outcomesPath() const { return m_outcomesPath; }
    void setOutcomesPath(const QString &path);
    [[nodiscard]] bool trackTime() const { return m_trackTime; }
    void setTrackTime(bool trackTime);
    [[nodiscard]] bool tracked() const { return m_trackTime && m_activity.reachable(); }
    [[nodiscard]] int inboxCount() const { return m_inbox; }
    [[nodiscard]] int nextCount() const { return m_next; }
    [[nodiscard]] int waitingCount() const { return m_waiting; }
    [[nodiscard]] int waitingPastCount() const { return m_waitingPast; }
    [[nodiscard]] int somedayCount() const { return m_someday; }
    [[nodiscard]] QStringList stalled() const { return m_stalled; }
    [[nodiscard]] QString reviewPath() const { return m_reviewPath; }
    void setReviewPath(const QString &path);
    [[nodiscard]] QString lastReview() const;
    [[nodiscard]] int reviewDays() const;

    // Ctrl+Enter in the review: marks the weekly review done today.
    Q_INVOKABLE void markReviewed();

    // Renames a project in todo.txt, ddl.txt and projects.txt. Returns false, changing nothing, if
    // the new name is empty, has a space or a "+", or is the old one.
    Q_INVOKABLE bool rename(const QString &from, const QString &to);

    // A project's outcome, or empty; for a project without a card too.
    [[nodiscard]] Q_INVOKABLE QString outcome(const QString &project) const;
    // Writes a project's outcome; empty text removes it. See setOutcome() in outcomes.h. Returns
    // whether it reached the file.
    Q_INVOKABLE bool setOutcome(const QString &project, const QString &text);

  Q_SIGNALS:
    void todosChanged();
    void deadlinesChanged();
    void outcomesPathChanged();
    void trackTimeChanged();
    void reviewChanged();
    void changed();

  private:
    void refresh();
    void refreshCards(const TodoList &list);
    void fetchTime();
    void loadOutcomes();
    void watchOutcomes();
    bool updateOutcomes(const std::function<Document(const Document &)> &change);

    QPointer<TodoModel> m_todos;
    QPointer<DeadlineModel> m_deadlines;
    QVariantList m_cards;
    bool m_trackTime = false;
    ActivitySource m_activity;
    QTimer m_timeClock;
    int m_inbox = 0;
    int m_next = 0;
    int m_waiting = 0;
    int m_waitingPast = 0;
    int m_someday = 0;
    QStringList m_stalled;
    QString m_reviewPath;
    std::optional<QDate> m_lastReview;
    QString m_outcomesPath;
    QList<Outcome> m_outcomes;
    QFileSystemWatcher m_outcomesWatcher;
};

} // namespace topdo
