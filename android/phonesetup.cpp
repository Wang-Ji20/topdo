#include "phonesetup.h"

#include "activity.h"
#include "androidusage.h"
#include "store.h"
#include "syncstate.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJniObject>
#include <QSaveFile>

namespace topdo {

bool PhoneSetup::configured() const {
    const bool hasServer = !configuredSyncServer(defaultConfigFile()).isEmpty();
    return hasServer && QFileInfo::exists(defaultTokenFile());
}

QString PhoneSetup::phoneDir() const { return defaultPhoneDir(); }

QString PhoneSetup::save(const QString &server, const QString &token) {
    if (!server.startsWith(u"https://") || token.trimmed().isEmpty()) {
        return QStringLiteral("Give the https:// address of your sync server and its token.");
    }
    const std::expected<void, QString> config = setSyncServer(defaultConfigFile(), server);
    if (!config) {
        return config.error();
    }
    const std::expected<void, QString> saved = saveToken(defaultTokenFile(), token);
    if (!saved) {
        return saved.error();
    }
    scheduleUsageUpload();
    Q_EMIT configuredChanged();
    return {};
}

void PhoneSetup::allowUsageAccess() { AndroidUsage::openSettings(); }

void PhoneSetup::exportPhoneUsage(int days) {
    if (days <= 0) {
        return;
    }
    const QDate today = QDate::currentDate();
    const QDate first = today.addDays(-(days - 1));
    AndroidUsage usage;
    usage.fetch(first, days);
    if (!usage.reachable()) {
        return;
    }
    const QString dir = defaultPhoneDir();
    QDir().mkpath(dir);
    for (int i = 0; i < days; ++i) {
        const QDate day = first.addDays(i);
        const QByteArray bytes = renderPhoneDay(usage.spans(), day).toUtf8();
        if (bytes.isEmpty()) {
            continue;
        }
        const QString path = phoneFilePath(dir, day);
        QFile existing(path);
        if (existing.open(QIODevice::ReadOnly) && existing.readAll() == bytes) {
            continue;
        }
        QSaveFile out(path);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(bytes);
            out.commit();
        }
    }
}

void PhoneSetup::scheduleUsageUpload() {
    const QString server = configuredSyncServer(defaultConfigFile());
    const std::expected<QString, QString> token = readToken(defaultTokenFile());
    if (server.isEmpty() || !token || token->isEmpty()) {
        return;
    }
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject jServer = QJniObject::fromString(server);
    const QJniObject jToken = QJniObject::fromString(*token);
    QJniObject::callStaticMethod<void>(
        "io/github/wangji20/topdo/UsageUploadJob",
        "schedule",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)V",
        context.object(),
        jServer.object<jstring>(),
        jToken.object<jstring>());
}

} // namespace topdo
