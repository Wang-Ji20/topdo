#include "randomfile.h"

#include <QByteArrayList>

namespace topdo::test {

namespace {

QByteArray pick(QRandomGenerator &random, const QByteArrayList &choices) {
    const auto index = random.bounded(static_cast<int>(choices.size()));
    return choices.at(index);
}

QByteArray randomText(QRandomGenerator &random) {
    static const QByteArrayList words = {
        "Write",
        "report",
        "call",
        "+Work",
        "+Home",
        "@phone",
        "@waiting",
        "@someday",
        "wait:2026-12-01",
        "t:2026-11-26",
        "t:2026-12-01",
        "rec:+1w",
        "rec:1m",
        "rec:0d",
        "due:2026-11-21",
        "due:2026-13-40",
        "id:1",
        "id:2",
        "p:1",
        "p:2",
        "p:3",
        "pri:A",
        "pri:",
        "Ünïcödé",
        "中文",
        "x",
        "(A)",
        "2026-11-20",
        "a:b:c",
        "\t",
        "https://x.y",
    };
    const int count = random.bounded(6);
    QByteArrayList chosen;
    for (int i = 0; i < count; ++i) {
        chosen.append(pick(random, words));
    }
    return chosen.join(pick(random, {" ", " ", "  "}));
}

QByteArray randomTodo(QRandomGenerator &random) {
    const QByteArray done = pick(random, {"", "", "x ", "x ", "X ", "x"});
    const QByteArray priority = pick(random, {"", "", "(A) ", "(Z) ", "(b) ", "(A)"});
    const QByteArray completed = pick(random, {"", "2026-11-20 ", "2026-1-2 "});
    const QByteArray created = pick(random, {"", "", "2026-11-18 "});
    const QByteArray text = randomText(random);
    return done + priority + completed + created + text;
}

QByteArray randomLine(QRandomGenerator &random) {
    if (random.bounded(5) == 0) {
        return pick(random, {"", "", "   ", "\t"});
    }
    return randomTodo(random);
}

QByteArray randomClock(QRandomGenerator &random) {
    const int minute = random.bounded(24 * 60);
    return QByteArray::number(minute / 60).rightJustified(2, '0') + ':' +
           QByteArray::number(minute % 60).rightJustified(2, '0');
}

// A time.txt line: mostly sessions, some running, some that break the rules.
QByteArray randomSessionLine(QRandomGenerator &random) {
    if (random.bounded(6) == 0) {
        return pick(random,
                    {
                        "",
                        "   ",
                        "notes",
                        "2026-11-27 9:30-10:00 +Odd",
                        "2026-11-27 +A",
                        "2026-11-27 11:00-10:00 +Back",
                        "2026-11-27 23:00-24:30 +Late",
                        "2026-11-27 10:00-11:00 no project",
                        " 2026-11-27 10:00-11:00 +X",
                    });
    }
    const QByteArray date = pick(random, {"2026-11-26", "2026-11-27", "2026-11-27", "2026-11-28"});
    const QByteArray start = randomClock(random);
    const QByteArray end =
        random.bounded(5) == 0 ? "" : pick(random, {randomClock(random), "24:00"});
    const QByteArray project = pick(random, {"+AidWalk", "+topdo", "+中文"});
    const QByteArray note = pick(random, {"", " reading", " +Other @desk", " due:2026-12-01"});
    return date + ' ' + start + '-' + end + ' ' + project + note;
}

} // namespace

QByteArray randomTimeFile(QRandomGenerator &random) {
    QByteArray file;
    const int lineCount = random.bounded(15);
    for (int i = 0; i < lineCount; ++i) {
        file.append(randomSessionLine(random));
        file.append('\n');
    }
    return file;
}

QByteArray randomTodoFile(QRandomGenerator &random) {
    QByteArray file;
    const int lineCount = random.bounded(30);
    for (int i = 0; i < lineCount; ++i) {
        file.append(randomLine(random));
        file.append('\n');
    }
    return file;
}

} // namespace topdo::test
