# topdo on an Android phone: an app from the same core, store, sync and QML module as the
# desktop. A project of its own, because the desktop build needs KDE libraries that Android
# doesn't have. See docs/design/phone.md; build it as docs/user-manual.md describes.
cmake_minimum_required(VERSION 3.25)
project(topdo-android VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

add_subdirectory(../src/core core)
add_subdirectory(../src/store store)
add_subdirectory(../src/activity activity)
add_subdirectory(../src/sync sync)
add_subdirectory(../src/qml qml)

qt_add_executable(topdoapp main.cpp)
qt_add_qml_module(topdoapp
    URI topdo.app
    VERSION 1.0
    QML_FILES Main.qml
    SOURCES phonesetup.cpp phonesetup.h
)
target_link_libraries(topdoapp PRIVATE topdoqmlplugin topdostore Qt6::Quick Qt6::QuickControls2)
set_target_properties(topdoapp PROPERTIES
    QT_ANDROID_PACKAGE_NAME io.github.wangji20.topdo
    QT_ANDROID_APP_NAME topdo
    QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
    QT_ANDROID_TARGET_SDK_VERSION 36
)
