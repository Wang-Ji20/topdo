// The topdo executable: `topdo mcp ...` runs the MCP server, everything else the CLI. Deciding
// here keeps the two frontends apart; see docs/architecture.md.

#include "cli.h"
#include "mcp.h"

#include <QCoreApplication>

#include <cstdio>

int main(int argc, char *argv[]) {
    const QCoreApplication app(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    QTextStream out(stdout);
    QTextStream err(stderr);
    if (arguments.value(1) == u"mcp") {
        QTextStream in(stdin);
        return topdo::runMcp(arguments.mid(2), in, out, err);
    }
    return topdo::runCli(arguments, out, err);
}
