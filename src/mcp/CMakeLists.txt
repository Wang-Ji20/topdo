# `topdo mcp`: the MCP server for AI assistants. See docs/design/mcp.md.
add_library(topdomcp STATIC
    mcp.cpp
    mcp.h
)
target_include_directories(topdomcp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdomcp PUBLIC topdostore Qt6::Core)
target_compile_definitions(topdomcp PRIVATE TOPDO_VERSION="${PROJECT_VERSION}")
