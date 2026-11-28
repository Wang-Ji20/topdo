#pragma once

#include <QByteArray>
#include <QRandomGenerator>

namespace topdo::test {

// A random todo file for property tests: todo.txt lines with and without done marks, priorities,
// dates, projects and tags (valid and not), and blank lines, as UTF-8 with "\n" line endings and a
// final newline. The
// same generator state always gives the same file, so a failure can be replayed from its seed.
QByteArray randomTodoFile(QRandomGenerator &random);

// A random time.txt for property tests (docs/design/timer.md): sessions, finished and running, on
// three days, some over each other, and lines that break the rules.
QByteArray randomTimeFile(QRandomGenerator &random);

} // namespace topdo::test
