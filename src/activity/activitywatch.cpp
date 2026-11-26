#include "activitywatch.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace topdo {

namespace {

// ActivityWatch's default address; see docs/design/activity.md.
constexpr auto QueryUrl = "http://localhost:5600/api/0/query/";

} // namespace

QUrl ActivityWatch::defaultUrl() { return QUrl{QString::fromLatin1(QueryUrl)}; }

ActivityWatch::ActivityWatch(QObject *parent, QUrl url) : QObject(parent), m_url(std::move(url)) {}

void ActivityWatch::fetch(QDate day, int days) {
    if (m_pending != nullptr && day == m_pendingDay && days == m_pendingDays) {
        return;
    }
    if (m_pending != nullptr) {
        // The answer for another day: the latest question wins.
        m_pending->disconnect(this);
        m_pending->abort();
        m_pending->deleteLater();
    }
    m_pendingDay = day;
    m_pendingDays = days;
    QNetworkRequest request(m_url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    m_pending = m_network.post(request, dayQuery(day, days));
    connect(m_pending, &QNetworkReply::finished, this, [this] { receive(m_pending); });
}

void ActivityWatch::receive(QNetworkReply *reply) {
    m_pending = nullptr;
    m_day = m_pendingDay;
    reply->deleteLater();
    const QByteArray body = reply->readAll();
    std::expected<QList<Span>, QString> spans = parseReply(body);
    const bool answered = reply->error() == QNetworkReply::NoError && spans.has_value();
    m_reachable = answered;
    m_spans = answered ? *std::move(spans) : QList<Span>();
    Q_EMIT changed();
}

} // namespace topdo
