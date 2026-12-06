FILE(GLOB STRATEGIES_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)

set(PREDICTION_PROTO_DIR "${PROJECT_SOURCE_DIR}/ml")
set(PREDICTION_PROTO "${PREDICTION_PROTO_DIR}/prediction.proto")
set(PREDICTION_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(PREDICTION_GENERATED_FILES
    "${PREDICTION_GENERATED_DIR}/prediction.pb.cc"
    "${PREDICTION_GENERATED_DIR}/prediction.pb.h"
    "${PREDICTION_GENERATED_DIR}/prediction.grpc.pb.cc"
    "${PREDICTION_GENERATED_DIR}/prediction.grpc.pb.h"
)

add_custom_command(
    OUTPUT ${PREDICTION_GENERATED_FILES}
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PREDICTION_GENERATED_DIR}"
    COMMAND protobuf::protoc
        "--proto_path=${PREDICTION_PROTO_DIR}"
        "--cpp_out=${PREDICTION_GENERATED_DIR}"
        "--grpc_out=${PREDICTION_GENERATED_DIR}"
        "--plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>"
        "${PREDICTION_PROTO}"
    DEPENDS "${PREDICTION_PROTO}" protobuf::protoc gRPC::grpc_cpp_plugin
    VERBATIM
)

add_library(strategies ${STRATEGIES_SRCS} ${PREDICTION_GENERATED_FILES})

target_include_directories(strategies
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include/
    PRIVATE
        "${PREDICTION_GENERATED_DIR}"
)

target_link_libraries(strategies
    PUBLIC
        core
    PRIVATE
        gRPC::grpc++
        protobuf::libprotobuf
)
