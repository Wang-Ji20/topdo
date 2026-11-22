# The `topdo` command. The library holds everything but main(), so tests can call runCli().
add_library(topdocli STATIC
    cli.cpp
    cli.h
)
target_include_directories(topdocli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdocli PUBLIC topdostore topdosync Qt6::Core)
