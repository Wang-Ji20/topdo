#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QTime>

namespace topdo {

// The evening wrap-up's clock rules; see docs/design/wrapup.md, "The pass".

// When a night ends: until then it belongs to the day it began on.
constexpr int NightEndsHour = 5;

// Whether `now` lies in a night: from the wrap-up time to 05:00 the next morning.
bool isNight(const QDateTime &now, QTime wrapUpTime);

// The day a wrap-up at `now` looks back on: the day before until 05:00, otherwise today.
QDate wrapUpDay(const QDateTime &now);

// The journal's question for a day: the one at the day's number (days since 1970-01-01) modulo
// their count, so a day keeps its question. Empty without questions.
QString questionOf(QDate day, const QStringList &questions);

} // namespace topdo
