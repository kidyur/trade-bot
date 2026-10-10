FILE(GLOB STRATEGIES_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(strategies ${STRATEGIES_SRCS})

target_include_directories(strategies
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include/
)

target_link_libraries(strategies
    PUBLIC
        core
)