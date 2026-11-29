#pragma once

#include "day.h"

#include <QDate>
#include <QObject>

#include <memory>

namespace topdo {

// The user's calendars, read only: on the desktop as KDE keeps them in Akonadi (KOrganizer's,
// Google's once synced), in akonadicalendar.cpp; on the phone Android's, in androidcalendar.cpp.
// Both load in the background; changed() fires when the events arrive or change. See
// docs/design/phone.md, "The calendar".
class Calendar : public QObject {
    Q_OBJECT

  public:
    explicit Calendar(QObject *parent = nullptr);
    ~Calendar() override;

    // The events of a day, recurring ones included, in sortedDay() order.
    [[nodiscard]] QList<Event> eventsOn(QDate day) const;

  Q_SIGNALS:
    void changed();

  private:
    // Akonadi's calendar, or the phone's events of the weeks around today.
    struct Source;
    std::unique_ptr<Source> m_source;
};

} // namespace topdo
