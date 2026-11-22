#include "activitywatch.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace topdo {

namespace {

// ActivityWatch's default address; see docs/design/activity.md.
constexpr auto QueryUrl = "http://localhost:5600/api/0/query/";

} // namespace

ActivityWatch::ActivityWatch(QObject *parent) : QObject(parent) {}

void ActivityWatch::fetch(QDate day) {
    if (m_pending != nullptr) {
        return;
    }
    QNetworkRequest request(QUrl(QString::fromLatin1(QueryUrl)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    m_pending = m_network.post(request, dayQuery(day));
    connect(m_pending, &QNetworkReply::finished, this, [this] { receive(m_pending); });
}

void ActivityWatch::receive(QNetworkReply *reply) {
    m_pending = nullptr;
    reply->deleteLater();
    const QByteArray body = reply->readAll();
    std::expected<QList<Span>, QString> spans = parseReply(body);
    const bool answered = reply->error() == QNetworkReply::NoError && spans.has_value();
    m_reachable = answered;
    m_spans = answered ? *std::move(spans) : QList<Span>();
    Q_EMIT changed();
}

} // namespace topdo
