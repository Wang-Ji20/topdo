#include "merge.h"

#include <QList>

#include <optional>

namespace topdo {

namespace {

// For each line of `base`, the line of `other` it stays as in a longest common subsequence of the
// two, or nothing if it was removed or changed. The matches only ever move forward.
QList<std::optional<qsizetype>> matchLines(const QStringList &base, const QStringList &other) {
    const qsizetype rows = base.size();
    const qsizetype columns = other.size();
    // common[i][j]: the length of the longest common subsequence of base[i..] and other[j..].
    QList<QList<qsizetype>> common(rows + 1, QList<qsizetype>(columns + 1, 0));
    for (qsizetype i = rows - 1; i >= 0; --i) {
        for (qsizetype j = columns - 1; j >= 0; --j) {
            common[i][j] = base.at(i) == other.at(j) ? common[i + 1][j + 1] + 1
                                                     : std::max(common[i + 1][j], common[i][j + 1]);
        }
    }
    QList<std::optional<qsizetype>> matches(rows);
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < rows && j < columns) {
        if (base.at(i) == other.at(j)) {
            matches[i] = j;
            ++i;
            ++j;
        } else if (common[i + 1][j] >= common[i][j + 1]) {
            ++i;
        } else {
            ++j;
        }
    }
    return matches;
}

// Where the three files next agree: a line of `base` that both sides kept, at or after `from`.
// Past the last one, the ends of the three files.
struct SyncPoint {
    qsizetype base;
    qsizetype local;
    qsizetype remote;
};

SyncPoint nextSyncPoint(const QList<std::optional<qsizetype>> &toLocal,
                        const QList<std::optional<qsizetype>> &toRemote,
                        qsizetype from,
                        const SyncPoint &end) {
    for (qsizetype i = from; i < toLocal.size(); ++i) {
        const std::optional<qsizetype> local = toLocal.at(i);
        const std::optional<qsizetype> remote = toRemote.at(i);
        if (local && remote) {
            return {.base = i, .local = *local, .remote = *remote};
        }
    }
    return end;
}

// The lines of `lines` that `other` doesn't hold.
QStringList notIn(const QStringList &lines, const QStringList &other) {
    QStringList missing;
    for (const QString &line : lines) {
        if (!other.contains(line)) {
            missing.append(line);
        }
    }
    return missing;
}

// If `added` is `base` with lines only before or after it, `other` with those lines around it.
std::optional<QStringList>
aroundBase(const QStringList &base, const QStringList &added, const QStringList &other) {
    if (base.isEmpty()) {
        return std::nullopt; // lines added on both sides: mergeStretch() keeps them all
    }
    for (qsizetype at = 0; at + base.size() <= added.size(); ++at) {
        if (added.mid(at, base.size()) != base) {
            continue;
        }
        const QStringList before = added.first(at);
        const QStringList after = added.sliced(at + base.size());
        return notIn(before, other) + other + notIn(after, other);
    }
    return std::nullopt;
}

// One stretch between sync points, merged as merge3() describes.
QStringList
mergeStretch(const QStringList &base, const QStringList &local, const QStringList &remote) {
    if (local == base) {
        return remote;
    }
    if (remote == base || remote == local) {
        return local;
    }
    if (const std::optional<QStringList> merged = aroundBase(base, remote, local)) {
        return *merged;
    }
    if (const std::optional<QStringList> merged = aroundBase(base, local, remote)) {
        return *merged;
    }
    return local + notIn(remote, local);
}

} // namespace

Document merge3(const Document &base, const Document &local, const Document &remote) {
    const QList<std::optional<qsizetype>> toLocal = matchLines(base.lines, local.lines);
    const QList<std::optional<qsizetype>> toRemote = matchLines(base.lines, remote.lines);
    const SyncPoint end{
        .base = base.lines.size(),
        .local = local.lines.size(),
        .remote = remote.lines.size(),
    };
    Document merged;
    SyncPoint at{.base = 0, .local = 0, .remote = 0};
    while (true) {
        const SyncPoint next = nextSyncPoint(toLocal, toRemote, at.base, end);
        const QStringList stretch =
            mergeStretch(base.lines.mid(at.base, next.base - at.base),
                         local.lines.mid(at.local, next.local - at.local),
                         remote.lines.mid(at.remote, next.remote - at.remote));
        merged.lines.append(stretch);
        if (next.base == end.base) {
            return merged;
        }
        merged.lines.append(base.lines.at(next.base));
        at = {.base = next.base + 1, .local = next.local + 1, .remote = next.remote + 1};
    }
}

} // namespace topdo
