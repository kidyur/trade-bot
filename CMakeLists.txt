cmake_minimum_required(VERSION 3.22)

project(
    trade_bot
    VERSION 0.1.0
    LANGUAGES CXX
)





set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)






find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)



find_program(SED_EXECUTABLE sed REQUIRED)






set(
    PROTO_DIR
    ${PROJECT_SOURCE_DIR}/proto
)





set(
    GENERATED_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

set(
    FIELD_BEHAVIOR_PROTO
    ${PROTO_DIR}/google/api/field_behavior.proto
)

if(NOT EXISTS ${FIELD_BEHAVIOR_PROTO})
    message(
        FATAL_ERROR
        "google/api/field_behavior.proto was not found at: "
        "${FIELD_BEHAVIOR_PROTO}"
    )
endif()






set(
    TBANK_PROTO_NAMES

    common
    instruments
    marketdata
    operations
    orders
    sandbox
    signals
    stoporders
    users
)






set(TBANK_PROTO_INPUTS)

set(PROTO_SRCS)
set(PROTO_HDRS)

foreach(PROTO_NAME IN LISTS TBANK_PROTO_NAMES)

    list(
        APPEND TBANK_PROTO_INPUTS
        ${PROTO_DIR}/${PROTO_NAME}.proto
    )

    list(
        APPEND PROTO_SRCS
        ${GENERATED_DIR}/${PROTO_NAME}.pb.cc
    )

    list(
        APPEND PROTO_HDRS
        ${GENERATED_DIR}/${PROTO_NAME}.pb.h
    )

endforeach()


set(GRPC_PROTO_INPUTS)

set(GRPC_SRCS)
set(GRPC_HDRS)

foreach(PROTO_NAME IN LISTS TBANK_PROTO_NAMES)

    list(
        APPEND GRPC_PROTO_INPUTS
        ${PROTO_DIR}/${PROTO_NAME}.proto
    )

    list(
        APPEND GRPC_SRCS
        ${GENERATED_DIR}/${PROTO_NAME}.grpc.pb.cc
    )

    list(
        APPEND GRPC_HDRS
        ${GENERATED_DIR}/${PROTO_NAME}.grpc.pb.h
    )

endforeach()




set(
    FIELD_BEHAVIOR_SRC
    ${GENERATED_DIR}/google/api/field_behavior.pb.cc
)

set(
    FIELD_BEHAVIOR_HDR
    ${GENERATED_DIR}/google/api/field_behavior.pb.h
)


set(
    ALL_GENERATED_FILES

    ${FIELD_BEHAVIOR_SRC}
    ${FIELD_BEHAVIOR_HDR}

    ${PROTO_SRCS}
    ${PROTO_HDRS}

    ${GRPC_SRCS}
    ${GRPC_HDRS}
)






add_custom_command(
    OUTPUT
        ${ALL_GENERATED_FILES}

    # Make sure output directories exist.
    COMMAND
        ${CMAKE_COMMAND}
        -E
        make_directory
        ${GENERATED_DIR}

    COMMAND
        ${CMAKE_COMMAND}
        -E
        make_directory
        ${GENERATED_DIR}/google/api

    # --------------------------------------------------------
    # Generate google/api/field_behavior.pb.*
    # --------------------------------------------------------

    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --cpp_out=${GENERATED_DIR}
        ${FIELD_BEHAVIOR_PROTO}

    # --------------------------------------------------------
    # Generate ordinary protobuf classes for T-Invest
    # --------------------------------------------------------

    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --cpp_out=${GENERATED_DIR}
        ${TBANK_PROTO_INPUTS}


    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --grpc_out=${GENERATED_DIR}
        --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>
        ${GRPC_PROTO_INPUTS}



    COMMAND
        ${SED_EXECUTABLE}
        -i
        -e "s/namespace public {/namespace public_ {/g"
        -e "s/::public::/::public_::/g"
        ${PROTO_SRCS}
        ${PROTO_HDRS}
        ${GRPC_SRCS}
        ${GRPC_HDRS}

    DEPENDS
        ${TBANK_PROTO_INPUTS}
        ${GRPC_PROTO_INPUTS}
        ${FIELD_BEHAVIOR_PROTO}

    COMMENT
        "Generating T-Invest protobuf/gRPC C++ sources"

    VERBATIM
)




add_custom_target(
    generate_tbank_proto
    DEPENDS
        ${ALL_GENERATED_FILES}
)






add_library(
    tbank_proto
    STATIC

    ${FIELD_BEHAVIOR_SRC}

    ${PROTO_SRCS}
    ${GRPC_SRCS}
)

add_dependencies(
    tbank_proto
    generate_tbank_proto
)

target_include_directories(
    tbank_proto

    PUBLIC
        ${GENERATED_DIR}
)

target_link_libraries(
    tbank_proto

    PUBLIC
        protobuf::libprotobuf
        gRPC::grpc++
)






add_library(
    trade
    STATIC

    src/client.cpp
    src/tbank_market.cpp
    src/pandas_bridge.cpp
)

target_include_directories(
    trade

    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(
    trade

    PUBLIC
        tbank_proto
)

target_compile_options(
    trade

    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)






add_executable(
    main

    src/main.cpp
)

target_link_libraries(
    main

    PRIVATE
        trade
)

target_compile_options(
    main

    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)






add_executable(
    candles_export

    tools/candles_export.cpp
)

target_link_libraries(
    candles_export

    PRIVATE
        trade
)

target_compile_options(
    candles_export

    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)






include(FetchContent)

set(
    BENCHMARK_ENABLE_TESTING
    OFF
    CACHE BOOL ""
    FORCE
)

set(
    BENCHMARK_ENABLE_GTEST_TESTS
    OFF
    CACHE BOOL ""
    FORCE
)

FetchContent_Declare(
    google_benchmark

    GIT_REPOSITORY
        https://github.com/google/benchmark.git

    GIT_TAG
        v1.9.4
)

FetchContent_MakeAvailable(
    google_benchmark
)


add_executable(
    benchmarks

    benchmarks/strategy_benchmark.cpp
)

target_link_libraries(
    benchmarks

    PRIVATE
        trade
        benchmark::benchmark
        benchmark::benchmark_main
)