#include "recurring.h"
#include "todoline.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

Repeat::Unit unitOf(QChar letter) {
    switch (letter.unicode()) {
    case u'w':
        return Repeat::Unit::Week;
    case u'm':
        return Repeat::Unit::Month;
    case u'y':
        return Repeat::Unit::Year;
    default:
        return Repeat::Unit::Day; // the pattern allows only d, w, m and y
    }
}

// The months forward, keeping the last day of a month on the last day.
QDate monthsLater(QDate date, int months) {
    const bool lastDay = date.day() == date.daysInMonth();
    const QDate later = date.addMonths(months); // cuts the day to the month's length
    return lastDay ? QDate(later.year(), later.month(), later.daysInMonth()) : later;
}

// A "key:YYYY-MM-DD" word of a text: where it is and its date.
struct DateWord {
    qsizetype index = 0;
    QDate date;
};

std::optional<DateWord> firstDateWord(const QStringList &words, QLatin1StringView key) {
    for (qsizetype i = 0; i < words.size(); ++i) {
        const std::optional<QDate> date = tagDate(words.at(i), key);
        if (date) {
            return DateWord{.index = i, .date = *date};
        }
    }
    return std::nullopt;
}

QString dateTag(QLatin1StringView key, QDate date) { return key + date.toString(Qt::ISODate); }

bool isIdTag(const QString &word) { return word.size() > 3 && word.startsWith(u"id:"); }

// The words with rule 23's dates: the anchor (t:, or without it due:) on the next date, a due:
// beside a t: moved by as many days. Without either, " t:" with the next date from today.
QStringList withNextDates(QStringList words, const Repeat &repeat, QDate today) {
    const std::optional<DateWord> start = firstDateWord(words, "t:"_L1);
    const std::optional<DateWord> due = firstDateWord(words, "due:"_L1);
    if (!start && !due) {
        const QDate next = nextDate(today, repeat, today);
        words.append(dateTag("t:"_L1, next));
        return words;
    }
    const DateWord anchor = start ? *start : *due;
    const QDate next = nextDate(repeat.strict ? anchor.date : today, repeat, today);
    words[anchor.index] = dateTag(start ? "t:"_L1 : "due:"_L1, next);
    if (start && due) {
        const QDate nextDue = due->date.addDays(anchor.date.daysTo(next));
        words[due->index] = dateTag("due:"_L1, nextDue);
    }
    return words;
}

// The text of the copy: rule 23's dates and no id: tags.
QString repeatedText(const QString &text, const Repeat &repeat, QDate today) {
    QStringList words = withNextDates(wordsOf(text), repeat, today);
    words.removeIf(isIdTag);
    return words.join(u' ');
}

} // namespace

std::optional<Repeat> parseRepeat(const QString &value) {
    static const QRegularExpression pattern(QStringLiteral(R"(^(\+?)([1-9]\d{0,2})([dwmy])$)"));
    const QRegularExpressionMatch match = pattern.match(value);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return Repeat{
        .strict = !match.captured(1).isEmpty(),
        .count = match.captured(2).toInt(),
        .unit = unitOf(match.captured(3).at(0)),
    };
}

bool isRepeatTag(const QString &word) {
    return word.startsWith(u"rec:") && parseRepeat(word.sliced(4)).has_value();
}

std::optional<Repeat> repeatOf(const QString &text) {
    const QStringList words = wordsOf(text);
    const auto found = std::ranges::find_if(words, isRepeatTag);
    return found == words.end() ? std::nullopt : parseRepeat(found->sliced(4));
}

QDate stepped(QDate date, const Repeat &repeat) {
    switch (repeat.unit) {
    case Repeat::Unit::Day:
        return date.addDays(repeat.count);
    case Repeat::Unit::Week:
        return date.addDays(qint64{7} * repeat.count);
    case Repeat::Unit::Month:
        return monthsLater(date, repeat.count);
    case Repeat::Unit::Year:
        return monthsLater(date, 12 * repeat.count);
    }
    return date;
}

QDate nextDate(QDate from, const Repeat &repeat, QDate today) {
    QDate next = stepped(from, repeat);
    while (next <= today) {
        next = stepped(next, repeat);
    }
    return next;
}

std::optional<QString> repeatedLine(const QString &line, QDate today) {
    TodoLine parts = splitTodoLine(line);
    const std::optional<Repeat> repeat = repeatOf(parts.text);
    if (parts.done || !repeat) {
        return std::nullopt;
    }
    parts.text = repeatedText(parts.text, *repeat, today);
    QString copy = joinTodoLine(parts);
    if (splitTodoLine(copy).done) {
        return std::nullopt;
    }
    return copy;
}

} // namespace topdo
