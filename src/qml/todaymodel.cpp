#include "todaymodel.h"

#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

// Often enough for a countdown in minutes.
constexpr auto ClockInterval = 30s;

QVariantMap eventMap(const Event &event) {
    return {
        {QStringLiteral("title"), event.title},
        {QStringLiteral("start"), event.start},
        {QStringLiteral("end"), event.end},
        {QStringLiteral("allDay"), event.allDay},
    };
}

// `colour` is the app's place in appsInOrder(), or -1 for an app without a block.
QVariantMap blockMap(const ActivityBlock &block, int colour) {
    return {
        {QStringLiteral("app"), block.app},
        {QStringLiteral("title"), block.title},
        {QStringLiteral("start"), block.start.toLocalTime()},
        {QStringLiteral("end"), block.end.toLocalTime()},
        {QStringLiteral("active"), block.activeSeconds},
        {QStringLiteral("lane"), block.lane},
        {QStringLiteral("shared"), block.shared},
        {QStringLiteral("colour"), colour},
    };
}

QVariantMap appMap(const AppTime &time, int colour) {
    return {
        {QStringLiteral("app"), time.app},
        {QStringLiteral("seconds"), time.seconds},
        {QStringLiteral("colour"), colour},
    };
}

} // namespace

TodayModel::TodayModel(QObject *parent) : QObject(parent), m_now(QDateTime::currentDateTime()) {
    connect(&m_calendar, &AkonadiCalendar::changed, this, &TodayModel::reload);
    connect(&m_activityWatch, &ActivityWatch::changed, this, &TodayModel::summarise);
    connect(&m_clock, &QTimer::timeout, this, &TodayModel::tick);
    m_clock.start(ClockInterval);
    reload();
    m_activityWatch.fetch(m_now.date());
}

QVariantList TodayModel::events() const {
    QVariantList events;
    for (const Event &event : m_events) {
        events.append(eventMap(event));
    }
    return events;
}

QVariantList TodayModel::activity() const {
    QVariantList blocks;
    for (const ActivityBlock &block : m_blocks) {
        blocks.append(blockMap(block, static_cast<int>(m_appOrder.indexOf(block.app))));
    }
    return blocks;
}

QVariantList TodayModel::apps() const {
    QVariantList apps;
    for (const AppTime &time : m_apps) {
        apps.append(appMap(time, static_cast<int>(m_appOrder.indexOf(time.app))));
    }
    return apps;
}

qint64 TodayModel::activeSeconds() const {
    qint64 total = 0;
    for (const AppTime &time : m_apps) {
        total += time.seconds;
    }
    return total;
}

QString TodayModel::countdown() const {
    return m_next < 0 ? QString() : topdo::countdown(m_events.at(m_next), m_now);
}

void TodayModel::findNext() {
    const std::optional<qsizetype> next = nextEvent(m_events, m_now);
    m_next = next ? static_cast<int>(*next) : -1;
    Q_EMIT changed();
}

void TodayModel::reload() {
    m_events = m_calendar.eventsOn(m_now.date());
    findNext();
}

void TodayModel::summarise() {
    m_blocks = activityBlocks(m_activityWatch.spans(), m_now.date());
    m_apps = appTimes(m_activityWatch.spans(), m_now.date());
    m_appOrder = appsInOrder(m_blocks);
    Q_EMIT changed();
}

// Moves the clock on and asks ActivityWatch again; a new day loads its events.
void TodayModel::tick() {
    const QDate before = m_now.date();
    m_now = QDateTime::currentDateTime();
    m_activityWatch.fetch(m_now.date());
    if (m_now.date() != before) {
        reload();
        return;
    }
    findNext();
}

} // namespace topdo
