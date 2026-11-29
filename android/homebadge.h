#pragma once

#include <QObject>
#include <QQmlEngine>

namespace topdo {

// The home-screen badge's two lines (BadgeWidget.java), which the app keeps current: each change
// goes to the widget. See docs/design/phone.md, "The home-screen widget".
class HomeBadge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    // The next todo, or "all done".
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY changed)
    // The counts and the next event: "3 open · 1 late · 14:00 Dentist".
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY changed)

  public:
    using QObject::QObject;

    [[nodiscard]] QString title() const { return m_title; }
    void setTitle(const QString &title);
    [[nodiscard]] QString detail() const { return m_detail; }
    void setDetail(const QString &detail);

  Q_SIGNALS:
    void changed();

  private:
    void show() const;

    QString m_title;
    QString m_detail;
};

} // namespace topdo
