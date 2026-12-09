#include "shorthand.h"

#include "recurring.h"

#include <QRegularExpression>
#include <QStringList>

#include <array>

namespace topdo {

namespace {

// The tags whose value is a date; English, as the tags are.
constexpr std::array DateTags{u"due:", u"t:", u"wait:", u"today:"};

// Weekdays from Monday, in English as the tags are.
constexpr std::array WeekdayNames{
    u"monday",
    u"tuesday",
    u"wednesday",
    u"thursday",
    u"friday",
    u"saturday",
    u"sunday",
};

// The next day after `today` with weekday `weekday` (1 is Monday), a week on if today is one.
QDate nextWeekday(int weekday, QDate today) {
    const int ahead = ((weekday - today.dayOfWeek() + 6) % 7) + 1;
    return today.addDays(ahead);
}

// The weekday (1 is Monday) of a name, "fri" or "friday", or 0.
int weekdayOf(const QString &name) {
    for (int day = 0; day < 7; ++day) {
        const QStringView full = WeekdayNames.at(day);
        if (name == full || name == full.first(3)) {
            return day + 1;
        }
    }
    return 0;
}

// "MM-DD": that day this year, or next year if it has passed; invalid if it never comes.
QDate monthDay(const QString &value, QDate today) {
    static const QRegularExpression pattern(QStringLiteral(R"(^(\d\d)-(\d\d)$)"));
    const QRegularExpressionMatch match = pattern.match(value);
    if (!match.hasMatch()) {
        return {};
    }
    const int month = match.captured(1).toInt();
    const int day = match.captured(2).toInt();
    // 02-29 waits for the next leap year, at most 8 years away; 02-30 never comes.
    for (int year = today.year(); year <= today.year() + 8; ++year) {
        const QDate date(year, month, day);
        if (date.isValid() && date >= today) {
            return date;
        }
    }
    return {};
}

// The date tag a word starts with, matched without case, or nothing.
qsizetype tagLength(const QString &word) {
    for (const QStringView tag : DateTags) {
        if (word.startsWith(tag, Qt::CaseInsensitive)) {
            return tag.size();
        }
    }
    return 0;
}

} // namespace

QDate shorthandDate(const QString &value, QDate today) {
    const QString lower = value.toLower();
    if (lower == u"today") {
        return today;
    }
    if (lower == u"tomorrow" || lower == u"tom") {
        return today.addDays(1);
    }
    if (const int weekday = weekdayOf(lower); weekday != 0) {
        return nextWeekday(weekday, today);
    }
    if (lower.startsWith(u'+')) {
        const std::optional<Repeat> step = parseRepeat(lower);
        return step ? stepped(today, *step) : QDate();
    }
    return monthDay(lower, today);
}

QString expandDates(const QString &text, QDate today) {
    QStringList words = text.split(u' ');
    for (QString &word : words) {
        const qsizetype tag = tagLength(word);
        const QDate date = tag == 0 ? QDate() : shorthandDate(word.sliced(tag), today);
        if (date.isValid()) {
            word = word.first(tag) + date.toString(Qt::ISODate);
        }
    }
    return words.join(u' ');
}

QString typedLine(const QString &text, QDate today) {
    return expandDates(text.simplified(), today);
}

} // namespace topdo
