#include "deadlines.h"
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

Deadline readDeadline(const QString &line, qsizetype index) {
    const bool done = line.startsWith(u"x ");
    const QString rest = done ? line.sliced(2) : line;
    const std::optional<QDate> date = leadingDate(rest);
    const QString text = date ? rest.sliced(11) : rest;
    return {
        .line = index,
        .done = done,
        .date = date,
        .yearly = wordsOf(text).contains(QStringLiteral("rec:yearly")),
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

qsizetype afterLastText(const QStringList &lines) {
    for (qsizetype i = lines.size(); i > 0; --i) {
        if (!isBlank(lines.at(i - 1))) {
            return i;
        }
    }
    return 0;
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
    if (!deadline.yearly) {
        return deadline.date;
    }
    return nextOf(deadline.date->month(), deadline.date->day(), today);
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
    const std::optional<QDate> date = typedDate(trimmed.first(space), today);
    if (!date) {
        return std::nullopt;
    }
    return DeadlineInput{.date = *date, .title = trimmed.sliced(space + 1)};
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
