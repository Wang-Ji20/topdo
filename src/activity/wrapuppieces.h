#pragma once

#include "activity.h"
#include "timelog.h"

#include <QDate>
#include <QList>
#include <QStringList>

#include <optional>

namespace topdo {

// A stretch of a day in wrap-up: what you sort into a tray. See docs/design/wrapup.md, "① Sort".
// Times are minutes since midnight.
struct WrapUpPiece {
    enum class Kind {
        Active,  // at the computer: neighbouring blocks
        Away,    // at least 30 minutes away, between the day's first block and its end
        Session, // a session of time.txt: sorted already
    };

    int start = 0;
    int end = 0;
    Kind kind = Kind::Active;
    std::optional<qsizetype> session; // for Kind::Session: an index into the sessions
    QStringList apps;                 // the apps of the blocks in it, in the order they appear
    QString title;                    // the title of the block with the most time in it, or empty
    QList<int> blockStarts;           // where its blocks start after its own start: X cuts there

    friend bool operator==(const WrapUpPiece &, const WrapUpPiece &) = default;
};

// The shortest gap that is an away piece, and the shortest piece at all: a session written to the
// minute leaves slivers of the 15-minute blocks beside it.
constexpr int AwayMinutes = 30;
constexpr int ShortestPiece = 5;

// The pieces of `day`, by start, never over each other:
// - every piece of a session of that day (`pieces`, from sessionPieces()) is one piece;
// - neighbouring blocks form an active piece, and a gap of at least AwayMinutes between the first
//   block and `until` (now, or the day's end) an away piece, both without the sessions' time;
// - `cuts` (minutes) split the active and away pieces there, as X and the mouse do;
// - what is left shorter than ShortestPiece is dropped.
QList<WrapUpPiece> wrapUpPieces(const QList<ActivityBlock> &blocks,
                                const QList<Piece> &pieces,
                                QDate day,
                                int until,
                                const QList<int> &cuts);

} // namespace topdo
