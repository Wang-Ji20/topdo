#pragma once

#include "document.h"

#include <QDate>
#include <QString>
#include <QStringList>

namespace topdo {

// The journal: one Markdown file a day, written in wrap-up and in any editor. topdo only adds to
// it. See docs/design/wrapup.md, "The journal".

// The first line of a day's journal: "# 2026-11-28 Saturday".
QString journalHeading(QDate day);

// The journal with a section "## heading" and `body` under it. An empty journal starts with
// journalHeading(). A heading that isn't there yet goes at the end, after a blank line; the body
// goes at the end of its section. Every line already there stays as it is.
Document withSection(const Document &journal,
                     QDate day,
                     const QString &heading,
                     const QStringList &body = {});

} // namespace topdo
