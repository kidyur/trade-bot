include(FetchContent)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
)

FetchContent_MakeAvailable(googletest)

add_executable(
    unit_tests
    client_test.cpp
)

target_link_libraries(
    unit_tests
    PRIVATE
        trade
        GTest::gtest
        GTest::gtest_main
        GTest::gmock
)

include(GoogleTest)

gtest_discover_tests(unit_tests)