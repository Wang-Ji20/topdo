#include "projectmodel.h"
#include "edits.h"
#include "gtd.h"
#include "store.h"

#include <QDate>
#include <QFileInfo>

#include <algorithm>
#include <chrono>

namespace topdo {

namespace {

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

QVariantMap cardOf(const TodoList &list,
                   qsizetype section,
                   const DeadlineModel *deadlines,
                   const QList<Outcome> &outcomes,
                   QDate today) {
    const QString name = list.sections.at(section).title;
    const Progress progress = progressOf(list, section);
    const std::optional<qsizetype> next = nextActionOf(list, section, today);
    const std::optional<qsizetype> later = firstLaterOf(list, section, today);
    const QDate laterStart = later ? list.todos.at(*later).start.value_or(QDate()) : QDate();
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
        {QStringLiteral("later"), later ? list.todos.at(*later).title : QString()},
        {QStringLiteral("laterStart"), laterStart},
        {QStringLiteral("stalled"), isStalled(list, section, today)},
        {QStringLiteral("deadline"), deadline},
        {QStringLiteral("pace"), pace},
        {QStringLiteral("outcome"), outcomeOf(outcomes, name).value_or(QString())},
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

} // namespace

ProjectModel::ProjectModel(QObject *parent)
    : QObject(parent),
      m_reviewPath(defaultReviewFile()),
      m_lastReview(loadReviewDate(m_reviewPath)),
      m_outcomesPath(projectsFilePath(configuredDir(defaultConfigFile()))) {
    connect(&m_activity, &ActivitySource::changed, this, &ProjectModel::refresh);
    connect(&m_timeClock, &QTimer::timeout, this, &ProjectModel::fetchTime);
    connect(
        &m_outcomesWatcher, &QFileSystemWatcher::fileChanged, this, &ProjectModel::loadOutcomes);
    connect(&m_outcomesWatcher,
            &QFileSystemWatcher::directoryChanged,
            this,
            &ProjectModel::loadOutcomes);
    loadOutcomes();
}

void ProjectModel::setOutcomesPath(const QString &path) {
    if (path == m_outcomesPath) {
        return;
    }
    m_outcomesPath = path;
    Q_EMIT outcomesPathChanged();
    loadOutcomes();
}

// Reads projects.txt; a file that can't be read keeps the outcomes shown, as the other models do.
void ProjectModel::loadOutcomes() {
    watchOutcomes();
    const std::expected<Document, QString> document = load(m_outcomesPath);
    if (!document) {
        return;
    }
    const QList<Outcome> outcomes = findOutcomes(*document);
    if (outcomes == m_outcomes) {
        return;
    }
    m_outcomes = outcomes;
    refresh();
}

// An atomic save replaces the file, which ends the watch on the old one; the folder's watch sees
// the new one arrive.
void ProjectModel::watchOutcomes() {
    const QString dir = QFileInfo(m_outcomesPath).absolutePath();
    if (!m_outcomesWatcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_outcomesWatcher.addPath(dir);
    }
    if (!m_outcomesWatcher.files().contains(m_outcomesPath) && QFileInfo::exists(m_outcomesPath)) {
        m_outcomesWatcher.addPath(m_outcomesPath);
    }
}

bool ProjectModel::updateOutcomes(const std::function<Document(const Document &)> &change) {
    const std::expected<Document, QString> edited = topdo::update(m_outcomesPath, change);
    if (!edited) {
        return false;
    }
    m_outcomes = findOutcomes(*edited);
    watchOutcomes();
    refresh();
    return true;
}

QString ProjectModel::outcome(const QString &project) const {
    return outcomeOf(m_outcomes, project).value_or(QString());
}

bool ProjectModel::setOutcome(const QString &project, const QString &text) {
    if (outcome(project) == text.trimmed()) {
        return true; // nothing to write, and no file to create
    }
    return updateOutcomes([&project, &text](const Document &document) {
        return topdo::setOutcome(document, project, text);
    });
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

void ProjectModel::setReviewPath(const QString &path) {
    if (path == m_reviewPath) {
        return;
    }
    m_reviewPath = path;
    m_lastReview = loadReviewDate(path);
    Q_EMIT reviewChanged();
}

QString ProjectModel::lastReview() const {
    return m_lastReview ? m_lastReview->toString(Qt::ISODate) : QString();
}

int ProjectModel::reviewDays() const {
    return m_lastReview ? static_cast<int>(m_lastReview->daysTo(QDate::currentDate())) : -1;
}

void ProjectModel::markReviewed() {
    const QDate today = QDate::currentDate();
    if (!saveReviewDate(m_reviewPath, today)) {
        return; // the date stays as it was; the review shows it
    }
    m_lastReview = today;
    Q_EMIT reviewChanged();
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
    if (!outcome(from).isEmpty()) {
        updateOutcomes([&from, &to](const Document &document) {
            return topdo::renameProject(document, from, to);
        });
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
        if (std::ranges::any_of(list.todos, isOpen) && !isSomedayProject(list, section, today)) {
            QVariantMap card = cardOf(list, section, m_deadlines, m_outcomes, today);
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
    m_inbox = static_cast<int>(inboxTodos(list, today).size());
    m_next = static_cast<int>(nextActions(list, today).size());
    m_waiting = static_cast<int>(waiting.size());
    m_waitingPast = static_cast<int>(std::ranges::count_if(waiting, isPast));
    m_someday = static_cast<int>(somedayTodos(list, today).size());
    m_stalled.clear();
    for (qsizetype section = 1; section < list.sections.size(); ++section) {
        if (isStalled(list, section, today)) {
            m_stalled.append(list.sections.at(section).title);
        }
    }
}

void ProjectModel::refresh() {
    refreshCards(m_todos ? m_todos->list() : TodoList{});
    Q_EMIT changed();
}

} // namespace topdo
