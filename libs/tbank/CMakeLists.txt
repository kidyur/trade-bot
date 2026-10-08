add_subdirectory(proto)

add_library(tbank
    src/tbank_market.cpp
)

target_link_libraries(tbank
    PUBLIC
        core
        tbank_proto
)

target_include_directories(tbank
    PUBLIC
        ${GENERATED_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)