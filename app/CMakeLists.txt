add_executable(app main.cpp)

target_link_libraries(app
    PRIVATE
        core
        interact
)

add_executable(trade-sandbox sandbox_main.cpp)

target_link_libraries(trade-sandbox PRIVATE core strategies tbank)
