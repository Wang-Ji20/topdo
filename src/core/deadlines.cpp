#include "deadlines.h"
#include "shorthand.h"
#include "todoline.h"

#include <QRegularExpression>

#include <algorithm>

namespace topdo {

namespace {

constexpr int LateDays = 7; // how long a passed deadline still counts; rule 5

bool isMarked(const QString &word, QChar marker) { return word.size() > 1 && word.at(0) == marker; }

// A key:value word: a key without a colon, a value of at least one character.
bool isTag(const QString &word) {
    const qsizetype colon = word.indexOf(u':');
    return colon > 0 && colon < word.size() - 1;
}

bool isHiddenWord(const QString &word) {
    return isMarked(word, u'+') || isMarked(word, u'@') || isTag(word);
}

QStringList markedWords(const QString &text, QChar marker) {
    QStringList found;
    for (const QString &word : wordsOf(text)) {
        if (isMarked(word, marker)) {
            found.append(word.sliced(1));
        }
    }
    return found;
}

// A YYYY-MM-DD word followed by a space, at the start of `rest`.
std::optional<QDate> leadingDate(const QString &rest) {
    if (rest.size() < 11 || rest.at(10) != u' ') {
        return std::nullopt;
    }
    const QDate date = QDate::fromString(rest.first(10), Qt::ISODate);
    return date.isValid() ? std::optional(date) : std::nullopt;
}

// The step of a rec: value: a todo's "1w" or "+2m", or "weekly", "monthly", "yearly"; rule 4.
std::optional<Repeat> deadlineRepeat(const QString &value) {
    using Unit = Repeat::Unit;
    if (value == u"weekly") {
        return Repeat{.count = 1, .unit = Unit::Week};
    }
    if (value == u"monthly") {
        return Repeat{.count = 1, .unit = Unit::Month};
    }
    if (value == u"yearly") {
        return Repeat{.count = 1, .unit = Unit::Year};
    }
    return parseRepeat(value);
}

std::optional<Repeat> firstRepeat(const QString &text) {
    for (const QString &word : wordsOf(text)) {
        if (!word.startsWith(u"rec:")) {
            continue;
        }
        if (std::optional<Repeat> repeat = deadlineRepeat(word.sliced(4))) {
            return repeat;
        }
    }
    return std::nullopt;
}

Deadline readDeadline(const QString &line, qsizetype index) {
    const bool done = line.startsWith(u"x ");
    const QString rest = done ? line.sliced(2) : line;
    const std::optional<QDate> date = leadingDate(rest);
    const QString text = date ? rest.sliced(11) : rest;
    return {
        .line = index,
        .done = done,
        .date = date,
        .repeat = firstRepeat(text),
        .text = text,
        .title = withoutWords(text, isHiddenWord),
        .kinds = markedWords(text, u'@'),
        .projects = markedWords(text, u'+'),
    };
}

// A month and a day in a year, 29 February falling on 28 February in other years.
QDate onDay(int year, int month, int day) {
    const QDate date(year, month, day);
    return date.isValid() ? date : QDate(year, month, day - 1);
}

// The date `steps` steps after `start`. Months and years count from `start` each time, so the
// day is cut to a short month's length without drifting: 31 January, 28 February, 31 March.
QDate stepsAfter(QDate start, const Repeat &repeat, qint64 steps) {
    switch (repeat.unit) {
    case Repeat::Unit::Day:
        return start.addDays(steps * repeat.count);
    case Repeat::Unit::Week:
        return start.addDays(steps * repeat.count * 7);
    case Repeat::Unit::Month:
        return start.addMonths(static_cast<int>(steps * repeat.count));
    case Repeat::Unit::Year:
        return start.addMonths(static_cast<int>(steps * repeat.count * 12));
    }
    return start;
}

// The steps from `start` to near `today`, not past it: a first guess that the caller steps on.
qint64 stepsBefore(QDate start, const Repeat &repeat, QDate today) {
    switch (repeat.unit) {
    case Repeat::Unit::Day:
        return start.daysTo(today) / repeat.count;
    case Repeat::Unit::Week:
        return start.daysTo(today) / (qint64{7} * repeat.count);
    case Repeat::Unit::Month:
    case Repeat::Unit::Year: {
        const int months = ((today.year() - start.year()) * 12) + today.month() - start.month();
        const int monthsPerStep = repeat.count * (repeat.unit == Repeat::Unit::Year ? 12 : 1);
        return std::max(0, months - 1) / monthsPerStep;
    }
    }
    return 0;
}

// The first of `start`, `start` plus one step, plus two, … on or after `today`.
QDate firstFrom(QDate start, const Repeat &repeat, QDate today) {
    qint64 steps = stepsBefore(start, repeat, today);
    QDate date = stepsAfter(start, repeat, steps);
    while (date < today) {
        ++steps;
        date = stepsAfter(start, repeat, steps);
    }
    return date;
}

// The next month and day on or after `today`.
QDate nextOf(int month, int day, QDate today) {
    const QDate thisYear = onDay(today.year(), month, day);
    return thisYear >= today ? thisYear : onDay(today.year() + 1, month, day);
}

// A date as typed: YYYY-MM-DD, or a month and a day as "12-08" or "12/8".
std::optional<QDate> typedDate(const QString &word, QDate today) {
    const QDate full = QDate::fromString(word, Qt::ISODate);
    if (full.isValid() && word.size() == 10) {
        return full;
    }
    static const QRegularExpression monthDay(QStringLiteral(R"(^(\d{1,2})[-/](\d{1,2})$)"));
    const QRegularExpressionMatch match = monthDay.match(word);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const int month = match.captured(1).toInt();
    const int day = match.captured(2).toInt();
    if (!QDate(2024, month, day).isValid()) { // a leap year: 2-29 is a day
        return std::nullopt;
    }
    return nextOf(month, day, today);
}

qsizetype lineOf(const Document &document, qsizetype deadline) {
    return findDeadlines(document).at(deadline).line;
}

} // namespace

QList<Deadline> findDeadlines(const Document &document) {
    QList<Deadline> deadlines;
    for (qsizetype i = 0; i < document.lines.size(); ++i) {
        if (!isBlank(document.lines.at(i))) {
            deadlines.append(readDeadline(document.lines.at(i), i));
        }
    }
    return deadlines;
}

std::optional<QDate> nextDate(const Deadline &deadline, QDate today) {
    if (!deadline.date) {
        return std::nullopt;
    }
    if (!deadline.repeat || *deadline.date >= today) {
        return deadline.date;
    }
    return firstFrom(*deadline.date, *deadline.repeat, today);
}

bool isUpcoming(const Deadline &deadline, QDate today) {
    const std::optional<QDate> next = nextDate(deadline, today);
    return !deadline.done && next && today.daysTo(*next) >= -LateDays;
}

QList<qsizetype> sortedDeadlines(const QList<Deadline> &deadlines, QDate today) {
    QList<qsizetype> upcoming;
    QList<qsizetype> past;
    QList<qsizetype> undated;
    for (qsizetype i = 0; i < deadlines.size(); ++i) {
        const Deadline &deadline = deadlines.at(i);
        if (!deadline.date) {
            undated.append(i);
        } else if (isUpcoming(deadline, today)) {
            upcoming.append(i);
        } else {
            past.append(i);
        }
    }
    const auto next = [&deadlines, today](qsizetype i) {
        return nextDate(deadlines.at(i), today).value_or(QDate());
    };
    std::ranges::stable_sort(upcoming, {}, next);
    std::ranges::stable_sort(past, std::ranges::greater{}, next);
    return upcoming + past + undated;
}

std::optional<DeadlineInput> parseDeadlineInput(const QString &text, QDate today) {
    const QString trimmed = text.simplified();
    const qsizetype space = trimmed.indexOf(u' ');
    if (space < 0) {
        return std::nullopt;
    }
    const QString word = trimmed.first(space);
    const QDate date = typedDate(word, today).value_or(shorthandDate(word, today));
    if (!date.isValid()) {
        return std::nullopt;
    }
    return DeadlineInput{.date = date, .title = trimmed.sliced(space + 1)};
}

QString deadlineLine(const DeadlineInput &input) {
    return input.date.toString(Qt::ISODate) + u' ' + input.title;
}

Document addDeadline(const Document &document, const DeadlineInput &input) {
    Document edited = document;
    edited.lines.insert(afterLastText(document.lines), deadlineLine(input));
    return edited;
}

Document setDeadlineDone(const Document &document, qsizetype deadline, bool done) {
    const qsizetype line = lineOf(document, deadline);
    const QString &text = document.lines.at(line);
    const bool isDone = text.startsWith(u"x ");
    if (isDone == done) {
        return document;
    }
    const QString changed = done ? QStringLiteral("x ") + text : text.sliced(2);
    // "x " alone would turn blank and be lost; "x x a" unticked is "x a", done again.
    if (isBlank(changed) || changed.startsWith(u"x ") != done) {
        return document;
    }
    Document edited = document;
    edited.lines[line] = changed;
    return edited;
}

Document setDeadline(const Document &document, qsizetype deadline, const DeadlineInput &input) {
    const qsizetype line = lineOf(document, deadline);
    const bool done = document.lines.at(line).startsWith(u"x ");
    Document edited = document;
    edited.lines[line] = (done ? QStringLiteral("x ") : QString()) + deadlineLine(input);
    return edited;
}

Document removeDeadline(const Document &document, qsizetype deadline) {
    Document edited = document;
    edited.lines.remove(lineOf(document, deadline));
    return edited;
}

} // namespace topdo
