#include "journal.h"

#include <QLocale>

namespace topdo {

using namespace Qt::StringLiterals;

namespace {

QString sectionLine(const QString &heading) { return u"## "_s + heading; }

// Where a section's lines end: the next "## " or "# " heading, or the end, less trailing blanks.
qsizetype endOfSection(const QStringList &lines, qsizetype heading) {
    qsizetype end = heading + 1;
    while (end < lines.size() && !lines.at(end).startsWith(u'#')) {
        ++end;
    }
    while (end > heading + 1 && lines.at(end - 1).trimmed().isEmpty()) {
        --end;
    }
    return end;
}

} // namespace

QString journalHeading(QDate day) {
    const QString weekday = QLocale::c().dayName(day.dayOfWeek());
    return u"# "_s + day.toString(Qt::ISODate) + u' ' + weekday;
}

Document
withSection(const Document &journal, QDate day, const QString &heading, const QStringList &body) {
    Document edited = journal;
    QStringList &lines = edited.lines;
    if (lines.isEmpty()) {
        lines.append(journalHeading(day));
    }
    qsizetype at = lines.indexOf(sectionLine(heading));
    if (at < 0) {
        while (!lines.isEmpty() && lines.last().trimmed().isEmpty()) {
            lines.removeLast();
        }
        lines.append(QString());
        lines.append(sectionLine(heading));
        lines.append(QString());
        at = lines.size() - 2;
    }
    if (body.isEmpty()) {
        return edited;
    }
    const qsizetype end = endOfSection(lines, at);
    QStringList added = body;
    if (end == at + 1) {
        added.prepend(QString()); // a blank line between the heading and the text
    }
    for (qsizetype i = 0; i < added.size(); ++i) {
        lines.insert(end + i, added.at(i));
    }
    return edited;
}

} // namespace topdo
