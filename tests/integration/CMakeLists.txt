add_executable(
    tbank_integration_tests
    tbank_market_integration_test.cpp
)

target_link_libraries(
    tbank_integration_tests
    PRIVATE
        core
        tbank
        GTest::gtest_main
)

include(GoogleTest)

gtest_discover_tests(
    tbank_integration_tests
    PROPERTIES
        LABELS "integration;tbank"
)
