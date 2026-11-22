#pragma once

#include <QObject>
#include <QQmlEngine>

namespace topdo {

// What the widget reads from ~/.config/topdo/topdo.conf, once, when it starts. See
// docs/design/widget.md, "Themes".
class Config : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // configuredTheme(): "plasma" or "paper".
    Q_PROPERTY(QString theme READ theme CONSTANT)

  public:
    explicit Config(QObject *parent = nullptr);

    [[nodiscard]] QString theme() const { return m_theme; }

  private:
    QString m_theme;
};

} // namespace topdo
