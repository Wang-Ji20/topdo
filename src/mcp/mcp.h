#pragma once

#include <QStringList>
#include <QTextStream>

namespace topdo {

// Runs `topdo mcp`: an MCP server on `in` and `out`, one JSON-RPC message per line, until `in`
// ends; see docs/design/mcp.md. `arguments` are the ones after "mcp", such as "--dir <folder>".
// Returns the exit status.
int runMcp(const QStringList &arguments, QTextStream &in, QTextStream &out, QTextStream &err);

} // namespace topdo
