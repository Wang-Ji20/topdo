#pragma once

#include "document.h"

#include <QByteArray>
#include <QString>

#include <expected>
#include <optional>

namespace topdo {

// The last version a device and the sync server agreed on: its text and the server's version
// tag (ETag). The next sync merges from it. See docs/design/sync.md.
struct SyncBase {
    Document document;
    std::optional<QByteArray> version; // nothing before the first sync
};

// Reads the base from `stateDir`; before the first sync, an empty document and no version.
std::expected<SyncBase, QString> loadBase(const QString &stateDir);

// Writes the base into `stateDir` atomically, creating the folder if needed.
std::expected<void, QString> saveBase(const QString &stateDir, const SyncBase &base);

// ~/.local/state/topdo: where the base lives.
QString defaultStateDir();

// The token in a token file, without surrounding white space, or why it can't be read.
std::expected<QString, QString> readToken(const QString &tokenFile);

} // namespace topdo
