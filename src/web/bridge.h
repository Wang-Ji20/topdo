#pragma once

#include <QByteArray>

namespace topdo {

// The web page's one way into core (docs/design/web.md, "The web bridge"): a JSON request in, a
// JSON answer out. The request's "call" names what to do:
//
//   listView   {file, today, view, filter, shown: {done, earlierDone, later}, folds}
//              -> {rows: [...], later, earlierDone}
//   applyEdit  {file, today, view, edit: {kind, number, text, done}}
//              -> {file}
//   merge      {base, local, remote}
//              -> {file}
//
// A request that can't be answered gets {error}. The page's types for these are in
// web/src/topdo.ts; the golden files in tests/data/web/ hold both sides to them.
QByteArray answer(const QByteArray &request);

} // namespace topdo
