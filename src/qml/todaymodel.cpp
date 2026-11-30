#include "todaymodel.h"
#include "store.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>

#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

// Often enough for a countdown in minutes.
constexpr auto ClockInterval = 30s;
// The agenda: the shown day and the days after it; `later` looks as far ahead.
constexpr int AgendaDays = 7;

QVariantMap eventMap(const Event &event) {
    return {
        {QStringLiteral("title"), event.title},
        {QStringLiteral("start"), event.start},
        {QStringLiteral("end"), event.end},
        {QStringLiteral("allDay"), event.allDay},
        {QStringLiteral("location"), event.location},
        {QStringLiteral("calendar"), event.calendar},
        {QStringLiteral("colour"), event.colour},
    };
}

QVariantList eventMaps(const QList<Event> &events) {
    QVariantList maps;
    for (const Event &event : events) {
        maps.append(eventMap(event));
    }
    return maps;
}

QString keyOf(QDate day) { return day.toString(Qt::ISODate); }

// "today", "tomorrow", "yesterday", or empty for another day.
QString relativeDay(QDate day, QDate today) {
    switch (today.daysTo(day)) {
    case 0:
        return QStringLiteral("today");
    case 1:
        return QStringLiteral("tomorrow");
    case -1:
        return QStringLiteral("yesterday");
    default:
        return {};
    }
}

// The busy parts of a day: its timed events, its blocks, and now if it is today.
QList<Busy> busyParts(const QList<Event> &events,
                      const QList<ActivityBlock> &blocks,
                      QDate day,
                      const QDateTime &now) {
    QList<Busy> busy;
    for (const Event &event : events) {
        if (!event.allDay) {
            busy.append(busyOn(event.start, event.end, day));
        }
    }
    for (const ActivityBlock &block : blocks) {
        busy.append(busyOn(block.start.toLocalTime(), block.end.toLocalTime(), day));
    }
    if (now.date() == day) {
        busy.append(busyOn(now, now, day));
    }
    return busy;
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

TodayModel::TodayModel(QObject *parent)
    : QObject(parent),
#ifndef Q_OS_ANDROID
      m_phoneDir(defaultPhoneDir()),
#endif
      m_now(QDateTime::currentDateTime()),
      m_shown(m_now.date()) {
    connect(&m_calendar, &Calendar::changed, this, &TodayModel::reload);
    connect(&m_activity, &ActivitySource::changed, this, &TodayModel::summarise);
    connect(&m_clock, &QTimer::timeout, this, &TodayModel::tick);
    connect(&m_phoneWatcher,
            &QFileSystemWatcher::directoryChanged,
            this,
            &TodayModel::loadPhoneActivity);
    connect(
        &m_phoneWatcher, &QFileSystemWatcher::fileChanged, this, &TodayModel::loadPhoneActivity);
    m_clock.start(ClockInterval);
    reload();
    fetchActivity();
    loadPhoneActivity();
}

QVariantList TodayModel::events() const { return eventMaps(m_events); }

QString TodayModel::shownKey() const { return keyOf(m_shown); }

QVariantList TodayModel::shownEvents() const { return eventMaps(m_shownEvents); }

void TodayModel::setSessions(const QVariantList &sessions) {
    if (sessions == m_sessions) {
        return;
    }
    m_sessions = sessions;
    Q_EMIT changed();
}

QVariantList TodayModel::stretches() const {
    QList<ActivityBlock> allBlocks = m_blocks;
    allBlocks.append(m_phoneBlocks);
    QList<Busy> busy = busyParts(m_shownEvents, allBlocks, m_shown, m_now);
    for (const QVariant &session : m_sessions) {
        const QVariantMap piece = session.toMap();
        constexpr double MinutesPerHour = 60;
        busy.append({
            .from = piece.value(QStringLiteral("start")).toInt() / MinutesPerHour,
            .to = piece.value(QStringLiteral("end")).toInt() / MinutesPerHour,
        });
    }
    QVariantList stretches;
    for (const Stretch &stretch : foldedTimeline(busy)) {
        stretches.append(QVariantMap{
            {QStringLiteral("from"), stretch.from},
            {QStringLiteral("to"), stretch.to},
            {QStringLiteral("free"), stretch.free},
        });
    }
    return stretches;
}

QString TodayModel::monthName() const {
    return QLocale().toString(m_shown, QStringLiteral("MMMM yyyy"));
}

QVariantList TodayModel::month() const {
    const QList<QDate> days = monthGrid(m_shown);
    QVariantList month;
    for (qsizetype i = 0; i < days.size(); ++i) {
        const QDate day = days.at(i);
        month.append(QVariantMap{
            {QStringLiteral("key"), keyOf(day)},
            {QStringLiteral("day"), day.day()},
            {QStringLiteral("inMonth"), day.month() == m_shown.month()},
            {QStringLiteral("today"), day == m_now.date()},
            {QStringLiteral("shown"), day == m_shown},
            {QStringLiteral("busy"), m_monthBusy.value(i)},
        });
    }
    return month;
}

QVariantList TodayModel::agenda() const {
    QVariantList agenda;
    for (qsizetype i = 0; i < m_agenda.size(); ++i) {
        const QDate day = m_shown.addDays(i);
        agenda.append(QVariantMap{
            {QStringLiteral("key"), keyOf(day)},
            {QStringLiteral("label"), QLocale().toString(day, QStringLiteral("ddd d"))},
            {QStringLiteral("relative"), relativeDay(day, m_now.date())},
            {QStringLiteral("events"), eventMaps(m_agenda.at(i))},
        });
    }
    return agenda;
}

void TodayModel::showDay(const QString &key) {
    const QDate day = QDate::fromString(key, Qt::ISODate);
    if (!day.isValid() || day == m_shown) {
        return;
    }
    m_shown = day;
    loadShown();
    fetchActivity();
    loadPhoneActivity();
    Q_EMIT changed();
}

void TodayModel::stepDay(int days) { showDay(keyOf(m_shown.addDays(days))); }

void TodayModel::showToday() { showDay(keyOf(m_now.date())); }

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

void TodayModel::setPhoneDir(const QString &dir) {
    if (dir == m_phoneDir) {
        return;
    }
    m_phoneDir = dir;
    loadPhoneActivity();
}

QVariantList TodayModel::phoneActivity() const {
    QVariantList blocks;
    for (const ActivityBlock &block : m_phoneBlocks) {
        blocks.append(blockMap(block, static_cast<int>(m_phoneAppOrder.indexOf(block.app))));
    }
    return blocks;
}

QVariantList TodayModel::phoneApps() const {
    QVariantList apps;
    for (const AppTime &time : m_phoneApps) {
        apps.append(appMap(time, static_cast<int>(m_phoneAppOrder.indexOf(time.app))));
    }
    return apps;
}

qint64 TodayModel::phoneSeconds() const {
    qint64 total = 0;
    for (const AppTime &time : m_phoneApps) {
        total += time.seconds;
    }
    return total;
}

void TodayModel::watchPhone() {
    if (m_phoneDir.isEmpty()) {
        return;
    }
    if (!m_phoneWatcher.directories().contains(m_phoneDir) && QFileInfo::exists(m_phoneDir)) {
        m_phoneWatcher.addPath(m_phoneDir);
    }
    const QString file = phoneFilePath(m_phoneDir, m_shown);
    if (!m_phoneWatcher.files().contains(file) && QFileInfo::exists(file)) {
        m_phoneWatcher.addPath(file);
    }
}

void TodayModel::loadPhoneActivity() {
    watchPhone();
    m_phoneBlocks.clear();
    m_phoneApps.clear();
    m_phoneAppOrder.clear();
    if (!m_phoneDir.isEmpty() && m_shown <= m_now.date()) {
        QFile file(phoneFilePath(m_phoneDir, m_shown));
        if (file.open(QIODevice::ReadOnly)) {
            const QList<Span> spans = parsePhoneDay(QString::fromUtf8(file.readAll()), m_shown);
            m_phoneBlocks = activityBlocks(spans, m_shown);
            m_phoneApps = appTimes(spans, m_shown);
            m_phoneAppOrder = appsInOrder(m_phoneBlocks);
        }
    }
    Q_EMIT changed();
}

int TodayModel::near() const {
    return m_next >= 0 && isNear(m_events.at(m_next), m_now) ? m_next : -1;
}

QString TodayModel::countdown() const {
    return m_next < 0 ? QString() : topdo::countdown(m_events.at(m_next), m_now);
}

void TodayModel::findNext() {
    const std::optional<qsizetype> next = nextEvent(m_events, m_now);
    m_next = next ? static_cast<int>(*next) : -1;
    Q_EMIT changed();
}

// The first timed event of the days after today, with its day.
QVariantMap TodayModel::firstLater() const {
    const QDate today = m_now.date();
    for (int days = 1; days < AgendaDays; ++days) {
        const QDate day = today.addDays(days);
        for (const Event &event : m_calendar.eventsOn(day)) {
            if (!event.allDay && event.start.date() == day) {
                QVariantMap later = eventMap(event);
                later.insert(QStringLiteral("day"), relativeDay(day, today));
                later.insert(QStringLiteral("dayLabel"),
                             QLocale().toString(day, QStringLiteral("ddd")));
                return later;
            }
        }
    }
    return {};
}

void TodayModel::reload() {
    m_events = m_calendar.eventsOn(m_now.date());
    m_later = firstLater();
    loadShown();
    findNext();
}

// The events of the shown day, its week and its month.
void TodayModel::loadShown() {
    m_shownEvents = m_calendar.eventsOn(m_shown);
    m_agenda.clear();
    for (int i = 0; i < AgendaDays; ++i) {
        m_agenda.append(i == 0 ? m_shownEvents : m_calendar.eventsOn(m_shown.addDays(i)));
    }
    m_monthBusy.clear();
    for (const QDate day : monthGrid(m_shown)) {
        m_monthBusy.append(!m_calendar.eventsOn(day).isEmpty());
    }
}

// Asks ActivityWatch for the shown day; a day after today has no activity yet.
void TodayModel::fetchActivity() {
    if (m_shown > m_now.date()) {
        m_blocks.clear();
        m_apps.clear();
        m_appOrder.clear();
        return;
    }
    m_activity.fetch(m_shown);
}

void TodayModel::summarise() {
    if (m_activity.day() != m_shown) {
        return; // the answer for a day shown before
    }
    m_blocks = activityBlocks(m_activity.spans(), m_shown);
    m_apps = appTimes(m_activity.spans(), m_shown);
    m_appOrder = appsInOrder(m_blocks);
    Q_EMIT changed();
}

// Moves the clock on and asks ActivityWatch again about today; a new day loads its events.
void TodayModel::tick() {
    const QDate before = m_now.date();
    m_now = QDateTime::currentDateTime();
    if (m_shown == m_now.date()) {
        fetchActivity();
    }
    if (m_now.date() != before) {
        reload();
        return;
    }
    findNext();
}

} // namespace topdo
