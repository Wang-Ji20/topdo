#How the day really went, from ActivityWatch : pure rules that turn its records into blocks, and
#the client that asks its server.See docs / design / activity.md.
add_library(topdoactivity STATIC activity.cpp activity.h)
    target_include_directories(topdoactivity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(topdoactivity PUBLIC Qt6::Core)

            add_library(topdoactivitywatch STATIC activitywatch.cpp activitywatch.h)
                target_include_directories(topdoactivitywatch PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
                    target_link_libraries(topdoactivitywatch PUBLIC topdoactivity Qt6::Network)
