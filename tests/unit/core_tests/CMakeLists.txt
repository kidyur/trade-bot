FILE(GLOB CORE_UNIT_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_executable(
    core_unit_tests
    ${CORE_UNIT_SRCS}
)

target_link_libraries(
    core_unit_tests
    PRIVATE
        core
        GTest::gtest_main
        GTest::gmock
)

include(GoogleTest)
gtest_discover_tests(core_unit_tests)
