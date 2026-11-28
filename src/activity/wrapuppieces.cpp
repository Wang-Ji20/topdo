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

// The blocks of the day, by start, as stretches of minutes.
struct DayBlock {
    Stretch stretch;
    const ActivityBlock *block = nullptr;
};

QList<DayBlock> dayBlocks(const QList<ActivityBlock> &blocks, QDate day) {
    QList<DayBlock> found;
    for (const ActivityBlock &block : blocks) {
        const Stretch stretch{.start = minuteOf(block.start, day), .end = minuteOf(block.end, day)};
        if (stretch.start < stretch.end) {
            found.append({.stretch = stretch, .block = &block});
        }
    }
    std::ranges::stable_sort(found, {}, [](const DayBlock &each) { return each.stretch.start; });
    return found;
}

// Neighbouring blocks merged.
QList<WrapUpPiece> activeRuns(const QList<DayBlock> &blocks) {
    QList<WrapUpPiece> runs;
    for (const DayBlock &each : blocks) {
        if (runs.isEmpty() || each.stretch.start > runs.last().end) {
            runs.append(pieceOf(each.stretch.start, each.stretch.end, WrapUpPiece::Kind::Active));
        }
        runs.last().end = std::max(runs.last().end, each.stretch.end);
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

// A part of a run, with the apps of the blocks in it in order, the title of the one with the most
// time in it, and where blocks start inside it.
WrapUpPiece partOf(WrapUpPiece::Kind kind, Stretch part, const QList<DayBlock> &blocks) {
    WrapUpPiece piece = pieceOf(part.start, part.end, kind);
    int most = 0;
    for (const DayBlock &each : blocks) {
        const int inside =
            std::min(each.stretch.end, part.end) - std::max(each.stretch.start, part.start);
        if (inside <= 0) {
            continue;
        }
        if (!piece.apps.contains(each.block->app)) {
            piece.apps.append(each.block->app);
        }
        if (inside > most) {
            most = inside;
            piece.title = each.block->title;
        }
        const int start = each.stretch.start;
        if (start > part.start && !piece.blockStarts.contains(start)) {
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
    const QList<DayBlock> ofTheDay = dayBlocks(blocks, day);
    const QList<WrapUpPiece> active = activeRuns(ofTheDay);
    const QList<WrapUpPiece> runs = active + awayRuns(active, until);
    for (const WrapUpPiece &run : runs) {
        for (const Stretch &part :
             leftOf({.start = run.start, .end = run.end}, sessions, sortedCuts)) {
            if (part.end - part.start >= ShortestPiece) {
                result.append(partOf(run.kind, part, ofTheDay));
            }
        }
    }
    std::ranges::stable_sort(result, {}, &WrapUpPiece::start);
    return result;
}

} // namespace topdo
