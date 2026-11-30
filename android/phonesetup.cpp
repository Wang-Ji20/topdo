#include "phonesetup.h"

#include "androidusage.h"
#include "store.h"

#include <QFileInfo>

namespace topdo {

bool PhoneSetup::configured() const {
    const bool hasServer = !configuredSyncServer(defaultConfigFile()).isEmpty();
    return hasServer && QFileInfo::exists(defaultTokenFile());
}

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
    Q_EMIT configuredChanged();
    return {};
}

void PhoneSetup::allowUsageAccess() { AndroidUsage::openSettings(); }

} // namespace topdo
