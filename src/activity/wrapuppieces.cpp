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

// Overlapping blocks merged; abutting blocks stay separate so switching apps starts a new piece.
QList<Stretch> overlappingRuns(const QList<DayBlock> &blocks) {
    QList<Stretch> runs;
    for (const DayBlock &each : blocks) {
        if (runs.isEmpty() || each.stretch.start >= runs.last().end) {
            runs.append(each.stretch);
            continue;
        }
        runs.last().end = std::max(runs.last().end, each.stretch.end);
    }
    return runs;
}

// A stretch with `taken` removed from it.
QList<Stretch> subtract(Stretch stretch, const QList<Stretch> &taken) {
    QList<Stretch> left{stretch};
    for (const Stretch &hole : taken) {
        QList<Stretch> next;
        for (const Stretch &part : left) {
            if (hole.end <= part.start || hole.start >= part.end) {
                next.append(part);
                continue;
            }
            if (hole.start > part.start) {
                next.append({.start = part.start, .end = hole.start});
            }
            if (hole.end < part.end) {
                next.append({.start = hole.end, .end = part.end});
            }
        }
        left = next;
    }
    return left;
}

// Cuts each stretch at every sorted minute inside it.
QList<Stretch> splitAt(const QList<Stretch> &stretches, const QList<int> &cuts) {
    QList<Stretch> result;
    for (const Stretch &part : stretches) {
        int from = part.start;
        for (const int at : cuts) {
            if (at > from && at < part.end) {
                result.append({.start = from, .end = at});
                from = at;
            }
        }
        result.append({.start = from, .end = part.end});
    }
    return result;
}

// All sorted cut points: explicit cuts plus timed calendar event edges.
QList<int> allCuts(const WrapUpInput &input) {
    QList<int> cuts = input.cuts;
    for (const EventSpan &event : input.events) {
        const int start = std::clamp(event.start, 0, MinutesPerDay);
        const int end = std::clamp(event.end, 0, MinutesPerDay);
        if (start < end) {
            cuts.append(start);
            cuts.append(end);
        }
    }
    std::ranges::sort(cuts);
    cuts.erase(std::ranges::unique(cuts).begin(), cuts.end());
    return cuts;
}

// A part of a run, with the apps of the blocks in it in order, the title of the one with the most
// time in it, and where blocks start inside it.
WrapUpPiece partOf(WrapUpPiece::Kind kind,
                   Stretch part,
                   const QList<DayBlock> &blocks,
                   const QList<DayBlock> &phoneBlocks) {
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
    if (kind == WrapUpPiece::Kind::Active) {
        for (const DayBlock &each : phoneBlocks) {
            const int inside =
                std::min(each.stretch.end, part.end) - std::max(each.stretch.start, part.start);
            if (inside > 0 && !piece.phoneApps.contains(each.block->app)) {
                piece.phoneApps.append(each.block->app);
            }
        }
    }
    return piece;
}

} // namespace

QList<WrapUpPiece> wrapUpPieces(const WrapUpInput &input) {
    QList<WrapUpPiece> result;
    QList<Stretch> occupied;
    for (const Piece &piece : input.sessions) {
        if (piece.date == input.day) {
            occupied.append({.start = piece.start, .end = piece.end});
            WrapUpPiece sorted = pieceOf(piece.start, piece.end, WrapUpPiece::Kind::Session);
            sorted.session = piece.session;
            result.append(sorted);
        }
    }
    const QList<int> cuts = allCuts(input);
    const QList<DayBlock> pcBlocks = dayBlocks(input.blocks, input.day);
    const QList<DayBlock> phoneBlocks = dayBlocks(input.phoneBlocks, input.day);

    // 1. PC active pieces (outside sessions).
    QList<Stretch> pcOccupied;
    for (const Stretch &run : overlappingRuns(pcBlocks)) {
        for (const Stretch &part : splitAt(subtract(run, occupied), cuts)) {
            if (part.end - part.start >= ShortestPiece) {
                result.append(partOf(WrapUpPiece::Kind::Active, part, pcBlocks, phoneBlocks));
                pcOccupied.append(part);
            }
        }
    }
    occupied.append(pcOccupied);

    // 2. Phone pieces (outside sessions and PC active pieces).
    QList<Stretch> phoneOccupied;
    for (const Stretch &run : overlappingRuns(phoneBlocks)) {
        for (const Stretch &part : splitAt(subtract(run, occupied), cuts)) {
            if (part.end - part.start >= ShortestPiece) {
                result.append(partOf(WrapUpPiece::Kind::Phone, part, phoneBlocks, {}));
                phoneOccupied.append(part);
            }
        }
    }
    occupied.append(phoneOccupied);

    // 3. Away pieces covering the waking day [dayStart, min(dayEnd, until)].
    const int from = std::clamp(input.dayStart, 0, MinutesPerDay);
    const int to = std::clamp(std::min(input.dayEnd, input.until), 0, MinutesPerDay);
    if (from < to) {
        for (const Stretch &gap : subtract({.start = from, .end = to}, occupied)) {
            if (gap.end - gap.start < AwayMinutes) {
                continue;
            }
            for (const Stretch &part : splitAt({gap}, cuts)) {
                if (part.end - part.start >= ShortestPiece) {
                    result.append(pieceOf(part.start, part.end, WrapUpPiece::Kind::Away));
                }
            }
        }
    }

    std::ranges::stable_sort(result, {}, &WrapUpPiece::start);
    return result;
}

std::optional<int> midpointCut(int start, int end) {
    const int length = end - start;
    if (length < ShortestPiece * 2) {
        return std::nullopt;
    }
    const int mid = start + (length / 2);
    const int step = length >= 30 ? 15 : 5;
    const int snapped = ((mid + (step / 2)) / step) * step;
    if (snapped - start >= ShortestPiece && end - snapped >= ShortestPiece) {
        return snapped;
    }
    return mid;
}

} // namespace topdo
