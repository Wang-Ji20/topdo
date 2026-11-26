#pragma once

#include "activity.h"

#include <QDate>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

class QNetworkReply;

namespace topdo {

// The ActivityWatch server on this computer, read only. fetch() asks it for a day's records;
// changed() fires when the answer arrives or the server can't be reached. See
// docs/design/activity.md.
class ActivityWatch : public QObject {
    Q_OBJECT

  public:
    // The server's query address; by default ActivityWatch's own on this computer. Tests give
    // another.
    static QUrl defaultUrl();

    explicit ActivityWatch(QObject *parent = nullptr, QUrl url = defaultUrl());

    // Asks for `day`'s records, unless an answer for that day is still on its way. One on its way
    // for another day is dropped.
    void fetch(QDate day);

    [[nodiscard]] const QList<Span> &spans() const { return m_spans; }
    // The day spans() holds the records of.
    [[nodiscard]] QDate day() const { return m_day; }
    // Whether the last answer came from the server.
    [[nodiscard]] bool reachable() const { return m_reachable; }

  Q_SIGNALS:
    void changed();

  private:
    void receive(QNetworkReply *reply);

    QUrl m_url;
    QNetworkAccessManager m_network;
    QDate m_pendingDay;
    QDate m_day;
    QNetworkReply *m_pending = nullptr;
    QList<Span> m_spans;
    bool m_reachable = false;
};

} // namespace topdo
