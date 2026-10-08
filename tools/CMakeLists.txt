add_executable(candles_export candles_export.cpp)

target_link_libraries(candles_export 
    PRIVATE
        utils
        core
        tbank
)

add_executable(tbank_client tbank_client.cpp)

target_link_libraries(tbank_client 
    PRIVATE
        core
        tbank
)