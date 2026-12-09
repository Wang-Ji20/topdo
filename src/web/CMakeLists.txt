# The web page's bridge into core: JSON in, JSON out. Built natively for its tests, and with
# Emscripten into core.wasm. See docs/design/web.md.
add_library(topdoweb STATIC
    bridge.cpp
    bridge.h
)
target_include_directories(topdoweb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdoweb PUBLIC topdocore Qt6::Core)
