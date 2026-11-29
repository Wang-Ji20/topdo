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

// Each synced file has its own base in `stateDir`: base.txt and version for todo.txt, as before
// deadlines came, and <name>-base.txt and <name>-version for another, such as ddl-base.txt for
// ddl.txt, or journal/2026-11-28-base.txt for journal/2026-11-28.md. `name` is the file's name,
// as the server knows it.

// Reads the base of a file; before its first sync, an empty document and no version.
std::expected<SyncBase, QString> loadBase(const QString &stateDir, const QString &name);

// Writes the base of a file atomically, creating the folder if needed.
std::expected<void, QString>
saveBase(const QString &stateDir, const QString &name, const SyncBase &base);

// ~/.local/state/topdo: where the base lives.
QString defaultStateDir();

// The token in a token file, without surrounding white space, or why it can't be read.
std::expected<QString, QString> readToken(const QString &tokenFile);

} // namespace topdo
