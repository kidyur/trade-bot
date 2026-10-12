FILE(GLOB INTERACT_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(interact ${INTERACT_SRCS})

target_include_directories(interact
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(interact
    PUBLIC
        core
        tbank
        strategies
)