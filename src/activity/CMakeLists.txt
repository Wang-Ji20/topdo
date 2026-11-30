# How the day really went, from ActivityWatch: pure rules that turn its records into blocks, and
# the client that asks its server. See docs/design/activity.md.
add_library(topdoactivity STATIC activity.cpp activity.h)
target_include_directories(topdoactivity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdoactivity PUBLIC Qt6::Core)

# Wrap-up's pieces of a day, from the blocks and the sessions of time.txt; pure. See
# docs/design/wrapup.md.
add_library(topdowrapuppieces STATIC wrapuppieces.cpp wrapuppieces.h)
target_include_directories(topdowrapuppieces PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdowrapuppieces PUBLIC topdoactivity topdocore)

# Where the models learn how the day went (activitysource.h): Android's usage records on the
# phone (docs/design/phone.md), ActivityWatch's server on the desktop.
if(ANDROID)
    add_library(topdoactivitysource STATIC androidusage.cpp androidusage.h activitysource.h)
    target_include_directories(topdoactivitysource PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(topdoactivitysource PUBLIC topdoactivity Qt6::Core)
    return()
endif()

add_library(topdoactivitywatch STATIC activitywatch.cpp activitywatch.h)
target_include_directories(topdoactivitywatch PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdoactivitywatch PUBLIC topdoactivity Qt6::Network)

add_library(topdoactivitysource INTERFACE activitysource.h)
target_link_libraries(topdoactivitysource INTERFACE topdoactivitywatch)
