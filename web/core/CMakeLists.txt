# core.wasm: core and the web bridge built with Emscripten for the web page. A project of its
# own, configured with Qt for WebAssembly's qt-cmake; see docs/design/web.md and
# docs/user-manual.md.
cmake_minimum_required(VERSION 3.25)
project(topdo-core-wasm VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core)

add_subdirectory(../../src/core core)
add_subdirectory(../../src/web web)

add_executable(core corewasm.cpp)
target_link_libraries(core PRIVATE topdoweb)
# An ES module that exports a factory, createCore(), for the page and for Node's tests.
target_link_options(core PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createCore
    -sENVIRONMENT=web,node
)
