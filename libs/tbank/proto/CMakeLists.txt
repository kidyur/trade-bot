find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)
find_program(SED_EXECUTABLE sed REQUIRED)

set(PROTO_DIR
    ${PROJECT_SOURCE_DIR}/libs/tbank/proto
)

set(GENERATED_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

set(TBANK_GENERATED_DIR
    ${GENERATED_DIR}/tbank_proto
)

set(FIELD_BEHAVIOR_PROTO
    ${PROTO_DIR}/google/api/field_behavior.proto
)

if(NOT EXISTS ${FIELD_BEHAVIOR_PROTO})
    message(
        FATAL_ERROR
        "google/api/field_behavior.proto was not found at: "
        "${FIELD_BEHAVIOR_PROTO}"
    )
endif()


# ------------------------------------------------------------
# Find all T-Invest .proto files
# ------------------------------------------------------------

file(
    GLOB
    TBANK_PROTO_INPUTS
    CONFIGURE_DEPENDS
    "${PROTO_DIR}/*.proto"
)


# ------------------------------------------------------------
# Generated files
# ------------------------------------------------------------

set(PROTO_SRCS)
set(PROTO_HDRS)

set(GRPC_SRCS)
set(GRPC_HDRS)


foreach(PROTO_FILE IN LISTS TBANK_PROTO_INPUTS)
    get_filename_component(
        PROTO_NAME
        ${PROTO_FILE}
        NAME_WE
    )

    list(
        APPEND PROTO_SRCS
        ${TBANK_GENERATED_DIR}/${PROTO_NAME}.pb.cc
    )

    list(
        APPEND PROTO_HDRS
        ${TBANK_GENERATED_DIR}/${PROTO_NAME}.pb.h
    )

    list(
        APPEND GRPC_SRCS
        ${TBANK_GENERATED_DIR}/${PROTO_NAME}.grpc.pb.cc
    )

    list(
        APPEND GRPC_HDRS
        ${TBANK_GENERATED_DIR}/${PROTO_NAME}.grpc.pb.h
    )

endforeach()


# ------------------------------------------------------------
# google/api/field_behavior.proto
# ------------------------------------------------------------

set(
    FIELD_BEHAVIOR_SRC
    ${TBANK_GENERATED_DIR}/google/api/field_behavior.pb.cc
)

set(
    FIELD_BEHAVIOR_HDR
    ${TBANK_GENERATED_DIR}/google/api/field_behavior.pb.h
)


# ------------------------------------------------------------
# All generated files
# ------------------------------------------------------------

set(
    ALL_GENERATED_FILES

    ${FIELD_BEHAVIOR_SRC}
    ${FIELD_BEHAVIOR_HDR}

    ${PROTO_SRCS}
    ${PROTO_HDRS}

    ${GRPC_SRCS}
    ${GRPC_HDRS}
)


# ------------------------------------------------------------
# Generate protobuf / gRPC
# ------------------------------------------------------------

add_custom_command(
    OUTPUT
        ${ALL_GENERATED_FILES}

    COMMAND
        ${CMAKE_COMMAND}
        -E
        make_directory
        ${TBANK_GENERATED_DIR}

    COMMAND
        ${CMAKE_COMMAND}
        -E
        make_directory
        ${TBANK_GENERATED_DIR}/google/api


    # --------------------------------------------------------
    # google/api/field_behavior.proto
    # --------------------------------------------------------

    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --cpp_out=${TBANK_GENERATED_DIR}
        ${FIELD_BEHAVIOR_PROTO}


    # --------------------------------------------------------
    # Ordinary protobuf generation
    # --------------------------------------------------------

    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --cpp_out=${TBANK_GENERATED_DIR}
        ${TBANK_PROTO_INPUTS}


    # --------------------------------------------------------
    # gRPC generation
    # --------------------------------------------------------

    COMMAND
        protobuf::protoc

    ARGS
        --proto_path=${PROTO_DIR}
        --grpc_out=${TBANK_GENERATED_DIR}
        --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>
        ${TBANK_PROTO_INPUTS}


    # --------------------------------------------------------
    # Fix C++ keyword "public"
    # --------------------------------------------------------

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
        ${FIELD_BEHAVIOR_PROTO}

    COMMENT
        "Generating T-Invest protobuf/gRPC C++ sources"

    VERBATIM
)


# ------------------------------------------------------------
# Generation target
# ------------------------------------------------------------

add_custom_target(
    generate_tbank_proto

    DEPENDS
        ${ALL_GENERATED_FILES}
)


# ------------------------------------------------------------
# tbank_proto library
# ------------------------------------------------------------

add_library(tbank_proto
    STATIC
        ${FIELD_BEHAVIOR_SRC}
        ${PROTO_SRCS}
        ${GRPC_SRCS}
)

add_dependencies(
    tbank_proto
    generate_tbank_proto
)

message(GENERATED_DIR: ${GENERATED_DIR})

target_include_directories(tbank_proto
    PUBLIC
        ${GENERATED_DIR}
    PRIVATE
        ${TBANK_GENERATED_DIR}
)

target_link_libraries(tbank_proto
    PUBLIC
        protobuf::libprotobuf
        gRPC::grpc++
)