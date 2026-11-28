#include "outcomes.h"

#include <QSet>

#include <algorithm>

namespace topdo {

namespace {

struct ParsedLine {
    QString project;
    QString text;
};

// "+Project text": a +word of at least one letter, a space, and text that isn't blank.
std::optional<ParsedLine> parseLine(const QString &line) {
    const qsizetype space = line.indexOf(u' ');
    if (!line.startsWith(u'+') || space < 2) {
        return std::nullopt;
    }
    const QString text = line.sliced(space + 1).trimmed();
    if (text.isEmpty()) {
        return std::nullopt;
    }
    return ParsedLine{.project = line.sliced(1, space - 1), .text = text};
}

qsizetype afterLastText(const QStringList &lines) {
    const auto lastText =
        std::ranges::find_if(lines.rbegin(), lines.rend(), [](const QString &line) {
            return !line.trimmed().isEmpty();
        });
    return std::distance(lastText, lines.rend());
}

} // namespace

QList<Outcome> findOutcomes(const Document &document) {
    QList<Outcome> outcomes;
    QSet<QString> seen;
    for (qsizetype line = 0; line < document.lines.size(); ++line) {
        const std::optional<ParsedLine> parsed = parseLine(document.lines.at(line));
        if (!parsed || seen.contains(parsed->project)) {
            continue;
        }
        seen.insert(parsed->project);
        outcomes.append({.line = line, .project = parsed->project, .text = parsed->text});
    }
    return outcomes;
}

QList<qsizetype> unreadableOutcomeLines(const Document &document) {
    QSet<qsizetype> read;
    for (const Outcome &outcome : findOutcomes(document)) {
        read.insert(outcome.line);
    }
    QList<qsizetype> unreadable;
    for (qsizetype line = 0; line < document.lines.size(); ++line) {
        if (!read.contains(line) && !document.lines.at(line).trimmed().isEmpty()) {
            unreadable.append(line);
        }
    }
    return unreadable;
}

std::optional<QString> outcomeOf(const QList<Outcome> &outcomes, const QString &project) {
    const auto found = std::ranges::find(outcomes, project, &Outcome::project);
    return found == outcomes.end() ? std::nullopt : std::optional(found->text);
}

Document setOutcome(const Document &document, const QString &project, const QString &text) {
    const QList<Outcome> outcomes = findOutcomes(document);
    const auto found = std::ranges::find(outcomes, project, &Outcome::project);
    const QString trimmed = text.trimmed();
    Document edited = document;
    if (found == outcomes.end()) {
        if (!trimmed.isEmpty()) {
            edited.lines.insert(afterLastText(document.lines), u'+' + project + u' ' + trimmed);
        }
        return edited;
    }
    if (trimmed.isEmpty()) {
        edited.lines.remove(found->line);
        return edited;
    }
    edited.lines[found->line] = u'+' + project + u' ' + trimmed;
    return edited;
}

} // namespace topdo
