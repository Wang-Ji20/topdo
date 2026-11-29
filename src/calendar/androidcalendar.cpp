#include "calendar.h"

#include <QCoreApplication>
#include <QJniObject>
#include <QPermissions>
#include <QTimer>

#include <chrono>

namespace topdo {

namespace {

// Enough for the open column's month grid and its seven-day agenda around the shown day.
constexpr int DaysBack = 42;
constexpr int DaysAhead = 49;
constexpr std::chrono::minutes Refresh(5);

// The visible calendars' events from `from` up to `to`, from CalendarReader.java.
QList<Event> readEvents(QDate from, QDate to) {
    const qint64 start = QDateTime(from, QTime(0, 0)).toMSecsSinceEpoch();
    const qint64 end = QDateTime(to, QTime(0, 0)).toMSecsSinceEpoch();
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject rows =
        QJniObject::callStaticObjectMethod("io/github/wangji20/topdo/CalendarReader",
                                           "rows",
                                           "(Landroid/content/Context;JJ)Ljava/lang/String;",
                                           context.object(),
                                           start,
                                           end);
    return calendarRows(rows.toString());
}

} // namespace

struct Calendar::Source {
    QList<Event> events;
    QTimer refresh;
};

Calendar::Calendar(QObject *parent) : QObject(parent), m_source(std::make_unique<Source>()) {
    const auto reload = [this] {
        const QDate today = QDate::currentDate();
        const QList<Event> events = readEvents(today.addDays(-DaysBack), today.addDays(DaysAhead));
        if (events != m_source->events) {
            m_source->events = events;
            Q_EMIT changed();
        }
    };
    m_source->refresh.setInterval(Refresh);
    connect(&m_source->refresh, &QTimer::timeout, this, reload);
    // Android asks the user once; without the permission the column shows no events.
    qApp->requestPermission(QCalendarPermission(), this, [this, reload](const QPermission &asked) {
        if (asked.status() == Qt::PermissionStatus::Granted) {
            reload();
            m_source->refresh.start();
        }
    });
}

Calendar::~Calendar() = default;

QList<Event> Calendar::eventsOn(QDate day) const {
    QList<Event> events;
    for (const Event &event : m_source->events) {
        if (happensOn(event, day)) {
            events.append(event);
        }
    }
    return sortedDay(events);
}

} // namespace topdo
