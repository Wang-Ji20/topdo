#pragma once

#include <QObject>
#include <QQmlEngine>

namespace topdo {

// The phone's setup: whether sync is set up, and setting it up, since the phone has no topdo.conf
// to edit by hand; and usage access for the today column. See docs/design/phone.md.
class PhoneSetup : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool configured READ configured NOTIFY configuredChanged)
    Q_PROPERTY(QString phoneDir READ phoneDir CONSTANT)

  public:
    using QObject::QObject;

    [[nodiscard]] bool configured() const;
    [[nodiscard]] QString phoneDir() const;

    // Writes the server into topdo.conf and the token into its file; returns why it failed, or
    // nothing.
    Q_INVOKABLE QString save(const QString &server, const QString &token);

    // Opens Android's usage access settings; the today column reads the day once it is granted.
    Q_INVOKABLE void allowUsageAccess();

    // Writes the last `days` days of Android usage into phoneDir as YYYY-MM-DD.txt so Sync
    // uploads them to the server.
    Q_INVOKABLE void exportPhoneUsage(int days = 7);

    // Schedules the periodic background UsageUploadJob through Android's JobScheduler.
    Q_INVOKABLE void scheduleUsageUpload();

  Q_SIGNALS:
    void configuredChanged();
};

} // namespace topdo
