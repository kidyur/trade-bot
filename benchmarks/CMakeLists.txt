

include(FetchContent)

set(
    BENCHMARK_ENABLE_TESTING
    OFF
    CACHE BOOL ""
    FORCE
)

set(
    BENCHMARK_ENABLE_GTEST_TESTS
    OFF
    CACHE BOOL ""
    FORCE
)

FetchContent_Declare(
    google_benchmark

    GIT_REPOSITORY
        https://github.com/google/benchmark.git

    GIT_TAG
        v1.9.4
)

FetchContent_MakeAvailable(
    google_benchmark
)


add_executable(
    benchmarks

    strategy_benchmark.cpp
)

target_link_libraries(
    benchmarks

    PRIVATE
        trade
        benchmark::benchmark
        benchmark::benchmark_main
)