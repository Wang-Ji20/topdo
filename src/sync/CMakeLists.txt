# Sync with the server on Cloudflare: the client, the last version agreed on, and the journal's
# files. See docs/design/sync.md and docs/design/wrapup.md, "Sync".
add_library(topdosync STATIC
    journalsync.cpp
    journalsync.h
    syncclient.cpp
    syncclient.h
    syncstate.cpp
    syncstate.h
)
target_include_directories(topdosync PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(topdosync PUBLIC topdostore Qt6::Network)
