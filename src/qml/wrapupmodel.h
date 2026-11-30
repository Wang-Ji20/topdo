#pragma once

#include "activity.h"
#include "document.h"
#include "timelog.h"
#include "wrapuppieces.h"

#include <QDate>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QTime>
#include <QTimer>
#include <QVariantList>

#include <functional>
#include <optional>

namespace topdo {

// The evening wrap-up: when it is offered and which day it looks back on, and whether that day is
// wrapped up; the shown day's pieces and trays, sorting a piece into a tray as a session of
// time.txt, and the day's sums. Days reach QML as "yyyy-MM-dd" keys. See docs/design/wrapup.md.
class WrapUpModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // The clock, moved on every 30 seconds; setting it stops the clock, for tests.
    Q_PROPERTY(QDateTime now READ now WRITE setNow NOTIFY changed)
    // The config file, for the wrap-up time; by default ~/.config/topdo/topdo.conf.
    Q_PROPERTY(QString configFile READ configFile WRITE setConfigFile NOTIFY changed)
    // The file of the last day wrapped up; by default ~/.local/state/topdo/wrapup.
    Q_PROPERTY(QString wrappedPath READ wrappedPath WRITE setWrappedPath NOTIFY changed)
    // Whether now is in a night: from the wrap-up time to 05:00 (isNight()).
    Q_PROPERTY(bool night READ night NOTIFY changed)
    // The wrap-up day: the day a night belongs to (wrapUpDay()).
    Q_PROPERTY(QString day READ day NOTIFY changed)
    // Whether the wrap-up day is wrapped up.
    Q_PROPERTY(bool wrappedUp READ wrappedUp NOTIFY changed)
    // Whether the badge offers wrap-up: a night whose day isn't wrapped up.
    Q_PROPERTY(bool offered READ offered NOTIFY changed)

    // The timer's file; by default time.txt in the configured todo folder. It is watched.
    Q_PROPERTY(QString timePath READ timePath WRITE setTimePath NOTIFY changed)
    // The day the pass shows, set when it opens, and the day after it, for the one thing for
    // tomorrow.
    Q_PROPERTY(QString shown READ shown WRITE setShown NOTIFY changed)
    Q_PROPERTY(QString nextDay READ nextDay NOTIFY changed)
    // The shown day's ActivityWatch blocks, as TodayModel.activity gives them: maps with app,
    // title, start and end.
    Q_PROPERTY(QVariantList blocks READ blocks WRITE setBlocks NOTIFY changed)
    // The shown day's synced phone blocks, as TodayModel.phoneActivity gives them.
    Q_PROPERTY(QVariantList phoneBlocks READ phoneBlocks WRITE setPhoneBlocks NOTIFY changed)
    // The shown day's calendar events, as TodayModel.shownEvents gives them: timed events cut
    // pieces at their start and end.
    Q_PROPERTY(QVariantList events READ events WRITE setEvents NOTIFY changed)
    // The active projects in the order of the project cards: the first trays.
    Q_PROPERTY(QStringList projects READ projects WRITE setProjects NOTIFY changed)
    // The trays: one map per project, then per area of the config file: name, area, key ("1" to
    // "9" for projects, "A" to "L" along the home row for areas, or empty), hue, minutes (sorted
    // into it on the shown day) and fill (those minutes' share of dayMinutes, 0 to 1).
    Q_PROPERTY(QVariantList trays READ trays NOTIFY changed)
    // The shown day's pieces (wrapUpPieces()), by start: start and end (minutes since midnight),
    // kind ("active", "away" or "session"), apps, title, and for a session its tray: tray, area
    // and hue.
    Q_PROPERTY(QVariantList pieces READ pieces NOTIFY changed)
    // The shown day's time per tray, projects first (timePerProject()): name, area, minutes, hue
    // and average (minutes a day over the 7 days before).
    Q_PROPERTY(QVariantList sums READ sums NOTIFY changed)
    // The minutes of all pieces, and of the sorted ones.
    Q_PROPERTY(int dayMinutes READ dayMinutes NOTIFY changed)
    Q_PROPERTY(int sortedMinutes READ sortedMinutes NOTIFY changed)
    // The longest sorted piece of a project: a map of name and minutes, or empty.
    Q_PROPERTY(QVariantMap longest READ longest NOTIFY changed)

    // The journal's folder; by default journal/ in the configured todo folder.
    Q_PROPERTY(QString journalDir READ journalDir WRITE setJournalDir NOTIFY changed)
    // The shown day's question (questionOf()) and the heading of the one thing for tomorrow.
    Q_PROPERTY(QString question READ question NOTIFY changed)
    Q_PROPERTY(QString tomorrowPrompt READ tomorrowPrompt NOTIFY changed)
    // The shown day's journal as the pass offers it: the file, with the date heading and the
    // question's section added if they aren't there. Nothing is written until saveJournal().
    Q_PROPERTY(QString journal READ journal NOTIFY journalChanged)

  public:
    explicit WrapUpModel(QObject *parent = nullptr);

    [[nodiscard]] QDateTime now() const { return m_now; }
    void setNow(const QDateTime &now);
    [[nodiscard]] QString configFile() const { return m_configFile; }
    void setConfigFile(const QString &path);
    [[nodiscard]] QString wrappedPath() const { return m_wrappedPath; }
    void setWrappedPath(const QString &path);
    [[nodiscard]] bool night() const;
    [[nodiscard]] QString day() const;
    [[nodiscard]] bool wrappedUp() const;
    [[nodiscard]] bool offered() const { return night() && !wrappedUp(); }

    // Ctrl+Enter at the end of the pass: marks a "yyyy-MM-dd" day wrapped up.
    Q_INVOKABLE void markWrappedUp(const QString &day);
    // Whether a "yyyy-MM-dd" day is wrapped up: on or before the last day wrapped up.
    [[nodiscard]] Q_INVOKABLE bool isWrappedUp(const QString &day) const;

    [[nodiscard]] QString timePath() const { return m_timePath; }
    void setTimePath(const QString &path);
    [[nodiscard]] QString shown() const { return m_shown.toString(Qt::ISODate); }
    void setShown(const QString &day);
    [[nodiscard]] QString nextDay() const { return m_shown.addDays(1).toString(Qt::ISODate); }
    [[nodiscard]] QVariantList blocks() const { return m_blockMaps; }
    void setBlocks(const QVariantList &blocks);
    [[nodiscard]] QVariantList phoneBlocks() const { return m_phoneBlockMaps; }
    void setPhoneBlocks(const QVariantList &blocks);
    [[nodiscard]] QVariantList events() const { return m_eventMaps; }
    void setEvents(const QVariantList &events);
    [[nodiscard]] QStringList projects() const { return m_projects; }
    void setProjects(const QStringList &projects);
    [[nodiscard]] QVariantList trays() const;
    [[nodiscard]] QVariantList pieces() const;
    [[nodiscard]] QVariantList sums() const;
    [[nodiscard]] int dayMinutes() const;
    [[nodiscard]] int sortedMinutes() const;
    [[nodiscard]] QVariantMap longest() const;

    // Sorts pieces, by their index in `pieces`, into the tray at an index of `trays`: a new
    // session for an unsorted piece, a new tray word for a session. Returns whether it reached the
    // file.
    Q_INVOKABLE bool sort(const QVariantList &pieces, int tray);
    // Unsorts a sorted piece: removes its session.
    Q_INVOKABLE bool unsort(int piece);
    // X: cuts a piece where its blocks start, or at its midpoint if it has none.
    Q_INVOKABLE bool split(int piece);
    // Cuts whichever piece contains `minute` (minutes since midnight); splits a sorted session
    // into two lines in time.txt.
    Q_INVOKABLE bool splitAt(int minute);
    // Ctrl+Z: undoes the last sort, unsort or split of this pass.
    Q_INVOKABLE bool undo();

    [[nodiscard]] QString journalDir() const { return m_journalDir; }
    void setJournalDir(const QString &dir);
    [[nodiscard]] QString question() const;
    [[nodiscard]] QString tomorrowPrompt() const { return m_tomorrowPrompt; }
    [[nodiscard]] QString journal() const;
    // Writes the journal as edited, merged with what changed in the file since it was read
    // (saveJournal() in store.h); the journal as offered, untouched, writes nothing. Returns
    // whether it reached the file.
    Q_INVOKABLE bool saveJournal(const QString &text);
    // Writes the one thing for tomorrow under its heading, after the text as edited.
    Q_INVOKABLE bool addTomorrow(const QString &text, const QString &journal);

  Q_SIGNALS:
    void changed();
    void journalChanged();

  private:
    // One sort or unsort, as the line before and after; empty for a line added or removed.
    struct Step {
        QString before;
        QString after;
    };

    // One undoable action: either file line edits or added manual cuts.
    struct UndoEntry {
        QList<Step> steps;
        QList<int> addedCuts;
    };

    void tick();
    void reload();
    void watch();
    void refresh();
    void loadJournal();
    bool apply(const std::function<Document(const Document &, QList<Step> &)> &change);
    [[nodiscard]] int until() const;

    QTimer m_clock;
    QDateTime m_now;
    QString m_configFile;
    QTime m_wrapUpTime;
    QString m_wrappedPath;
    std::optional<QDate> m_wrapped;
    QString m_timePath;
    QFileSystemWatcher m_watcher;
    Document m_document;
    QList<Session> m_sessions;
    QList<Piece> m_sessionPieces;
    QDate m_shown;
    QVariantList m_blockMaps;
    QList<ActivityBlock> m_blocks;
    QVariantList m_phoneBlockMaps;
    QList<ActivityBlock> m_phoneBlocks;
    QVariantList m_eventMaps;
    QList<EventSpan> m_events;
    QStringList m_projects;
    QStringList m_areas;
    QList<int> m_cuts;
    QList<WrapUpPiece> m_pieces;
    QList<UndoEntry> m_undo;
    QString m_journalDir;
    QStringList m_questions;
    QString m_tomorrowPrompt;
    Document m_journal; // the file as last read or written: the base of the next save
};

} // namespace topdo
