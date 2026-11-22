#pragma once

#include <QObject>
#include <QQmlEngine>

namespace topdo {

// The phone's first screen: whether sync is set up, and setting it up, since the phone has no
// topdo.conf to edit by hand. See docs/design/phone.md.
class PhoneSetup : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool configured READ configured NOTIFY configuredChanged)

  public:
    using QObject::QObject;

    [[nodiscard]] bool configured() const;

    // Writes the server into topdo.conf and the token into its file; returns why it failed, or
    // nothing.
    Q_INVOKABLE QString save(const QString &server, const QString &token);

  Q_SIGNALS:
    void configuredChanged();
};

} // namespace topdo
