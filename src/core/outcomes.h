#pragma once

#include "document.h"

#include <QList>
#include <QString>

#include <optional>

namespace topdo {

// A line of projects.txt: a project's outcome. See docs/design/project-page.md, rules 1 to 3.
struct Outcome {
    qsizetype line = 0; // index in Document::lines
    QString project;    // without the "+"
    QString text;

    friend bool operator==(const Outcome &, const Outcome &) = default;
};

// The outcomes of a projects.txt document, one per project: its first line; rule 2.
QList<Outcome> findOutcomes(const Document &document);

// The lines that are neither blank nor a project's outcome: not "+Project text", or a second line
// for a project; rule 2.
QList<qsizetype> unreadableOutcomeLines(const Document &document);

// The outcome of a project, if it has one.
std::optional<QString> outcomeOf(const QList<Outcome> &outcomes, const QString &project);

// Writes a project's outcome: replaces its line, or adds one after the last line that isn't blank.
// Text that is empty after trimming removes the line. Only that line changes; rule 5.
Document setOutcome(const Document &document, const QString &project, const QString &text);

} // namespace topdo
