#pragma once

#include "activitysource.h"
#include "calendar.h"

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

namespace topdo {

// Today's events for the today column and the badge, from the KDE calendar, and how the day
// really went, from ActivityWatch, with a clock that moves `now` on. The open column shows any
// day: the shown day, with its month and the week after it. Days reach QML as "yyyy-MM-dd" keys,
// since a QDate becomes a JavaScript Date at UTC midnight, the day before west of Greenwich. See
// docs/design/project-today.md, docs/design/activity.md and docs/design/calendar.md.
class TodayModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // Today's events, one map per event, in sortedDay() order: title, start, end (QDateTime),
    // allDay, location, calendar and colour ("#rrggbb" or empty).
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)
    Q_PROPERTY(QDateTime now READ now NOTIFY changed)
    // The index in events of nextEvent(), or -1.
    Q_PROPERTY(int next READ next NOTIFY changed)
    // next, if that event isNear(): the one the column leads with; or -1.
    Q_PROPERTY(int near READ near NOTIFY changed)
    // countdown() for the next event, or empty.
    Q_PROPERTY(QString countdown READ countdown NOTIFY changed)
    // The first timed event of the 6 days after today, as in events, with `day`, a dayLabel(); or
    // an empty map.
    Q_PROPERTY(QVariantMap later READ later NOTIFY changed)

    // The shown day: its key, its midnight, and whether it is today.
    Q_PROPERTY(QString shownKey READ shownKey NOTIFY changed)
    Q_PROPERTY(QDateTime shownStart READ shownStart NOTIFY changed)
    Q_PROPERTY(bool shownIsToday READ shownIsToday NOTIFY changed)
    // The shown day's events, as in events.
    Q_PROPERTY(QVariantList shownEvents READ shownEvents NOTIFY changed)
    // The shown day's foldedTimeline(): one map per stretch: from, to (hours) and free.
    Q_PROPERTY(QVariantList stretches READ stretches NOTIFY changed)
    // The shown day's month: its name, "November 2026", and monthGrid(), one map per day: key,
    // day (of the month), inMonth, today, shown, and busy (it has events).
    Q_PROPERTY(QString monthName READ monthName NOTIFY changed)
    Q_PROPERTY(QVariantList month READ month NOTIFY changed)
    // The shown day and the 6 after it, one map per day: key, label ("Thu 26"), relative
    // ("today", "tomorrow", "yesterday" or empty) and events (as in events).
    Q_PROPERTY(QVariantList agenda READ agenda NOTIFY changed)

    // Whether ActivityWatch answered the last query.
    Q_PROPERTY(bool tracked READ tracked NOTIFY changed)
    // The shown day's activity, empty for a day after today. One map per block of the day: app,
    // title, start, end (QDateTime), active (seconds), and lane (0 or 1) and shared, for blocks
    // that overlap, and colour: the app's place in appsInOrder(), which picks its colour.
    Q_PROPERTY(QVariantList activity READ activity NOTIFY changed)
    // One map per app, most time first: app, seconds and colour (as for activity; -1 for an app
    // without a block).
    Q_PROPERTY(QVariantList apps READ apps NOTIFY changed)
    // The timer's pieces on the shown day (TimerModel.busy): maps with start and end in minutes
    // since its midnight. Their hours are busy in the folded timeline, as events and blocks are.
    Q_PROPERTY(QVariantList sessions READ sessions WRITE setSessions NOTIFY changed)
    // The seconds at the computer today, all apps together.
    Q_PROPERTY(qint64 activeSeconds READ activeSeconds NOTIFY changed)
    // Folder holding synced phone/YYYY-MM-DD.txt files on the desktop; empty on Android.
    Q_PROPERTY(QString phoneDir READ phoneDir WRITE setPhoneDir NOTIFY changed)
    // The shown day's synced phone blocks, app times and total seconds (desktop only).
    Q_PROPERTY(QVariantList phoneActivity READ phoneActivity NOTIFY changed)
    Q_PROPERTY(QVariantList phoneApps READ phoneApps NOTIFY changed)
    Q_PROPERTY(qint64 phoneSeconds READ phoneSeconds NOTIFY changed)

  public:
    explicit TodayModel(QObject *parent = nullptr);

    [[nodiscard]] QVariantList events() const;
    [[nodiscard]] QDateTime now() const { return m_now; }
    [[nodiscard]] int next() const { return m_next; }
    [[nodiscard]] int near() const;
    [[nodiscard]] QString countdown() const;
    [[nodiscard]] QVariantMap later() const { return m_later; }
    [[nodiscard]] QString shownKey() const;
    [[nodiscard]] QDateTime shownStart() const { return {m_shown, QTime(0, 0)}; }
    [[nodiscard]] bool shownIsToday() const { return m_shown == m_now.date(); }
    [[nodiscard]] QVariantList shownEvents() const;
    [[nodiscard]] QVariantList stretches() const;
    [[nodiscard]] QString monthName() const;
    [[nodiscard]] QVariantList month() const;
    [[nodiscard]] QVariantList agenda() const;
    [[nodiscard]] bool tracked() const { return m_activity.reachable(); }
    [[nodiscard]] QVariantList activity() const;
    [[nodiscard]] QVariantList apps() const;
    [[nodiscard]] qint64 activeSeconds() const;
    [[nodiscard]] QString phoneDir() const { return m_phoneDir; }
    void setPhoneDir(const QString &dir);
    [[nodiscard]] QVariantList phoneActivity() const;
    [[nodiscard]] QVariantList phoneApps() const;
    [[nodiscard]] qint64 phoneSeconds() const;
    [[nodiscard]] QVariantList sessions() const { return m_sessions; }
    void setSessions(const QVariantList &sessions);

    // Shows the day of a "yyyy-MM-dd" key, `days` after the shown one, or today.
    Q_INVOKABLE void showDay(const QString &key);
    Q_INVOKABLE void stepDay(int days);
    Q_INVOKABLE void showToday();

  Q_SIGNALS:
    void changed();

  private:
    void findNext();
    void reload();
    void loadShown();
    [[nodiscard]] QVariantMap firstLater() const;
    void fetchActivity();
    void loadPhoneActivity();
    void watchPhone();
    void tick();
    void summarise();

    Calendar m_calendar;
    ActivitySource m_activity;
    QList<ActivityBlock> m_blocks;
    QList<AppTime> m_apps;
    QStringList m_appOrder; // appsInOrder() of m_blocks
    QString m_phoneDir;
    QFileSystemWatcher m_phoneWatcher;
    QList<ActivityBlock> m_phoneBlocks;
    QList<AppTime> m_phoneApps;
    QStringList m_phoneAppOrder;
    QTimer m_clock;
    QDateTime m_now;
    QList<Event> m_events;
    int m_next = -1;
    QVariantMap m_later;
    QDate m_shown;
    QList<Event> m_shownEvents;
    QList<QList<Event>> m_agenda; // the events of the shown day and the 6 after it
    QList<bool> m_monthBusy;      // per day of monthGrid(m_shown)
    QVariantList m_sessions;
};

} // namespace topdo
