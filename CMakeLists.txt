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

include(cmake/Options.cmake)

enable_testing()

add_subdirectory(libs)
add_subdirectory(tests)
add_subdirectory(benchmarks)
add_subdirectory(tools)
add_subdirectory(app)