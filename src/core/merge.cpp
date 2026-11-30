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

// A line a conflicting stretch keeps, with how many lines of `base` come before it on its side:
// where it sat among the lines both sides started from.
struct Placed {
    QString line;
    qsizetype after;
};

// The lines of `side` that a conflicting stretch keeps: those `base` doesn't hold (new or changed
// on this side) and those `other` holds too. A line of `base` that `other` removed or changed
// stays out.
QList<Placed>
keptLines(const QStringList &base, const QStringList &side, const QStringList &other) {
    QList<Placed> kept;
    qsizetype after = 0;
    for (const QString &line : side) {
        const bool inBase = base.contains(line);
        if (!inBase || other.contains(line)) {
            kept.append({.line = line, .after = after});
        }
        if (inBase) {
            ++after;
        }
    }
    return kept;
}

QStringList textOf(const QList<Placed> &lines) {
    QStringList text;
    for (const Placed &placed : lines) {
        text.append(placed.line);
    }
    return text;
}

// Two runs of lines that fall between the same lines both sides hold, in the order of the base
// lines before them; `local`'s first where they sit at the same place.
QStringList interleave(const QList<Placed> &local, const QList<Placed> &remote) {
    QStringList merged;
    qsizetype j = 0;
    for (const Placed &line : local) {
        while (j < remote.size() && remote.at(j).after < line.after) {
            merged.append(remote.at(j++).line);
        }
        merged.append(line.line);
    }
    for (; j < remote.size(); ++j) {
        merged.append(remote.at(j).line);
    }
    return merged;
}

// A stretch both sides changed differently: both sides' kept lines (see keptLines()), each line
// both hold once, and the rest between them in the order they sat in. So an edit on one side
// neither brings back the old version of a line the other side edited, nor moves a line.
QStringList keepBoth(const QStringList &base, const QStringList &local, const QStringList &remote) {
    const QList<Placed> fromLocal = keptLines(base, local, remote);
    const QList<Placed> fromRemote = keptLines(base, remote, local);
    const QStringList localText = textOf(fromLocal);
    const QList<std::optional<qsizetype>> shared = matchLines(localText, textOf(fromRemote));
    QStringList merged;
    QList<Placed> localRun;
    qsizetype j = 0;
    const auto remoteRunUpTo = [&](qsizetype end) {
        QList<Placed> run;
        for (; j < end; ++j) {
            if (!localText.contains(fromRemote.at(j).line)) {
                run.append(fromRemote.at(j));
            }
        }
        return run;
    };
    for (qsizetype i = 0; i < fromLocal.size(); ++i) {
        const std::optional<qsizetype> match = shared.at(i);
        if (!match) {
            localRun.append(fromLocal.at(i));
            continue;
        }
        merged.append(interleave(localRun, remoteRunUpTo(*match)));
        merged.append(fromLocal.at(i).line);
        localRun.clear();
        j = *match + 1;
    }
    merged.append(interleave(localRun, remoteRunUpTo(fromRemote.size())));
    return merged;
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
    return keepBoth(base, local, remote);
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
