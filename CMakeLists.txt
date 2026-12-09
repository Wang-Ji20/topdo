cmake_minimum_required(VERSION 3.25)
project(topdo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for clangd and clang-tidy
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # the static libraries are linked into the QML plugin

option(TOPDO_WERROR "Treat compiler warnings as errors" OFF)
add_compile_options(-Wall -Wextra -Wpedantic)
if(TOPDO_WERROR)
    add_compile_options(-Werror)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Test Quick)
find_package(KF6WindowSystem REQUIRED)
find_package(KF6CalendarCore REQUIRED)
find_package(KPim6AkonadiCalendar REQUIRED)
qt_standard_project_setup(REQUIRES 6.5)  # also includes GNUInstallDirs
# QML modules go to build/<preset>/qml/<uri as path>/, the layout QML_IMPORT_PATH expects.
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/store)
add_subdirectory(src/calendar)
add_subdirectory(src/activity)
add_subdirectory(src/sync)
add_subdirectory(src/cli)
add_subdirectory(src/mcp)
add_subdirectory(src/web)
add_subdirectory(src/qml)
add_subdirectory(tests)

# The `topdo` command: the CLI, and the MCP server as `topdo mcp`.
add_executable(topdo src/main.cpp)
target_link_libraries(topdo PRIVATE topdocli topdomcp)
install(TARGETS topdo)

# The Plasma widget: its package goes where Plasma looks for user widgets.
install(DIRECTORY plasmoid/package/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/io.github.wangji20.topdo)
