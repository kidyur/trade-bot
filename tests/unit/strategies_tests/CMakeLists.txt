file(GLOB STRATEGIES_UNIT_SRCS "*.cpp")

add_executable(strategies_unit_tests ${STRATEGIES_UNIT_SRCS})

target_link_libraries(
    strategies_unit_tests
    PRIVATE
        GTest::gtest
        GTest::gtest_main
        GTest::gmock
        core
        mocks
        strategies
)

include(GoogleTest)



gtest_discover_tests(strategies_unit_tests)
