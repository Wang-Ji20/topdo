#include "completion.h"

#include "document.h"
#include "shorthand.h"
#include "todoline.h"
#include "todos.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace topdo {

namespace {

// The words of the text of the marker's kind that start with `typed`, case ignored, each once.
QSet<QString> matchesIn(const QString &text, const QString &typed) {
    QSet<QString> found;
    for (const QString &word : wordsOf(text)) {
        if (word.size() > 1 && word.at(0) == typed.at(0) &&
            word.startsWith(typed, Qt::CaseInsensitive)) {
            found.insert(word);
        }
    }
    return found;
}

// How many open todos use each matching word; the words of other texts count with 0.
QHash<QString, int>
openUses(const QStringList &openTexts, const QStringList &otherTexts, const QString &typed) {
    QHash<QString, int> uses;
    for (const QString &text : openTexts) {
        for (const QString &word : matchesIn(text, typed)) {
            ++uses[word];
        }
    }
    for (const QString &text : otherTexts) {
        for (const QString &word : matchesIn(text, typed)) {
            uses.try_emplace(word, 0);
        }
    }
    return uses;
}

bool isCompletable(const QString &word) {
    return !word.isEmpty() && (word.at(0) == u'+' || word.at(0) == u'@');
}

// The date keys of rule 11, as format.md spells them.
constexpr std::array DateKeys{"due:"_L1, "t:"_L1, "wait:"_L1, "today:"_L1};

// Whether a word has a date key, case ignored, and a value that isn't a date topdo reads.
bool isBrokenDate(const QString &word) {
    for (const QLatin1StringView key : DateKeys) {
        if (word.size() > key.size() && word.startsWith(key, Qt::CaseInsensitive)) {
            if (key == "today:"_L1) {
                return !parsePlanTag(word).has_value();
            }
            return !tagDate(word, key).has_value();
        }
    }
    return false;
}

QStringList tagsOf(const Todo &todo, const QString &group) {
    QStringList tags;
    for (const QString &context : todo.contexts) {
        tags.append(u'@' + context);
    }
    for (const QString &project : todo.projects) {
        if (project != group) {
            tags.append(u'+' + project);
        }
    }
    return tags;
}

bool readsSomething(const Reading &reading, const Todo &todo) {
    return reading.priority || !todo.projects.isEmpty() || !todo.contexts.isEmpty() ||
           reading.due || reading.start || reading.planned || reading.followUp || reading.repeat ||
           !reading.notDates.isEmpty();
}

QString unitInWords(Repeat::Unit unit) {
    switch (unit) {
    case Repeat::Unit::Day:
        return u"day"_s;
    case Repeat::Unit::Week:
        return u"week"_s;
    case Repeat::Unit::Month:
        return u"month"_s;
    case Repeat::Unit::Year:
        return u"year"_s;
    }
    return {};
}

} // namespace

QStringList
completions(const QStringList &openTexts, const QStringList &otherTexts, const QString &word) {
    if (!isCompletable(word)) {
        return {};
    }
    const QHash<QString, int> uses = openUses(openTexts, otherTexts, word);
    QStringList found = uses.keys();
    std::ranges::sort(found, [&uses](const QString &a, const QString &b) {
        if (uses.value(a) != uses.value(b)) {
            return uses.value(a) > uses.value(b);
        }
        const int byName = QString::compare(a, b, Qt::CaseInsensitive);
        return byName != 0 ? byName < 0 : a < b;
    });
    if (found == QStringList{word}) {
        return {};
    }
    return found;
}

std::optional<Reading>
readInput(const QString &text, QDate today, const std::optional<QString> &group) {
    const QString line = expandDates(text.simplified(), today);
    const TodoList list = findTodos(parse((line + u'\n').toUtf8()));
    if (list.todos.isEmpty()) {
        return std::nullopt;
    }
    const Todo &todo = list.todos.first();
    Reading reading{
        .title = todo.title,
        .group = group.value_or(todo.projects.value(0)),
        .tags = {},
        .priority = splitTodoLine(line).priority,
        .due = todo.due,
        .start = todo.start,
        .planned = todo.planned,
        .followUp = todo.followUp,
        .repeat = todo.repeat,
        .notDates = {},
    };
    reading.tags = tagsOf(todo, reading.group);
    for (const QString &word : wordsOf(todo.text)) {
        if (isBrokenDate(word)) {
            reading.notDates.append(word);
        }
    }
    if (!readsSomething(reading, todo)) {
        return std::nullopt;
    }
    return reading;
}

QString repeatInWords(const Repeat &repeat) {
    const QString unit = unitInWords(repeat.unit);
    QString words =
        repeat.count == 1 ? u"every "_s + unit : u"every %1 %2s"_s.arg(repeat.count).arg(unit);
    if (!repeat.strict) {
        words += u" after done"_s;
    }
    return words;
}

} // namespace topdo
