#include "wrapupmodel.h"
#include "store.h"
#include "wrapup.h"

#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

constexpr auto ClockInterval = 30s;

QDate dayOf(const QString &key) { return QDate::fromString(key, Qt::ISODate); }

} // namespace

WrapUpModel::WrapUpModel(QObject *parent)
    : QObject(parent),
      m_now(QDateTime::currentDateTime()),
      m_configFile(defaultConfigFile()),
      m_wrapUpTime(configuredWrapUpTime(m_configFile)),
      m_wrappedPath(defaultWrapUpFile()),
      m_wrapped(loadReviewDate(m_wrappedPath)) {
    connect(&m_clock, &QTimer::timeout, this, &WrapUpModel::tick);
    m_clock.start(ClockInterval);
}

void WrapUpModel::setNow(const QDateTime &now) {
    m_clock.stop();
    m_now = now;
    Q_EMIT changed();
}

void WrapUpModel::setConfigFile(const QString &path) {
    if (path == m_configFile) {
        return;
    }
    m_configFile = path;
    m_wrapUpTime = configuredWrapUpTime(path);
    Q_EMIT changed();
}

void WrapUpModel::setWrappedPath(const QString &path) {
    if (path == m_wrappedPath) {
        return;
    }
    m_wrappedPath = path;
    m_wrapped = loadReviewDate(path);
    Q_EMIT changed();
}

bool WrapUpModel::night() const { return isNight(m_now, m_wrapUpTime); }

QString WrapUpModel::day() const { return wrapUpDay(m_now).toString(Qt::ISODate); }

bool WrapUpModel::wrappedUp() const { return isWrappedUp(day()); }

bool WrapUpModel::isWrappedUp(const QString &day) const {
    return m_wrapped && dayOf(day) <= *m_wrapped;
}

void WrapUpModel::markWrappedUp(const QString &day) {
    const QDate date = dayOf(day);
    if (!date.isValid() || (m_wrapped && date <= *m_wrapped)) {
        return; // an earlier day changes nothing: later ones stay wrapped up
    }
    if (!saveReviewDate(m_wrappedPath, date)) {
        return; // the badge keeps offering it
    }
    m_wrapped = date;
    Q_EMIT changed();
}

void WrapUpModel::tick() {
    m_now = QDateTime::currentDateTime();
    Q_EMIT changed();
}

} // namespace topdo
