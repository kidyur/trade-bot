cmake_minimum_required(VERSION 3.22)
project(trade_bot)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Отключаем libpsl для curl, который собирает cpr
set(CURL_USE_LIBPSL OFF)
# Указываем cpr использовать системный curl (или собирать свой без libpsl)
set(CPR_USE_SYSTEM_LIB_PSL ON)
include(FetchContent)
FetchContent_Declare(cpr GIT_REPOSITORY https://github.com/libcpr/cpr.git
                         GIT_TAG f091b2c) # Replace with your desired git commit from: https://github.com/libcpr/cpr/releases
FetchContent_MakeAvailable(cpr)


add_executable(main src/main.cpp)


target_link_libraries(main PRIVATE cpr::cpr)


