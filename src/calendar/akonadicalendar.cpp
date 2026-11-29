#include "calendar.h"

#include <Akonadi/CollectionColorAttribute>
#include <Akonadi/ETMCalendar>
#include <KCalendarCore/Event>
#include <KCalendarCore/OccurrenceIterator>

namespace topdo {

namespace {

// The calendar an incidence comes from: its name and colour ("#rrggbb", or empty).
std::pair<QString, QString> calendarOf(const Akonadi::ETMCalendar &calendar,
                                       const KCalendarCore::Incidence::Ptr &incidence) {
    const Akonadi::Item item = calendar.item(incidence);
    const Akonadi::Collection collection = calendar.collection(item.parentCollection().id());
    const auto *colour = collection.attribute<Akonadi::CollectionColorAttribute>();
    const bool coloured = colour != nullptr && colour->color().isValid();
    return {collection.displayName(), coloured ? colour->color().name() : QString()};
}

} // namespace

struct Calendar::Source {
    Akonadi::ETMCalendar *calendar;
};

Calendar::Calendar(QObject *parent)
    : QObject(parent),
      m_source(std::make_unique<Source>(
          new Akonadi::ETMCalendar({KCalendarCore::Event::eventMimeType()}, this))) {
    // Otherwise the calendar holds only the collections ticked in its own selection, which is
    // empty: no events at all. topdo shows every calendar.
    m_source->calendar->setCollectionFilteringEnabled(false);
    connect(m_source->calendar, &Akonadi::ETMCalendar::calendarChanged, this, &Calendar::changed);
}

Calendar::~Calendar() = default;

QList<Event> Calendar::eventsOn(QDate day) const {
    const QDateTime start(day, QTime(0, 0));
    const QDateTime end = start.addDays(1).addMSecs(-1);
    QList<Event> events;
    KCalendarCore::OccurrenceIterator occurrences(*m_source->calendar, start, end);
    while (occurrences.hasNext()) {
        occurrences.next();
        const KCalendarCore::Incidence::Ptr incidence = occurrences.incidence();
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeEvent) {
            continue;
        }
        const QDateTime from = occurrences.occurrenceStartDate().toLocalTime();
        const auto [calendar, colour] = calendarOf(*m_source->calendar, incidence);
        const Event event{
            .title = incidence->summary(),
            .start = from,
            .end = incidence->endDateForStart(from).toLocalTime(),
            .allDay = incidence->allDay(),
            .location = incidence->location(),
            .calendar = calendar,
            .colour = colour,
        };
        if (happensOn(event, day)) { // the iterator also yields events that end at midnight
            events.append(event);
        }
    }
    return sortedDay(events);
}

} // namespace topdo
