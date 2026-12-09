#pragma once

#include <QDate>
#include <QString>

namespace topdo {

// Date shorthands: see docs/design/input-line.md.

// The date a shorthand value (the part after "due:" and the like) means on `today`, or an invalid
// date if it isn't one: "today", "tomorrow" or "tom", a weekday ("fri", "friday": the next one
// after today), "MM-DD" (this year, or next year if it has passed), or "+Nd", "+Nw", "+Nm", "+Ny".
// Case doesn't count.
QDate shorthandDate(const QString &value, QDate today);

// `text` with the shorthand values of its due:, t:, wait: and today: words written as
// YYYY-MM-DD. Every other word, and the spaces between them, stay as written.
QString expandDates(const QString &text, QDate today);

// The line a todo typed in an input line is written as: one line, its line breaks and runs of
// spaces single spaces, as in the CLI, with date shorthands as dates.
QString typedLine(const QString &text, QDate today);

} // namespace topdo
