#pragma once

#include "activity.h"

#include <QDate>
#include <QNetworkAccessManager>
#include <QObject>

class QNetworkReply;

namespace topdo {

// The ActivityWatch server on this computer, read only. fetch() asks it for a day's records;
// changed() fires when the answer arrives or the server can't be reached. See
// docs/design/activity.md.
class ActivityWatch : public QObject {
    Q_OBJECT

  public:
    explicit ActivityWatch(QObject *parent = nullptr);

    // Asks for `day`'s records, unless an answer is still on its way.
    void fetch(QDate day);

    [[nodiscard]] const QList<Span> &spans() const { return m_spans; }
    // Whether the last answer came from the server.
    [[nodiscard]] bool reachable() const { return m_reachable; }

  Q_SIGNALS:
    void changed();

  private:
    void receive(QNetworkReply *reply);

    QNetworkAccessManager m_network;
    QNetworkReply *m_pending = nullptr;
    QList<Span> m_spans;
    bool m_reachable = false;
};

} // namespace topdo
