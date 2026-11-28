#pragma once

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QTime>
#include <QTimer>

#include <optional>

namespace topdo {

// The evening wrap-up: when it is offered and which day it looks back on, and whether that day is
// wrapped up. Days reach QML as "yyyy-MM-dd" keys. See docs/design/wrapup.md.
class WrapUpModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // The clock, moved on every 30 seconds; setting it stops the clock, for tests.
    Q_PROPERTY(QDateTime now READ now WRITE setNow NOTIFY changed)
    // The config file, for the wrap-up time; by default ~/.config/topdo/topdo.conf.
    Q_PROPERTY(QString configFile READ configFile WRITE setConfigFile NOTIFY changed)
    // The file of the last day wrapped up; by default ~/.local/state/topdo/wrapup.
    Q_PROPERTY(QString wrappedPath READ wrappedPath WRITE setWrappedPath NOTIFY changed)
    // Whether now is in a night: from the wrap-up time to 05:00 (isNight()).
    Q_PROPERTY(bool night READ night NOTIFY changed)
    // The wrap-up day: the day a night belongs to (wrapUpDay()).
    Q_PROPERTY(QString day READ day NOTIFY changed)
    // Whether the wrap-up day is wrapped up.
    Q_PROPERTY(bool wrappedUp READ wrappedUp NOTIFY changed)
    // Whether the badge offers wrap-up: a night whose day isn't wrapped up.
    Q_PROPERTY(bool offered READ offered NOTIFY changed)

  public:
    explicit WrapUpModel(QObject *parent = nullptr);

    [[nodiscard]] QDateTime now() const { return m_now; }
    void setNow(const QDateTime &now);
    [[nodiscard]] QString configFile() const { return m_configFile; }
    void setConfigFile(const QString &path);
    [[nodiscard]] QString wrappedPath() const { return m_wrappedPath; }
    void setWrappedPath(const QString &path);
    [[nodiscard]] bool night() const;
    [[nodiscard]] QString day() const;
    [[nodiscard]] bool wrappedUp() const;
    [[nodiscard]] bool offered() const { return night() && !wrappedUp(); }

    // Ctrl+Enter at the end of the pass: marks a "yyyy-MM-dd" day wrapped up.
    Q_INVOKABLE void markWrappedUp(const QString &day);
    // Whether a "yyyy-MM-dd" day is wrapped up: on or before the last day wrapped up.
    [[nodiscard]] Q_INVOKABLE bool isWrappedUp(const QString &day) const;

  Q_SIGNALS:
    void changed();

  private:
    void tick();

    QTimer m_clock;
    QDateTime m_now;
    QString m_configFile;
    QTime m_wrapUpTime;
    QString m_wrappedPath;
    std::optional<QDate> m_wrapped;
};

} // namespace topdo
