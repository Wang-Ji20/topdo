#include "androidusage.h"

#include <QCoreApplication>
#include <QJniObject>

#include <algorithm>

namespace topdo {

namespace {

constexpr auto Reader = "io/github/wangji20/topdo/UsageReader";

// An app already in front at the first midnight came there before it: read its "front" too.
constexpr qint64 LeadSeconds = 3600;

bool allowed() {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    return QJniObject::callStaticMethod<jboolean>(
        Reader, "allowed", "(Landroid/content/Context;)Z", context.object());
}

// UsageReader.java's text of the records from `from` up to `to`.
QString readRows(const QDateTime &from, const QDateTime &to) {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject rows =
        QJniObject::callStaticObjectMethod(Reader,
                                           "rows",
                                           "(Landroid/content/Context;JJ)Ljava/lang/String;",
                                           context.object(),
                                           from.toMSecsSinceEpoch(),
                                           to.toMSecsSinceEpoch());
    return rows.toString();
}

} // namespace

void AndroidUsage::fetch(QDate day, int days) {
    const QDateTime from = QDateTime(day, QTime(0, 0)).addSecs(-LeadSeconds);
    const QDateTime dayEnd(day.addDays(days), QTime(0, 0));
    const QDateTime to = std::min(dayEnd, QDateTime::currentDateTime());
    m_day = day;
    m_reachable = allowed();
    m_spans = m_reachable ? usageSpans(readRows(from, to), to) : QList<Span>{};
    Q_EMIT changed();
}

void AndroidUsage::openSettings() {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    QJniObject::callStaticMethod<void>(
        Reader, "openSettings", "(Landroid/content/Context;)V", context.object());
}

} // namespace topdo
