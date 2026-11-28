#include "wrapup.h"

namespace topdo {

namespace {

bool beforeNightEnds(QTime time) { return time.hour() < NightEndsHour; }

} // namespace

bool isNight(const QDateTime &now, QTime wrapUpTime) {
    const QTime time = now.time();
    return time >= wrapUpTime || beforeNightEnds(time);
}

QDate wrapUpDay(const QDateTime &now) {
    return beforeNightEnds(now.time()) ? now.date().addDays(-1) : now.date();
}

QString questionOf(QDate day, const QStringList &questions) {
    if (questions.isEmpty()) {
        return {};
    }
    const qint64 number = QDate(1970, 1, 1).daysTo(day);
    const qint64 count = questions.size();
    return questions.at(((number % count) + count) % count);
}

} // namespace topdo
