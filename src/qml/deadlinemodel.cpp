#include "deadlinemodel.h"
#include "completion.h"
#include "edits.h"
#include "store.h"

#include <QDate>
#include <QFileInfo>
#include <QLocale>

namespace topdo {

namespace {

constexpr int Nearest = 3; // how many the column at rest shows

QString lineOf(const Deadline &deadline) {
    return deadline.date ? deadline.date->toString(Qt::ISODate) + u' ' + deadline.text
                         : deadline.text;
}

QStringList kindsOf(const Deadline &deadline) {
    QStringList kinds;
    for (const QString &kind : deadline.kinds) {
        kinds.append(u'@' + kind);
    }
    return kinds;
}

QString daysInWords(qint64 days) {
    if (days == 0) {
        return QStringLiteral("today");
    }
    if (days == 1) {
        return QStringLiteral("tomorrow");
    }
    return QStringLiteral("in %1 days").arg(days);
}

} // namespace

DeadlineModel::DeadlineModel(QObject *parent)
    : QAbstractListModel(parent), m_path(deadlineFilePath(configuredDir(defaultConfigFile()))) {
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &DeadlineModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &DeadlineModel::reload);
    reload();
}

int DeadlineModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant DeadlineModel::data(const QModelIndex &index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const qsizetype at = m_rows.at(index.row());
    const Deadline &deadline = m_deadlines.at(at);
    const QDate today = QDate::currentDate();
    const std::optional<QDate> next = nextDate(deadline, today);
    switch (static_cast<Role>(role)) {
    case NumberRole:
        return static_cast<int>(at + 1);
    case TitleRole:
        return deadline.title;
    case KindsRole:
        return kindsOf(deadline);
    case DateRole:
        return next ? QVariant(*next) : QVariant();
    case DaysRole:
        return next ? QVariant(static_cast<int>(today.daysTo(*next))) : QVariant();
    case DoneRole:
        return deadline.done;
    case UpcomingRole:
        return isUpcoming(deadline, today);
    case LineRole:
        return lineOf(deadline);
    }
    return {};
}

QHash<int, QByteArray> DeadlineModel::roleNames() const {
    return {
        {NumberRole, "number"},
        {TitleRole, "title"},
        {KindsRole, "kinds"},
        {DateRole, "date"},
        {DaysRole, "days"},
        {DoneRole, "done"},
        {UpcomingRole, "upcoming"},
        {LineRole, "line"},
    };
}

void DeadlineModel::setPath(const QString &path) {
    if (path == m_path) {
        return;
    }
    m_path = path;
    Q_EMIT pathChanged();
    reload();
}

QVariantList DeadlineModel::nearest() const {
    const QDate today = QDate::currentDate();
    QVariantList nearest;
    for (const qsizetype at : m_rows) {
        const Deadline &deadline = m_deadlines.at(at);
        if (nearest.size() == Nearest || !isUpcoming(deadline, today)) {
            break; // the upcoming ones come first
        }
        const QDate next = nextDate(deadline, today).value_or(today);
        nearest.append(QVariantMap{
            {QStringLiteral("title"), deadline.title},
            {QStringLiteral("days"), static_cast<int>(today.daysTo(next))},
            {QStringLiteral("projects"), deadline.projects},
        });
    }
    return nearest;
}

QVariantList DeadlineModel::upcoming() const {
    const QDate today = QDate::currentDate();
    QVariantList upcoming;
    for (const qsizetype at : m_rows) {
        const Deadline &deadline = m_deadlines.at(at);
        if (!isUpcoming(deadline, today)) {
            break; // the upcoming ones come first
        }
        const QDate next = nextDate(deadline, today).value_or(today);
        upcoming.append(QVariantMap{
            {QStringLiteral("title"), deadline.title},
            {QStringLiteral("key"), next.toString(Qt::ISODate)},
            {QStringLiteral("days"), static_cast<int>(today.daysTo(next))},
            {QStringLiteral("projects"), deadline.projects},
        });
    }
    return upcoming;
}

QStringList DeadlineModel::texts() const {
    QStringList texts;
    for (const Deadline &deadline : m_deadlines) {
        texts.append(deadline.text);
    }
    return texts;
}

QVariantMap DeadlineModel::preview(const QString &text) const {
    if (text.trimmed().isEmpty()) {
        return {};
    }
    const QDate today = QDate::currentDate();
    const std::optional<DeadlineInput> input = parseDeadlineInput(text, today);
    if (!input) {
        return {{QStringLiteral("date"), QVariant()}};
    }
    const Deadline deadline = findDeadlines({.lines = {deadlineLine(*input)}}).constFirst();
    const QDate next = nextDate(deadline, today).value_or(input->date);
    // A deadline's step counts from its date, never from a tick (deadlines.md, rule 4).
    const std::optional<Repeat> repeat = deadline.repeat.transform([](Repeat step) {
        step.strict = true;
        return step;
    });
    const qint64 days = today.daysTo(next);
    QStringList parts{QLocale().toString(next, QStringLiteral("ddd MM-dd")), daysInWords(days)};
    if (repeat) {
        parts.append(repeatInWords(*repeat));
    }
    return {
        {QStringLiteral("title"), deadline.title},
        {QStringLiteral("date"), next},
        {QStringLiteral("days"), static_cast<int>(days)},
        {QStringLiteral("repeat"), repeat ? repeatInWords(*repeat) : QString()},
        {QStringLiteral("parts"), parts},
    };
}

bool DeadlineModel::add(const QString &text) {
    const std::optional<DeadlineInput> input = parseDeadlineInput(text, QDate::currentDate());
    if (!input) {
        return false;
    }
    return update([&input](const Document &document) { return addDeadline(document, *input); });
}

bool DeadlineModel::change(int number, const QString &text) {
    const std::optional<DeadlineInput> input = parseDeadlineInput(text, QDate::currentDate());
    if (!input) {
        return false;
    }
    return edit(number, [&input](const Document &document, qsizetype deadline) {
        return setDeadline(document, deadline, *input);
    });
}

void DeadlineModel::setDone(int number, bool done) {
    edit(number, [done](const Document &document, qsizetype deadline) {
        return setDeadlineDone(document, deadline, done);
    });
}

void DeadlineModel::remove(int number) {
    edit(number, [](const Document &document, qsizetype deadline) {
        return removeDeadline(document, deadline);
    });
}

void DeadlineModel::reload() {
    watch(); // an atomic save replaces the file, which ends the watch on the old one
    const std::expected<Document, QString> loaded = load(m_path);
    if (!loaded) {
        setError(loaded.error());
        return;
    }
    setError({});
    show(*loaded);
}

void DeadlineModel::show(const Document &document) {
    if (m_document == document) {
        return; // nothing changed, for example the watcher seeing our own save
    }
    m_document = document;
    beginResetModel(); // a short list: a reset costs nothing worth keeping a scroll position for
    m_deadlines = findDeadlines(document);
    m_rows = sortedDeadlines(m_deadlines, QDate::currentDate());
    endResetModel();
    Q_EMIT deadlinesChanged();
}

// Edits one deadline. A number that no longer names one, because the file changed since the panel
// last showed it, changes nothing.
bool DeadlineModel::edit(int number,
                         const std::function<Document(const Document &, qsizetype)> &change) {
    return update([number, &change](const Document &document) {
        const qsizetype deadline = number - 1;
        if (deadline < 0 || deadline >= findDeadlines(document).size()) {
            return document;
        }
        return change(document, deadline);
    });
}

// Applies an edit through the store, which starts from the file on disk. Returns whether it
// reached the file.
void DeadlineModel::renameProject(const QString &from, const QString &to) {
    const auto names = [&from](const Deadline &deadline) {
        return deadline.projects.contains(from);
    };
    if (std::ranges::none_of(m_deadlines, names)) {
        return; // nothing to write, and no file to create
    }
    update([&from, &to](const Document &document) {
        return topdo::renameProject(document, from, to);
    });
}

bool DeadlineModel::update(const std::function<Document(const Document &)> &change) {
    const std::expected<Document, QString> edited = topdo::update(m_path, change);
    if (!edited) {
        setError(edited.error());
        return false;
    }
    setError({});
    show(*edited);
    return true;
}

void DeadlineModel::watch() {
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!m_watcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void DeadlineModel::setError(const QString &error) {
    if (error == m_error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged();
}

} // namespace topdo
