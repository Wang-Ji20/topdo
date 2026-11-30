#pragma once

#include "deadlines.h"
#include "document.h"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QQmlEngine>
#include <QVariantList>

#include <functional>
#include <optional>

namespace topdo {

// The deadlines of ddl.txt, in the order the open today column lists them (sortedDeadlines()), and
// the nearest for the column at rest. Edits go through the store; the model watches the file. A
// deadline is addressed by its number: its place in the file, from 1. See
// docs/design/deadlines.md.
class DeadlineModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    // The deadlines file; by default ddl.txt in the configured todo folder.
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    // The 3 nearest upcoming deadlines, each a map: title, days (until it, negative when late)
    // and projects (without the "+").
    Q_PROPERTY(QVariantList nearest READ nearest NOTIFY deadlinesChanged)
    // Every upcoming deadline (isUpcoming()), nearest first, each a map: title, key (the
    // "yyyy-MM-dd" day it counts down to), days, and projects (without the "+"). For the month and
    // the agenda of the open today column.
    Q_PROPERTY(QVariantList upcoming READ upcoming NOTIFY deadlinesChanged)
    // The text of every deadline, for the deadline input's completion (docs/design/completion.md).
    Q_PROPERTY(QStringList texts READ texts NOTIFY deadlinesChanged)
    // The last failure to read or write the file, or empty.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

  public:
    enum Role {
        NumberRole = Qt::UserRole + 1,
        TitleRole,
        KindsRole, // the @kinds, with the "@"
        DateRole,  // the day it counts down to (QDate), or nothing without a date
        DaysRole,  // days until that day, negative when late
        DoneRole,
        UpcomingRole, // isUpcoming(): counts down; the others show faded
        LineRole,     // "YYYY-MM-DD text", for the input line to edit
    };
    Q_ENUM(Role)

    explicit DeadlineModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString path() const { return m_path; }
    void setPath(const QString &path);
    [[nodiscard]] QVariantList nearest() const;
    [[nodiscard]] QVariantList upcoming() const;
    [[nodiscard]] QStringList texts() const;
    [[nodiscard]] QString error() const { return m_error; }

    // Adds what is typed, "12-08 CVPR"; returns false, adding nothing, if it isn't a date and a
    // title. See parseDeadlineInput().
    Q_INVOKABLE bool add(const QString &text);
    // Replaces a deadline's date and title with what is typed, keeping its done mark.
    Q_INVOKABLE bool change(int number, const QString &text);
    Q_INVOKABLE void setDone(int number, bool done);
    Q_INVOKABLE void remove(int number);
    // Renames a project in the deadlines that name it; see renameProject() in edits.h.
    Q_INVOKABLE void renameProject(const QString &from, const QString &to);
    // How add() would read what is typed, for the preview line (docs/design/completion.md, rule
    // 15): a map with title, date (the day it counts down to), days until it, and repeat ("every
    // week"); a map without a title if it isn't a date and a title; empty for empty text.
    [[nodiscard]] Q_INVOKABLE QVariantMap preview(const QString &text) const;

  Q_SIGNALS:
    void pathChanged();
    void deadlinesChanged();
    void errorChanged();

  private:
    void reload();
    void show(const Document &document);
    bool edit(int number, const std::function<Document(const Document &, qsizetype)> &change);
    bool update(const std::function<Document(const Document &)> &change);
    void watch();
    void setError(const QString &error);

    QString m_path;
    QString m_error;
    std::optional<Document> m_document; // empty until the first load
    QList<Deadline> m_deadlines;
    QList<qsizetype> m_rows; // indexes into m_deadlines, one per row
    QFileSystemWatcher m_watcher;
};

} // namespace topdo
