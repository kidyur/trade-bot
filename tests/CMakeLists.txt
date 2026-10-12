include(FetchContent)

add_subdirectory(unit)
add_subdirectory(mocks)
add_subdirectory(integration)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
)

FetchContent_MakeAvailable(googletest)

include(GoogleTest)
