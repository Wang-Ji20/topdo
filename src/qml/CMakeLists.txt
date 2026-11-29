# The QML module the plasmoid and the phone app import: io.github.wangji20.topdo. See
# docs/architecture.md. The phone app (android/, docs/design/phone.md) builds it static and
# without the parts that need KDE's desktop: the KDE calendar, wrap-up and KWin's blur. It keeps
# the ActivityWatch client, which the project column asks for time per project.
set(TOPDO_QML_SOURCES
    config.cpp
    config.h
    deadlinemodel.cpp
    deadlinemodel.h
    projectmodel.cpp
    projectmodel.h
    sync.cpp
    sync.h
    timermodel.cpp
    timermodel.h
    todomodel.cpp
    todomodel.h
)
if(ANDROID)
    qt_add_qml_module(topdoqml STATIC
        URI io.github.wangji20.topdo
        VERSION 1.0
        SOURCES ${TOPDO_QML_SOURCES}
    )
    target_link_libraries(topdoqml PUBLIC topdostore topdoactivitywatch topdosync Qt6::Quick)
    target_include_directories(topdoqml PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    return()
endif()

qt_add_qml_module(topdoqml
    URI io.github.wangji20.topdo
    VERSION 1.0
    SOURCES
        ${TOPDO_QML_SOURCES}
        todaymodel.cpp
        todaymodel.h
        windoweffects.cpp
        windoweffects.h
        wrapupmodel.cpp
        wrapupmodel.h
)
target_link_libraries(topdoqml PUBLIC topdostore topdocalendar topdoactivitywatch topdowrapuppieces topdosync Qt6::Quick PRIVATE KF6::WindowSystem)
target_include_directories(topdoqml PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Installed in the layout of Qt's own modules: <prefix>/lib64/qt6/qml/io/github/wangji20/topdo/.
# The module's library goes into the same folder, where the plugin finds it ($ORIGIN).
set(TOPDO_QML_INSTALL_DIR ${CMAKE_INSTALL_LIBDIR}/qt6/qml/io/github/wangji20/topdo)
set_target_properties(topdoqmlplugin PROPERTIES INSTALL_RPATH "$ORIGIN")
install(TARGETS topdoqml topdoqmlplugin
    LIBRARY DESTINATION ${TOPDO_QML_INSTALL_DIR}
    NAMELINK_SKIP)
install(FILES
    ${QT_QML_OUTPUT_DIRECTORY}/io/github/wangji20/topdo/qmldir
    ${QT_QML_OUTPUT_DIRECTORY}/io/github/wangji20/topdo/topdoqml.qmltypes
    DESTINATION ${TOPDO_QML_INSTALL_DIR})
