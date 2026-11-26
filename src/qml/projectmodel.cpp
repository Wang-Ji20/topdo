#include "projectmodel.h"
#include "gtd.h"
#include "query.h"

#include <QDate>

#include <algorithm>
#include <chrono>

namespace topdo {

namespace {

QVariantMap todoMap(const TodoList &list, qsizetype todo) {
    const Todo &item = list.todos.at(todo);
    return {
        {QStringLiteral("number"), static_cast<int>(todo + 1)},
        {QStringLiteral("title"), item.title},
        {QStringLiteral("done"), item.done},
    };
}

QVariantMap milestoneMap(const TodoList &list, qsizetype todo) {
    QVariantList steps;
    for (const qsizetype step : subtasksOf(list, todo)) {
        steps.append(todoMap(list, step));
    }
    QVariantMap milestone = todoMap(list, todo);
    milestone.insert(QStringLiteral("steps"), steps);
    return milestone;
}

using namespace std::chrono_literals;

// How often to ask ActivityWatch for the week's time per project.
constexpr auto TimeInterval = 5min;

// The weeks of done todos a card shows.
constexpr int CardWeeks = 8;

// The nearest upcoming deadline that names a project, as DeadlineModel::upcoming() gives it, or
// an empty map.
QVariantMap deadlineOf(const DeadlineModel *deadlines, const QString &project) {
    if (deadlines == nullptr) {
        return {};
    }
    for (const QVariant &each : deadlines->upcoming()) {
        const QVariantMap deadline = each.toMap();
        if (deadline.value(QStringLiteral("projects")).toStringList().contains(project)) {
            return {
                {QStringLiteral("title"), deadline.value(QStringLiteral("title"))},
                {QStringLiteral("days"), deadline.value(QStringLiteral("days"))},
            };
        }
    }
    return {};
}

QVariantList weeksOf(const TodoList &list, qsizetype section, QDate today) {
    QVariantList weeks;
    for (const int count : doneWeeksOf(list, section, today, CardWeeks)) {
        weeks.append(count);
    }
    return weeks;
}

QStringList withAt(const QStringList &contexts) {
    QStringList tags;
    for (const QString &context : contexts) {
        tags.append(u'@' + context);
    }
    return tags;
}

QVariantMap
cardOf(const TodoList &list, qsizetype section, const DeadlineModel *deadlines, QDate today) {
    const QString name = list.sections.at(section).title;
    const Progress progress = progressOf(list, section);
    const std::optional<qsizetype> next = nextActionOf(list, section);
    const QVariantMap deadline = deadlineOf(deadlines, name);
    const int open = progress.total - progress.done;
    const int days = deadline.value(QStringLiteral("days")).toInt();
    const double pace = deadline.isEmpty() ? 0 : static_cast<double>(open) / std::max(1, days);
    const int lastDone =
        progress.lastDone ? static_cast<int>(progress.lastDone->daysTo(today)) : -1;
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("done"), progress.done},
        {QStringLiteral("total"), progress.total},
        {QStringLiteral("lastDone"), lastDone},
        {QStringLiteral("weeks"), weeksOf(list, section, today)},
        {QStringLiteral("next"), next ? list.todos.at(*next).title : QString()},
        {QStringLiteral("nextTags"), next ? withAt(list.todos.at(*next).contexts) : QStringList()},
        {QStringLiteral("stalled"), isStalled(list, section)},
        {QStringLiteral("deadline"), deadline},
        {QStringLiteral("pace"), pace},
    };
}

// Adds the time spent on a card's project today and this week, from the week's spans.
void addTime(QVariantMap &card, const QList<Span> &spans, QDate today) {
    const QString name = card.value(QStringLiteral("name")).toString();
    const QDateTime midnight(today, QTime(0, 0));
    const QDateTime monday = midnight.addDays(1 - today.dayOfWeek());
    const QDateTime now = QDateTime::currentDateTime();
    card.insert(QStringLiteral("todaySeconds"), secondsNaming(spans, name, midnight, now));
    card.insert(QStringLiteral("weekSeconds"), secondsNaming(spans, name, monday, now));
}

// Cards with a deadline first, the nearest first; then the latest progress first.
bool comesFirst(const QVariant &a, const QVariant &b) {
    const QVariantMap left = a.toMap();
    const QVariantMap right = b.toMap();
    const QVariantMap leftDeadline = left.value(QStringLiteral("deadline")).toMap();
    const QVariantMap rightDeadline = right.value(QStringLiteral("deadline")).toMap();
    if (leftDeadline.isEmpty() != rightDeadline.isEmpty()) {
        return !leftDeadline.isEmpty();
    }
    if (!leftDeadline.isEmpty()) {
        return leftDeadline.value(QStringLiteral("days")).toInt() <
               rightDeadline.value(QStringLiteral("days")).toInt();
    }
    // Days since the last progress, none (-1) last.
    const auto since = [](const QVariantMap &card) {
        const int days = card.value(QStringLiteral("lastDone")).toInt();
        return days < 0 ? std::numeric_limits<int>::max() : days;
    };
    return since(left) < since(right);
}

// The section to show: the asked-for project, else the first project, else none (-1).
qsizetype shownSection(const TodoList &list, const QString &project) {
    for (qsizetype i = 1; i < list.sections.size(); ++i) {
        if (list.sections.at(i).title == project) {
            return i;
        }
    }
    return list.sections.size() > 1 ? 1 : -1;
}

} // namespace

ProjectModel::ProjectModel(QObject *parent) : QObject(parent) {
    connect(&m_activity, &ActivityWatch::changed, this, &ProjectModel::refresh);
    connect(&m_timeClock, &QTimer::timeout, this, &ProjectModel::fetchTime);
}

void ProjectModel::setTrackTime(bool trackTime) {
    if (trackTime == m_trackTime) {
        return;
    }
    m_trackTime = trackTime;
    if (m_trackTime) {
        m_timeClock.start(TimeInterval);
        fetchTime();
    } else {
        m_timeClock.stop();
    }
    Q_EMIT trackTimeChanged();
    refresh();
}

// Asks for this week's records, from Monday to today.
void ProjectModel::fetchTime() {
    const QDate today = QDate::currentDate();
    m_activity.fetch(today.addDays(1 - today.dayOfWeek()), today.dayOfWeek());
}

void ProjectModel::setTodos(TodoModel *todos) {
    if (todos == m_todos) {
        return;
    }
    if (m_todos) {
        disconnect(m_todos, nullptr, this, nullptr);
    }
    m_todos = todos;
    if (m_todos) {
        connect(m_todos, &TodoModel::todosChanged, this, &ProjectModel::refresh);
    }
    Q_EMIT todosChanged();
    refresh();
}

void ProjectModel::setDeadlines(DeadlineModel *deadlines) {
    if (deadlines == m_deadlines) {
        return;
    }
    if (m_deadlines) {
        disconnect(m_deadlines, nullptr, this, nullptr);
    }
    m_deadlines = deadlines;
    if (m_deadlines) {
        connect(m_deadlines, &DeadlineModel::deadlinesChanged, this, &ProjectModel::refresh);
    }
    Q_EMIT deadlinesChanged();
    refresh();
}

bool ProjectModel::rename(const QString &from, const QString &to) {
    const bool valid = !to.isEmpty() && !to.contains(u' ') && !to.startsWith(u'+') && to != from;
    if (!valid || !m_todos) {
        return false;
    }
    m_todos->renameProject(from, to);
    if (m_deadlines) {
        m_deadlines->renameProject(from, to);
    }
    if (m_project == from) {
        setProject(to);
    }
    return true;
}

void ProjectModel::refreshCards(const TodoList &list) {
    const QDate today = QDate::currentDate();
    m_cards.clear();
    for (qsizetype section = 1; section < list.sections.size(); ++section) {
        const auto isOpen = [section](const Todo &todo) {
            return !todo.done && todo.section == section;
        };
        if (std::ranges::any_of(list.todos, isOpen) && !isSomedayProject(list, section)) {
            QVariantMap card = cardOf(list, section, m_deadlines, today);
            if (tracked()) {
                addTime(card, m_activity.spans(), today);
            }
            m_cards.append(card);
        }
    }
    std::ranges::stable_sort(m_cards, comesFirst);
    const QList<qsizetype> waiting = waitingTodos(list, today);
    const auto isPast = [&list, today](qsizetype todo) {
        const std::optional<QDate> followUp = list.todos.at(todo).followUp;
        return followUp && *followUp <= today;
    };
    m_inbox = static_cast<int>(inboxTodos(list).size());
    m_next = static_cast<int>(nextActions(list).size());
    m_waiting = static_cast<int>(waiting.size());
    m_waitingPast = static_cast<int>(std::ranges::count_if(waiting, isPast));
    m_someday = static_cast<int>(somedayTodos(list).size());
}

void ProjectModel::setProject(const QString &project) {
    if (project == m_project) {
        return;
    }
    m_project = project;
    Q_EMIT projectChanged();
    refresh();
}

void ProjectModel::refresh() {
    const TodoList list = m_todos ? m_todos->list() : TodoList{};
    m_projects.clear();
    for (qsizetype i = 1; i < list.sections.size(); ++i) {
        m_projects.append(list.sections.at(i).title);
    }
    const qsizetype section = shownSection(list, m_project);
    m_name = section < 0 ? QString() : list.sections.at(section).title;
    m_milestones.clear();
    m_current = -1;
    if (section >= 0) {
        for (const qsizetype todo : milestonesOf(list, section)) {
            if (m_current < 0 && !list.todos.at(todo).done) {
                m_current = static_cast<int>(m_milestones.size());
            }
            m_milestones.append(milestoneMap(list, todo));
        }
    }
    refreshCards(list);
    Q_EMIT changed();
}

} // namespace topdo
