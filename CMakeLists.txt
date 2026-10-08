cmake_minimum_required(VERSION 3.22)

project(
    trade_bot
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)
find_program(SED_EXECUTABLE sed REQUIRED)


option(
    NATIVE_OPTIMIZATION
    "Optimize Release build for current CPU"
    OFF
)

if (NATIVE_OPTIMIZATION)
    add_compile_options(
        $<$<CONFIG:Release>:-march=native>
        $<$<CONFIG:Release>:-mtune=native>
        $<$<CONFIG:Release>:-flto>
    )
endif()

add_subdirectory(proto)


add_library(trade
    STATIC
        src/client.cpp
        src/tbank_market.cpp
        src/pandas_bridge.cpp
)

target_include_directories(trade
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(trade
    PUBLIC
        tbank_proto
)

target_compile_options(
    trade

    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)


add_executable(main src/main.cpp)

target_link_libraries(main
    PRIVATE
        trade
)

target_compile_options(main
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -O3
        -flto
        -march=native
        -mtune=native
)

enable_testing()

add_subdirectory(tests)
add_subdirectory(benchmarks)
add_subdirectory(tools)
