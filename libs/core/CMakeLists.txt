
FILE(GLOB CORE_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(core
    STATIC
        ${CORE_SRCS}
)

target_include_directories(core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

