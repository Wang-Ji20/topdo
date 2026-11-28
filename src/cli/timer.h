#pragma once

#include <QStringList>
#include <QTextStream>

#include <expected>

namespace topdo {

// `topdo timer`, with `arguments` after the command name; see docs/design/timer.md. `timeFile` is
// time.txt. Returns the exit status, or a usage error's message.
std::expected<int, QString> timerCommand(const QString &timeFile,
                                         const QStringList &arguments,
                                         QTextStream &out,
                                         QTextStream &err);

} // namespace topdo
