#include "activitywatch.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace topdo {

namespace {

// ActivityWatch's default address; see docs/design/activity.md.
constexpr auto ApiUrl = "http://localhost:5600/api/0/";

} // namespace

QUrl ActivityWatch::defaultUrl() { return QUrl{QString::fromLatin1(ApiUrl)}; }

ActivityWatch::ActivityWatch(QObject *parent, QUrl url) : QObject(parent), m_url(std::move(url)) {}

void ActivityWatch::fetch(QDate day, int days) {
    if (m_pending != nullptr && day == m_pendingDay && days == m_pendingDays) {
        return;
    }
    // An answer for another day: the latest question wins.
    dropPending();
    m_pendingDay = day;
    m_pendingDays = days;
    const QUrl url = m_url.resolved(QUrl{QStringLiteral("buckets/")});
    m_pending = m_network.get(QNetworkRequest(url));
    connect(m_pending, &QNetworkReply::finished, this, [this] { receiveBuckets(m_pending); });
}

void ActivityWatch::dropPending() {
    if (m_pending == nullptr) {
        return;
    }
    m_pending->disconnect(this);
    m_pending->abort();
    m_pending->deleteLater();
    m_pending = nullptr;
}

void ActivityWatch::fail() {
    m_day = m_pendingDay;
    m_reachable = false;
    m_spans.clear();
    Q_EMIT changed();
}

// The query names only the browser buckets the server has: it fails on one it doesn't.
void ActivityWatch::receiveBuckets(QNetworkReply *reply) {
    m_pending = nullptr;
    reply->deleteLater();
    const QByteArray body = reply->readAll();
    const std::expected<QStringList, QString> web = webBuckets(body);
    if (reply->error() != QNetworkReply::NoError || !web) {
        fail();
        return;
    }
    QNetworkRequest request(m_url.resolved(QUrl{QStringLiteral("query/")}));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    m_pending = m_network.post(request, dayQuery(m_pendingDay, m_pendingDays, *web));
    connect(m_pending, &QNetworkReply::finished, this, [this] { receive(m_pending); });
}

void ActivityWatch::receive(QNetworkReply *reply) {
    m_pending = nullptr;
    reply->deleteLater();
    const QByteArray body = reply->readAll();
    std::expected<QList<Span>, QString> spans = parseReply(body);
    if (reply->error() != QNetworkReply::NoError || !spans) {
        fail();
        return;
    }
    m_day = m_pendingDay;
    m_reachable = true;
    m_spans = *std::move(spans);
    Q_EMIT changed();
}

} // namespace topdo
