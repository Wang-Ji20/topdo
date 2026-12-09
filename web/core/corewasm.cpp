// core.wasm's export: the web bridge's answer() for JavaScript strings. See docs/design/web.md.
#include "bridge.h"

#include <emscripten/bind.h>

#include <string>

namespace {

std::string answer(const std::string &request) {
    const QByteArray bytes = QByteArray::fromStdString(request);
    return topdo::answer(bytes).toStdString();
}

} // namespace

EMSCRIPTEN_BINDINGS(topdo) { emscripten::function("answer", &answer); }
