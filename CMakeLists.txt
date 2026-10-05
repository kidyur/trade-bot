cmake_minimum_required(VERSION 3.22)

project(trade_bot LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# -------------------------
# Dependencies
# -------------------------

find_package(Protobuf REQUIRED)
find_package(gRPC REQUIRED)

set(CURL_USE_LIBPSL OFF)
set(CPR_USE_SYSTEM_LIB_PSL ON)

include(FetchContent)

set(CPR_USE_SYSTEM_CURL ON)

FetchContent_Declare(
    cpr
    GIT_REPOSITORY https://github.com/libcpr/cpr.git
    GIT_TAG 1.11.2
)

FetchContent_MakeAvailable(cpr)

# -------------------------
# Trade library
# -------------------------

add_library(trade
    src/client.cpp
    src/tbank_market.cpp
    src/pandas_bridge.cpp
)

target_include_directories(trade
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(trade
    PRIVATE
        gRPC::grpc++
        protobuf::libprotobuf
)

target_link_libraries(trade
    PUBLIC
        tbank_proto
)


# -------------------------
# Google Benchmark
# -------------------------

set(BENCHMARK_ENABLE_TESTING OFF)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF)

FetchContent_Declare(
    google_benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.4
)

FetchContent_MakeAvailable(google_benchmark)

add_executable(benchmarks
    benchmarks/strategy_benchmark.cpp
)

target_link_libraries(benchmarks
    PRIVATE
        trade
        benchmark::benchmark
        benchmark::benchmark_main
)

# -------------------------
# Executables
# -------------------------

add_executable(main
    src/main.cpp
)

target_compile_options(main
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

target_link_libraries(main
    PRIVATE
        trade
)

add_executable(candles_export
    tools/candles_export.cpp
)

target_link_libraries(candles_export
    PRIVATE
        trade
)

set(GENERATED_DIR
    ${PROJECT_SOURCE_DIR}/include/generated
)


# -------------------------
# Proto
# -------------------------

find_package(Protobuf REQUIRED)
find_package(gRPC REQUIRED)

set(PROTO_DIR ${PROJECT_SOURCE_DIR}/proto)
set(GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)

file(MAKE_DIRECTORY ${GENERATED_DIR})

set(PROTO_FILES
    common.proto
    instruments.proto
    marketdata.proto
    orders.proto
    operations.proto
)

set(PROTO_SRCS)
set(GRPC_SRCS)

foreach(PROTO_FILE ${PROTO_FILES})
    get_filename_component(PROTO_NAME ${PROTO_FILE} NAME_WE)

    set(PROTO_SRC ${GENERATED_DIR}/${PROTO_NAME}.pb.cc)
    set(PROTO_HDR ${GENERATED_DIR}/${PROTO_NAME}.pb.h)

    set(GRPC_SRC ${GENERATED_DIR}/${PROTO_NAME}.grpc.pb.cc)
    set(GRPC_HDR ${GENERATED_DIR}/${PROTO_NAME}.grpc.pb.h)

    add_custom_command(
        OUTPUT
            ${PROTO_SRC}
            ${PROTO_HDR}
            ${GRPC_SRC}
            ${GRPC_HDR}

        COMMAND protobuf::protoc
        ARGS
            --proto_path=${PROTO_DIR}
            --cpp_out=${GENERATED_DIR}
            --grpc_out=${GENERATED_DIR}
            --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>
            ${PROTO_DIR}/${PROTO_FILE}

        COMMAND sed -i
            -e "s/namespace public {/namespace public_ {/g"
            -e "s/::public::/::public_::/g"
            ${PROTO_SRC}
            ${PROTO_HDR}
            ${GRPC_SRC}
            ${GRPC_HDR}

        DEPENDS
            ${PROTO_DIR}/${PROTO_FILE}

        VERBATIM
    )

    list(APPEND PROTO_SRCS ${PROTO_SRC})
    list(APPEND GRPC_SRCS ${GRPC_SRC})
endforeach()

add_library(tbank_proto
    ${PROTO_SRCS}
    ${GRPC_SRCS}
)

target_include_directories(tbank_proto
    PUBLIC
        ${GENERATED_DIR}
)

target_link_libraries(tbank_proto
    PUBLIC
        protobuf::libprotobuf
        gRPC::grpc++
)