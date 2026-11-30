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
        Active,  // at the computer: overlapping PC blocks
        Phone,   // on the phone, outside PC activity
        Away,    // at least AwayMinutes without activity, within the waking day
        Session, // a session of time.txt: sorted already
    };

    int start = 0;
    int end = 0;
    Kind kind = Kind::Active;
    std::optional<qsizetype> session; // for Kind::Session: an index into the sessions
    QStringList apps;                 // the apps of the blocks in it, in the order they appear
    QStringList phoneApps;            // phone apps overlapping an Active piece
    QString title;                    // the title of the block with the most time in it, or empty
    QList<int> blockStarts;           // where its blocks start after its own start: X cuts there

    friend bool operator==(const WrapUpPiece &, const WrapUpPiece &) = default;
};

// A timed calendar event on the shown day, in minutes since midnight: its edges cut pieces.
struct EventSpan {
    int start = 0;
    int end = 0;

    friend bool operator==(const EventSpan &, const EventSpan &) = default;
};

// The shortest gap that becomes an away piece, the shortest piece kept after cutting, and the
// default waking day (08:00 to 23:00).
constexpr int AwayMinutes = 15;
constexpr int ShortestPiece = 5;
constexpr int DefaultDayStart = 8 * 60;
constexpr int DefaultDayEnd = 23 * 60;

struct WrapUpInput {
    QList<ActivityBlock> blocks = {};      // PC blocks
    QList<ActivityBlock> phoneBlocks = {}; // phone blocks
    QList<Piece> sessions = {};            // from sessionPieces()
    QList<EventSpan> events = {};          // calendar timed events
    QDate day = {};
    int until = MinutesPerDay;
    int dayStart = DefaultDayStart;
    int dayEnd = DefaultDayEnd;
    QList<int> cuts = {};
};

// The pieces of `input.day`, by start, never over each other:
// - every piece of a session of that day is one Kind::Session piece;
// - overlapping PC blocks form Kind::Active pieces (abutting blocks of different apps stay apart);
// - overlapping phone blocks outside PC activity form Kind::Phone pieces;
// - gaps of at least AwayMinutes within [dayStart, min(dayEnd, until)] become Kind::Away pieces;
// - timed event boundaries and `cuts` split active, phone and away pieces;
// - parts shorter than ShortestPiece are dropped.
QList<WrapUpPiece> wrapUpPieces(const WrapUpInput &input);

// A clean cut near the middle of [start, end], snapped to 15 minutes (or 5 minutes under 30
// minutes), or nothing if the stretch is too short to split into two pieces >= ShortestPiece.
std::optional<int> midpointCut(int start, int end);

} // namespace topdo
