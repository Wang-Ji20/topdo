#pragma once

#include "activitywatch.h"
#include "akonadicalendar.h"

#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

namespace topdo {

// Today's events for the today column and the badge, from the KDE calendar, and how the day
// really went, from ActivityWatch, with a clock that moves `now` on. See
// docs/design/project-today.md and docs/design/activity.md.
class TodayModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // One map per event, in sortedDay() order: title, start, end (QDateTime) and allDay.
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)
    Q_PROPERTY(QDateTime now READ now NOTIFY changed)
    // The index in events of nextEvent(), or -1.
    Q_PROPERTY(int next READ next NOTIFY changed)
    // countdown() for the next event, or empty.
    Q_PROPERTY(QString countdown READ countdown NOTIFY changed)
    // Whether ActivityWatch answered the last query.
    Q_PROPERTY(bool tracked READ tracked NOTIFY changed)
    // One map per block of the day: app, title, start, end (QDateTime), active (seconds), and
    // lane (0 or 1) and shared, for blocks that overlap, and colour: the app's place in
    // appsInOrder(), which picks its colour.
    Q_PROPERTY(QVariantList activity READ activity NOTIFY changed)
    // One map per app, most time first: app, seconds and colour (as for activity; -1 for an app
    // without a block).
    Q_PROPERTY(QVariantList apps READ apps NOTIFY changed)
    // The seconds at the computer today, all apps together.
    Q_PROPERTY(qint64 activeSeconds READ activeSeconds NOTIFY changed)

  public:
    explicit TodayModel(QObject *parent = nullptr);

    [[nodiscard]] QVariantList events() const;
    [[nodiscard]] QDateTime now() const { return m_now; }
    [[nodiscard]] int next() const { return m_next; }
    [[nodiscard]] QString countdown() const;
    [[nodiscard]] bool tracked() const { return m_activityWatch.reachable(); }
    [[nodiscard]] QVariantList activity() const;
    [[nodiscard]] QVariantList apps() const;
    [[nodiscard]] qint64 activeSeconds() const;

  Q_SIGNALS:
    void changed();

  private:
    void findNext();
    void reload();
    void tick();
    void summarise();

    AkonadiCalendar m_calendar;
    ActivityWatch m_activityWatch;
    QList<ActivityBlock> m_blocks;
    QList<AppTime> m_apps;
    QStringList m_appOrder; // appsInOrder() of m_blocks
    QTimer m_clock;
    QDateTime m_now;
    QList<Event> m_events;
    int m_next = -1;
};

} // namespace topdo
