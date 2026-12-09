# Generator of random todo files for property tests (see AGENTS.md, "Testing"), and a fake sync
# server for tests of the sync client.
add_library(topdotestsupport STATIC
    support/fakesyncserver.cpp
    support/fakesyncserver.h
    support/randomfile.cpp
    support/randomfile.h
)
target_include_directories(topdotestsupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_link_libraries(topdotestsupport PUBLIC Qt6::Core Qt6::Network)

# A QTest executable registered with CTest. Golden files are read from tests/data/.
function(topdo_add_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE topdocore topdostore topdocli topdotestsupport Qt6::Test)
    target_compile_definitions(${name} PRIVATE TOPDO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

topdo_add_test(tst_document core/tst_document.cpp)
topdo_add_test(tst_todos core/tst_todos.cpp)
topdo_add_test(tst_edits core/tst_edits.cpp)
topdo_add_test(tst_store store/tst_store.cpp)
topdo_add_test(tst_cli cli/tst_cli.cpp)
topdo_add_test(tst_query core/tst_query.cpp)
topdo_add_test(tst_folds core/tst_folds.cpp)
topdo_add_test(tst_gtd core/tst_gtd.cpp)
topdo_add_test(tst_recurring core/tst_recurring.cpp)
topdo_add_test(tst_shorthand core/tst_shorthand.cpp)
topdo_add_test(tst_completion core/tst_completion.cpp)
topdo_add_test(tst_deadlines core/tst_deadlines.cpp)
topdo_add_test(tst_merge core/tst_merge.cpp)
topdo_add_test(tst_timelog core/tst_timelog.cpp)
topdo_add_test(tst_outcomes core/tst_outcomes.cpp)
topdo_add_test(tst_wrapup core/tst_wrapup.cpp)
topdo_add_test(tst_journal core/tst_journal.cpp)

add_executable(tst_mcp mcp/tst_mcp.cpp)
target_link_libraries(tst_mcp PRIVATE topdomcp Qt6::Test)
add_test(NAME tst_mcp COMMAND tst_mcp)

add_executable(tst_day calendar/tst_day.cpp)
target_link_libraries(tst_day PRIVATE topdoday Qt6::Test)
add_test(NAME tst_day COMMAND tst_day)

add_executable(tst_sync sync/tst_sync.cpp)
target_link_libraries(tst_sync PRIVATE topdosync topdotestsupport Qt6::Test)
add_test(NAME tst_sync COMMAND tst_sync)

add_executable(tst_journalsync sync/tst_journalsync.cpp)
target_link_libraries(tst_journalsync PRIVATE topdosync topdotestsupport Qt6::Test)
add_test(NAME tst_journalsync COMMAND tst_journalsync)

add_executable(tst_activity activity/tst_activity.cpp)
target_link_libraries(tst_activity PRIVATE topdoactivity Qt6::Test)
add_test(NAME tst_activity COMMAND tst_activity)

add_executable(tst_wrapuppieces activity/tst_wrapuppieces.cpp)
target_link_libraries(tst_wrapuppieces PRIVATE topdowrapuppieces Qt6::Test)
add_test(NAME tst_wrapuppieces COMMAND tst_wrapuppieces)

add_executable(tst_activitywatch activity/tst_activitywatch.cpp)
target_link_libraries(tst_activitywatch PRIVATE topdoactivitywatch Qt6::Test)
add_test(NAME tst_activitywatch COMMAND tst_activitywatch)

# The QML module's C++ types, tested without QML.
add_executable(tst_todomodel qml/tst_todomodel.cpp)
target_link_libraries(tst_todomodel PRIVATE topdoqml Qt6::Test)
add_test(NAME tst_todomodel COMMAND tst_todomodel)

add_executable(tst_deadlinemodel qml/tst_deadlinemodel.cpp)
target_link_libraries(tst_deadlinemodel PRIVATE topdoqml Qt6::Test)
add_test(NAME tst_deadlinemodel COMMAND tst_deadlinemodel)

add_executable(tst_timermodel qml/tst_timermodel.cpp)
target_link_libraries(tst_timermodel PRIVATE topdoqml Qt6::Test)
add_test(NAME tst_timermodel COMMAND tst_timermodel)

add_executable(tst_wrapupmodel qml/tst_wrapupmodel.cpp)
target_link_libraries(tst_wrapupmodel PRIVATE topdoqml Qt6::Test)
add_test(NAME tst_wrapupmodel COMMAND tst_wrapupmodel)

add_executable(tst_syncobject qml/tst_syncobject.cpp)
target_link_libraries(tst_syncobject PRIVATE topdoqml topdotestsupport Qt6::Test)
add_test(NAME tst_syncobject COMMAND tst_syncobject)

# The plasmoid's QML, driven by real key presses (Qt Quick Test), offscreen, with a fixture for
# todo files; the tests are tests/qml/tst_*.qml.
find_package(Qt6 REQUIRED COMPONENTS QuickTest)
add_executable(tst_quick qml/tst_quick.cpp)
target_link_libraries(tst_quick PRIVATE Qt6::QuickTest Qt6::Qml)
target_compile_definitions(tst_quick PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
    TOPDO_QML_DIR="${QT_QML_OUTPUT_DIRECTORY}")
add_dependencies(tst_quick topdoqml)
add_test(NAME tst_quick COMMAND tst_quick)
set_tests_properties(tst_quick PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

topdo_add_test(tst_web web/tst_web.cpp)
target_link_libraries(tst_web PRIVATE topdoweb)
