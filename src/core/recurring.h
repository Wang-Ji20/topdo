#pragma once

#include <QDate>
#include <QString>

#include <optional>

namespace topdo {

// Repeating todos; see docs/design/recurring.md and format.md, rules 22 and 23.

// The value of a rec: tag: "+2w" is every two weeks on the schedule, "1m" a month after the tick.
struct Repeat {
    enum class Unit {
        Day,
        Week,
        Month,
        Year,
    };
    bool strict = false; // "+": the next date follows the old one, not the day of the tick
    int count = 1;       // from 1 to 999
    Unit unit = Unit::Day;

    friend bool operator==(const Repeat &, const Repeat &) = default;
};

// The repeat of a rec: value (the part after "rec:"), or nothing if it isn't one.
std::optional<Repeat> parseRepeat(const QString &value);

// The repeat of the first rec: word of a todo's text that is one.
std::optional<Repeat> repeatOf(const QString &text);

// Whether a word is a rec: tag with a valid repeat, which the title leaves out.
bool isRepeatTag(const QString &word);

// A date one step later. A month or a year keeps the day of the month, cut to the month's length;
// the last day of a month stays the last day.
QDate stepped(QDate date, const Repeat &repeat);

// The first date after `today` that is at least one step after `from`.
QDate nextDate(QDate from, const Repeat &repeat, QDate today);

// The copy that ticking an open todo line writes, for a line with a rec: tag (rule 23): its t: or
// due: date moved to the next date, the other of the two by the same number of days, without its
// id: tags. Nothing for a line without a repeat, a done line, or a copy that would read as done.
std::optional<QString> repeatedLine(const QString &line, QDate today);

} // namespace topdo
