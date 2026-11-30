#pragma once

#include "document.h"
#include "recurring.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

// A line of ddl.txt; see docs/design/deadlines.md, rules 1 to 4.
struct Deadline {
    qsizetype line = 0; // index in Document::lines
    bool done = false;
    std::optional<QDate> date; // as written; none for a line that doesn't start with a valid date
    std::optional<Repeat> repeat; // the first rec: word that is a step; rule 4
    QString text;                 // everything after the done mark and the date, as written
    QString title;                // the text without +projects, @kinds and key:value tags
    QStringList kinds;            // the @kind words, without the "@"
    QStringList projects;         // the +project words, without the "+"

    friend bool operator==(const Deadline &, const Deadline &) = default;
};

// The deadlines of a ddl.txt document: every line that isn't blank.
QList<Deadline> findDeadlines(const Document &document);

// The day a deadline counts down to on `today`: its date, or for a repeating one the first of its
// dates (its date plus whole steps) on or after today; rule 4. Nothing without a date.
std::optional<QDate> nextDate(const Deadline &deadline, QDate today);

// Whether a deadline counts down on `today`: open, dated, and not more than 7 days past; rule 5.
bool isUpcoming(const Deadline &deadline, QDate today);

// The deadlines in the order the panel lists them, as indexes: the upcoming ones by their next
// date, nearest first; then the past and done ones, latest first; then those without a date, in
// file order.
QList<qsizetype> sortedDeadlines(const QList<Deadline> &deadlines, QDate today);

// What is typed in the panel's deadline input: a date, a space and a title. The date is
// YYYY-MM-DD, a month and a day, "12-08", "12/8", for the next such day on or after `today`, or
// a date shorthand ("fri", "tom", "+3d"; see shorthand.h).
// Nothing if the date isn't one or the title is empty.
struct DeadlineInput {
    QDate date;
    QString title;

    friend bool operator==(const DeadlineInput &, const DeadlineInput &) = default;
};
std::optional<DeadlineInput> parseDeadlineInput(const QString &text, QDate today);

// The line of a deadline: "YYYY-MM-DD title".
QString deadlineLine(const DeadlineInput &input);

// Edits of ddl.txt; rule 6: each changes only its own line. `deadline` is an index into
// findDeadlines(document).

// Adds a deadline after the last line that isn't blank.
Document addDeadline(const Document &document, const DeadlineInput &input);

// Writes or removes the "x " in front.
Document setDeadlineDone(const Document &document, qsizetype deadline, bool done);

// Replaces the date and the title, keeping the done mark.
Document setDeadline(const Document &document, qsizetype deadline, const DeadlineInput &input);

Document removeDeadline(const Document &document, qsizetype deadline);

} // namespace topdo
