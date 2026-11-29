#include "homebadge.h"

#include <QCoreApplication>
#include <QJniObject>

namespace topdo {

void HomeBadge::setTitle(const QString &title) {
    if (title == m_title) {
        return;
    }
    m_title = title;
    Q_EMIT changed();
    show();
}

void HomeBadge::setDetail(const QString &detail) {
    if (detail == m_detail) {
        return;
    }
    m_detail = detail;
    Q_EMIT changed();
    show();
}

void HomeBadge::show() const {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject title = QJniObject::fromString(m_title);
    const QJniObject detail = QJniObject::fromString(m_detail);
    QJniObject::callStaticMethod<void>(
        "io/github/wangji20/topdo/BadgeWidget",
        "show",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)V",
        context.object(),
        title.object<jstring>(),
        detail.object<jstring>());
}

} // namespace topdo
