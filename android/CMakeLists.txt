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
qt_policy(SET QTP0002 NEW)
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

add_subdirectory(../src/core core)
add_subdirectory(../src/store store)
add_subdirectory(../src/activity activity)
add_subdirectory(../src/calendar calendar)
add_subdirectory(../src/sync sync)
add_subdirectory(../src/qml qml)

# The columns the phone shares with the Plasma widget (docs/design/phone.md), compiled into the
# app under their own names, so they find each other as on the desktop.
set(SHARED_UI ${CMAKE_CURRENT_SOURCE_DIR}/../plasmoid/package/contents/ui)
set(SHARED_QML_FILES)
foreach(name IN ITEMS Style TodoOpen TodoRow TodoDetail TodoInput ProjectColumn ProjectCards ProjectSummary ProjectTime
                      ReviewView ColumnLabel SectionLabel DeadlineList DeadlineBars KeySheet TodayColumn DayView
                      MonthGrid Agenda UsageSummary SessionList)
    set_source_files_properties(${SHARED_UI}/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
    list(APPEND SHARED_QML_FILES ${SHARED_UI}/${name}.qml)
endforeach()

qt_add_executable(topdoapp main.cpp)
qt_add_qml_module(topdoapp
    URI topdo.app
    VERSION 1.0
    QML_FILES Main.qml ${SHARED_QML_FILES}
    SOURCES homebadge.cpp homebadge.h phonesetup.cpp phonesetup.h
)
# Android's fonts lack the panel's ▾ ▸ ↻ ☾, and Qt can't use Android's own symbol font, so the app
# brings DejaVu Sans from the build machine's fonts (openSUSE: dejavu-fonts); see the user manual.
set(DEJAVU_SANS "/usr/share/fonts/truetype/DejaVuSans.ttf" CACHE FILEPATH "DejaVu Sans, for symbols")
set_source_files_properties(${DEJAVU_SANS} PROPERTIES QT_RESOURCE_ALIAS DejaVuSans.ttf)
qt_add_resources(topdoapp fonts PREFIX /fonts FILES ${DEJAVU_SANS})

# Today's events from Android's calendar (src/calendar/androidcalendar.cpp, CalendarReader.java).
qt_add_android_permission(topdoapp NAME android.permission.READ_CALENDAR)
# How the day went, from Android's usage records (src/activity/androidusage.cpp,
# UsageReader.java); the user grants it in Android's settings.
qt_add_android_permission(topdoapp NAME android.permission.PACKAGE_USAGE_STATS)
# Periodic background upload of phone/YYYY-MM-DD.txt across reboots (UsageUploadJob.java).
qt_add_android_permission(topdoapp NAME android.permission.RECEIVE_BOOT_COMPLETED)
set_property(TARGET topdoapp PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/package)

target_link_libraries(topdoapp PRIVATE topdoqmlplugin topdostore topdoactivitysource topdosync Qt6::Quick Qt6::QuickControls2)
set_target_properties(topdoapp PROPERTIES
    QT_ANDROID_PACKAGE_NAME io.github.wangji20.topdo
    QT_ANDROID_APP_NAME topdo
    QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
    QT_ANDROID_TARGET_SDK_VERSION 36
)

# Qt talks HTTPS through OpenSSL, which Android doesn't offer to apps and Qt doesn't ship. KDAB's
# prebuilt libraries, cloned outside the repo, go into the APK; see docs/user-manual.md.
set(ANDROID_OPENSSL_DIR "$ENV{HOME}/Android/android_openssl" CACHE PATH "KDAB's android_openssl")
include(${ANDROID_OPENSSL_DIR}/android_openssl.cmake)
add_android_openssl_libraries(topdoapp)
