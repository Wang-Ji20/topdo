#pragma once

#include "recurring.h"

#include <QChar>
#include <QDate>
#include <QString>
#include <QStringList>

#include <optional>

namespace topdo {

// Completion and the preview of the input line: see docs/design/completion.md.

// The suggestions for a "+project" or "@context" word: the words of the same kind in the texts that
// start with it, case ignored, the word on the most open todos first, then by name. Nothing for any
// other word, or when the word equals its only suggestion. Rules 1 to 5.
QStringList
completions(const QStringList &openTexts, const QStringList &otherTexts, const QString &word);

// How Enter would write and read a typed line; rule 10.
struct Reading {
    QString title;
    QString group;    // its group's project, without the "+", or empty
    QStringList tags; // the contexts and the projects other than the group, with "@" and "+"
    std::optional<QChar> priority;
    std::optional<QDate> due;
    std::optional<QDate> start;
    std::optional<QDate> planned;
    std::optional<QDate> followUp;
    std::optional<Repeat> repeat;
    QStringList notDates; // words of the date keys whose value isn't a date; rule 11

    friend bool operator==(const Reading &, const Reading &) = default;
};

// What Enter would write for `text` on `today`, read as a todo, or nothing if the text holds only
// plain words (rule 9). `group` is the parent's group for a new subtask (rule 12); without it, the
// first project is the group.
std::optional<Reading>
readInput(const QString &text, QDate today, const std::optional<QString> &group);

// A repeat in words: "every week", "every 2 days after done".
QString repeatInWords(const Repeat &repeat);

} // namespace topdo
