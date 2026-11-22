#Sync with the server on Cloudflare : the client and the last version agreed on.
#See docs / design / sync.md.
add_library(topdosync STATIC syncclient.cpp syncclient.h syncstate.cpp syncstate.h)
    target_include_directories(topdosync PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(topdosync PUBLIC topdostore Qt6::Network)
