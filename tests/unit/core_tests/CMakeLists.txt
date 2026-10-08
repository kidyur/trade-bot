file(GLOB CORE_UNIT_SRCS "*.cpp")

add_executable(core_unit_tests ${CORE_UNIT_SRCS})

target_link_libraries(
    core_unit_tests
    PRIVATE
        GTest::gtest
        GTest::gtest_main
        GTest::gmock
        core
        mocks
)

include(GoogleTest)


gtest_discover_tests(core_unit_tests)
