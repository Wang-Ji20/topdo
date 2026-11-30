#pragma once

#include "activity.h"

#include <QDate>
#include <QObject>

namespace topdo {

// The phone's day from Android's usage records, read only. It offers what ActivityWatch offers, so
// the models take either as ActivitySource; it reads at once instead of over the network. See
// docs/design/phone.md, "Activity".
class AndroidUsage : public QObject {
    Q_OBJECT

  public:
    using QObject::QObject;

    // Reads the records of `days` days from `day`, up to now, and signals changed().
    void fetch(QDate day, int days = 1);

    [[nodiscard]] const QList<Span> &spans() const { return m_spans; }
    // The first day spans() holds the records of.
    [[nodiscard]] QDate day() const { return m_day; }
    // Whether the user granted usage access.
    [[nodiscard]] bool reachable() const { return m_reachable; }

    // Opens Android's usage access settings, where the user grants it.
    static void openSettings();

  Q_SIGNALS:
    void changed();

  private:
    QDate m_day;
    QList<Span> m_spans;
    bool m_reachable = false;
};

} // namespace topdo
