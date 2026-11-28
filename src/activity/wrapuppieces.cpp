#include "wrapuppieces.h"

#include <algorithm>

namespace topdo {

namespace {

struct Stretch {
    int start = 0;
    int end = 0;
};

// A time of the day as minutes since its midnight, clamped to the day.
int minuteOf(const QDateTime &moment, QDate day) {
    if (moment.date() < day) {
        return 0;
    }
    if (moment.date() > day) {
        return MinutesPerDay;
    }
    const QTime time = moment.time();
    return (time.hour() * 60) + time.minute();
}

WrapUpPiece pieceOf(int start, int end, WrapUpPiece::Kind kind) {
    WrapUpPiece piece;
    piece.start = start;
    piece.end = end;
    piece.kind = kind;
    return piece;
}

// Neighbouring blocks merged: apps in order, the longest block's title, where each block starts.
QList<WrapUpPiece> activeRuns(const QList<ActivityBlock> &blocks, QDate day) {
    QList<ActivityBlock> sorted = blocks;
    std::ranges::stable_sort(sorted, {}, &ActivityBlock::start);
    QList<WrapUpPiece> runs;
    int longest = 0;
    for (const ActivityBlock &block : sorted) {
        const int start = minuteOf(block.start, day);
        const int end = minuteOf(block.end, day);
        if (runs.isEmpty() || start > runs.last().end) {
            runs.append(pieceOf(start, end, WrapUpPiece::Kind::Active));
            longest = 0;
        }
        WrapUpPiece &run = runs.last();
        run.end = std::max(run.end, end);
        if (!run.apps.contains(block.app)) {
            run.apps.append(block.app);
        }
        if (start > run.start && !run.blockStarts.contains(start)) {
            run.blockStarts.append(start);
        }
        if (end - start > longest) {
            longest = end - start;
            run.title = block.title;
        }
    }
    return runs;
}

// The gaps of at least AwayMinutes after the first run, up to `until`.
QList<WrapUpPiece> awayRuns(const QList<WrapUpPiece> &runs, int until) {
    QList<WrapUpPiece> away;
    for (qsizetype i = 0; i < runs.size(); ++i) {
        const int from = runs.at(i).end;
        const int to = i + 1 < runs.size() ? runs.at(i + 1).start : until;
        if (to - from >= AwayMinutes) {
            away.append(pieceOf(from, to, WrapUpPiece::Kind::Away));
        }
    }
    return away;
}

// A stretch without the sessions' time, cut at `cuts`.
QList<Stretch> leftOf(Stretch stretch, const QList<Stretch> &sessions, const QList<int> &cuts) {
    QList<Stretch> left{stretch};
    for (const Stretch &session : sessions) {
        QList<Stretch> next;
        for (const Stretch &part : left) {
            if (session.end <= part.start || session.start >= part.end) {
                next.append(part);
                continue;
            }
            if (session.start > part.start) {
                next.append({.start = part.start, .end = session.start});
            }
            if (session.end < part.end) {
                next.append({.start = session.end, .end = part.end});
            }
        }
        left = next;
    }
    QList<Stretch> cut;
    for (const Stretch &part : left) {
        int from = part.start;
        for (const int at : cuts) {
            if (at > from && at < part.end) {
                cut.append({.start = from, .end = at});
                from = at;
            }
        }
        cut.append({.start = from, .end = part.end});
    }
    return cut;
}

WrapUpPiece partOf(const WrapUpPiece &run, Stretch part) {
    WrapUpPiece piece = run;
    piece.start = part.start;
    piece.end = part.end;
    piece.blockStarts.clear();
    for (const int start : run.blockStarts) {
        if (start > part.start && start < part.end) {
            piece.blockStarts.append(start);
        }
    }
    return piece;
}

} // namespace

QList<WrapUpPiece> wrapUpPieces(const QList<ActivityBlock> &blocks,
                                const QList<Piece> &pieces,
                                QDate day,
                                int until,
                                const QList<int> &cuts) {
    QList<WrapUpPiece> result;
    QList<Stretch> sessions;
    for (const Piece &piece : pieces) {
        if (piece.date == day) {
            sessions.append({.start = piece.start, .end = piece.end});
            WrapUpPiece sorted = pieceOf(piece.start, piece.end, WrapUpPiece::Kind::Session);
            sorted.session = piece.session;
            result.append(sorted);
        }
    }
    QList<int> sortedCuts = cuts;
    std::ranges::sort(sortedCuts);
    const QList<WrapUpPiece> active = activeRuns(blocks, day);
    const QList<WrapUpPiece> runs = active + awayRuns(active, until);
    for (const WrapUpPiece &run : runs) {
        for (const Stretch &part :
             leftOf({.start = run.start, .end = run.end}, sessions, sortedCuts)) {
            if (part.end - part.start >= ShortestPiece) {
                result.append(partOf(run, part));
            }
        }
    }
    std::ranges::stable_sort(result, {}, &WrapUpPiece::start);
    return result;
}

} // namespace topdo
