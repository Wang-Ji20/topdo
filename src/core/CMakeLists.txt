# Pure functions on value types: no QObject, no I/O. See docs/architecture.md.
add_library(topdocore STATIC
    completion.cpp
    completion.h
    deadlines.cpp
    deadlines.h
    document.cpp
    document.h
    edits.cpp
    edits.h
    folds.cpp
    folds.h
    gtd.cpp
    gtd.h
    journal.cpp
    journal.h
    listrows.cpp
    listrows.h
    merge.cpp
    merge.h
    outcomes.cpp
    outcomes.h
    query.cpp
    query.h
    recurring.cpp
    recurring.h
    shorthand.cpp
    shorthand.h
    timelog.cpp
    timelog.h
    todoline.cpp
    todoline.h
    todos.cpp
    todos.h
    wrapup.cpp
    wrapup.h
)
target_include_directories(topdocore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdocore PUBLIC Qt6::Core)
