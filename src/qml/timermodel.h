#pragma once

#include "document.h"
#include "timelog.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

#include <functional>
#include <optional>

namespace topdo {

// The timer's sessions of time.txt: the running one for the badge and the project column, and the
// shown day's pieces as rows, for the today column's bands and its TIME section. Edits go through
// the store; the model watches the file. A session is addressed by its number: its place among
// the file's sessions, from 1. See docs/design/timer.md.
class TimerModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    // The timer's file; by default time.txt in the configured todo folder.
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    // The clock, to the minute. Setting it, as tests do, stops the clock.
    Q_PROPERTY(QDateTime now READ now WRITE setNow NOTIFY changed)
    // The shown day, as "yyyy-MM-dd"; today by default.
    Q_PROPERTY(QString day READ day WRITE setDay NOTIFY changed)

    // Today's ActivityWatch blocks (TodayModel.activity: maps with an end), or null without
    // ActivityWatch or while the today column shows another day: then nothing is offered.
    Q_PROPERTY(QVariant activity READ activity WRITE setActivity NOTIFY changed)
    // awaySince() of the running session, "12:10", or empty: where the timer was most likely
    // forgotten. See docs/design/timer.md, "A forgotten timer".
    Q_PROPERTY(QString awaySince READ awaySince NOTIFY changed)

    // The running session: its project and note, its start ("14:10"), its minutes so far, and
    // whether it has run for 4 hours or more, when the timer was most likely forgotten.
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(QString runningProject READ runningProject NOTIFY changed)
    Q_PROPERTY(QString runningNote READ runningNote NOTIFY changed)
    Q_PROPERTY(QString runningSince READ runningSince NOTIFY changed)
    Q_PROPERTY(int runningMinutes READ runningMinutes NOTIFY changed)
    Q_PROPERTY(bool overdue READ overdue NOTIFY changed)

    // The shown day's time per project, the most first: one map per project with project,
    // minutes and hue; and all of it together.
    Q_PROPERTY(QVariantList dayProjects READ dayProjects NOTIFY changed)
    Q_PROPERTY(int dayMinutes READ dayMinutes NOTIFY changed)
    // The time of every project with a session, by name: a map with today, week (from Monday),
    // all, weeks (the minutes of the last 8 weeks, this one last) and recent (its last 3 sessions,
    // the latest first, each a map: day ("Fri 27"), start, end ("09:30", "11:05" or empty while it
    // runs), minutes and note). A project without a session isn't in it: its card keeps the
    // ActivityWatch guess.
    Q_PROPERTY(QVariantMap projectTimes READ projectTimes NOTIFY changed)
    // The shown day's pieces as maps with start and end in minutes since its midnight: the hours
    // they make busy in the today column's folded timeline.
    Q_PROPERTY(QVariantList busy READ busy NOTIFY changed)
    // The lines that aren't sessions, as written (rule 6).
    Q_PROPERTY(QStringList unreadable READ unreadable NOTIFY changed)
    // The last failure to read or write the file, or empty.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

  public:
    enum Role {
        NumberRole = Qt::UserRole + 1,
        ProjectRole,
        NoteRole,
        StartRole,   // the piece's start in minutes since the shown day's midnight
        EndRole,     // its end, the same way
        MinutesRole, // its length
        RunningRole,
        OverlapsRole, // it shares time with another session
        LineRole,     // "09:30-11:05 +AidWalk note", for the input line to edit
        HueRole,      // projectHue()
        LaneRole,     // 0, or 1 for the later of two pieces over each other: side by side
    };
    Q_ENUM(Role)

    explicit TimerModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString path() const { return m_path; }
    void setPath(const QString &path);
    [[nodiscard]] QDateTime now() const { return m_now; }
    void setNow(const QDateTime &now);
    [[nodiscard]] QString day() const { return m_day.toString(Qt::ISODate); }
    void setDay(const QString &day);
    [[nodiscard]] QVariant activity() const { return m_activity; }
    void setActivity(const QVariant &activity);
    [[nodiscard]] QString awaySince() const;
    [[nodiscard]] bool running() const { return m_running.has_value(); }
    [[nodiscard]] QString runningProject() const;
    [[nodiscard]] QString runningNote() const;
    [[nodiscard]] QString runningSince() const;
    [[nodiscard]] int runningMinutes() const;
    [[nodiscard]] bool overdue() const;
    [[nodiscard]] QVariantList dayProjects() const;
    [[nodiscard]] int dayMinutes() const;
    [[nodiscard]] QVariantMap projectTimes() const { return m_projectTimes; }
    [[nodiscard]] QVariantList busy() const;
    [[nodiscard]] QStringList unreadable() const;
    [[nodiscard]] QString error() const { return m_error; }

    // Starts a timer on the project from now, stopping the running one.
    Q_INVOKABLE void start(const QString &project, const QString &note = {});
    Q_INVOKABLE void stop();
    // Stops the timer where the user left: Ctrl+Enter on the offer.
    Q_INVOKABLE void stopAtAway();
    // Stops the timer if it runs this project and note, otherwise starts it: Ctrl+S.
    Q_INVOKABLE void toggle(const QString &project, const QString &note = {});
    // Whether the running session is this project's, with this note if one is given.
    [[nodiscard]] Q_INVOKABLE bool runs(const QString &project, const QString &note = {}) const;

    // Adds what is typed, "9:30-11:05 +AidWalk", to the shown day; returns false, adding nothing,
    // if it isn't a session. See parseSessionInput().
    Q_INVOKABLE bool add(const QString &text);
    // Replaces a session with what is typed, on its own day.
    Q_INVOKABLE bool change(int number, const QString &text);
    Q_INVOKABLE void remove(int number);
    // Puts back the session removed last.
    Q_INVOKABLE void undo();

    [[nodiscard]] Q_INVOKABLE double hue(const QString &project) const;

  Q_SIGNALS:
    void pathChanged();
    void changed();
    void errorChanged();

  private:
    void reload();
    void show(const Document &document);
    void refresh();
    void tick();
    bool edit(int number, const std::function<Document(const Document &, qsizetype)> &change);
    bool update(const std::function<Document(const Document &)> &change);
    void watch();
    void setError(const QString &error);

    QString m_path;
    QString m_error;
    QDateTime m_now;
    QDate m_day;
    std::optional<Document> m_document; // empty until the first load
    QList<Session> m_sessions;
    QList<Piece> m_pieces;              // every session's, at m_now
    QList<Piece> m_rows;                // the shown day's
    QList<int> m_lanes;                 // per row
    QSet<qsizetype> m_overlapping;      // sessions over each other
    std::optional<qsizetype> m_running; // index into m_sessions
    QVariantMap m_projectTimes;
    QVariant m_activity;
    std::optional<QDateTime> m_awaySince;
    std::optional<QString> m_removed; // the line removed last, for undo()
    QFileSystemWatcher m_watcher;
    QTimer m_clock;
};

} // namespace topdo
