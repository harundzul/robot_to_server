cmake_minimum_required(VERSION 3.10)
project(ros_server)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ─── Dependencies ─────────────────────────────────────────────────────────────
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(Protobuf REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)

# Use pkg-config — it knows ALL transitive deps (absl, gpr, address_sorting, etc.)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GRPC    REQUIRED grpc)
pkg_check_modules(GRPCPP  REQUIRED grpc++)

# grpc_cpp_plugin — needed at build time to generate service stubs
find_program(GRPC_CPP_PLUGIN NAMES grpc_cpp_plugin REQUIRED)

# ─── Proto code generation ────────────────────────────────────────────────────
set(PROTO_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/proto")
set(PROTO_FILE "${PROTO_DIR}/my_service.proto")
set(PROTO_OUT  "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY ${PROTO_OUT})

get_filename_component(PROTO_NAME ${PROTO_FILE} NAME_WE)

set(PROTO_SRCS "${PROTO_OUT}/${PROTO_NAME}.pb.cc")
set(PROTO_HDRS "${PROTO_OUT}/${PROTO_NAME}.pb.h")
set(GRPC_SRCS  "${PROTO_OUT}/${PROTO_NAME}.grpc.pb.cc")
set(GRPC_HDRS  "${PROTO_OUT}/${PROTO_NAME}.grpc.pb.h")

add_custom_command(
  OUTPUT  ${PROTO_SRCS} ${PROTO_HDRS} ${GRPC_SRCS} ${GRPC_HDRS}
  COMMAND ${Protobuf_PROTOC_EXECUTABLE}
    --proto_path   ${PROTO_DIR}
    --cpp_out      ${PROTO_OUT}
    --grpc_out     ${PROTO_OUT}
    --plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN}
    ${PROTO_FILE}
  DEPENDS ${PROTO_FILE}
  COMMENT "Generating protobuf/gRPC sources from ${PROTO_NAME}.proto"
)

add_custom_target(generate_proto_sources ALL
  DEPENDS ${PROTO_SRCS} ${PROTO_HDRS} ${GRPC_SRCS} ${GRPC_HDRS}
)

# ─── Executable ───────────────────────────────────────────────────────────────
add_executable(ros_server_node
  src/main.cpp
  src/grpc_server.cpp
  src/stream_call.cpp
  ${PROTO_SRCS}
  ${GRPC_SRCS}
)

target_include_directories(ros_server_node PRIVATE
  include
  ${PROTO_OUT}
  ${Protobuf_INCLUDE_DIRS}
  ${GRPCPP_INCLUDE_DIRS}     # ← pkg-config provides these
)

# pkg-config variables carry the full transitive closure of -l flags
target_link_libraries(ros_server_node
  ${GRPCPP_LINK_LIBRARIES}   # ← expands to grpc++ + grpc + gpr + all absl libs
  ${Protobuf_LIBRARIES}
)

target_link_options(ros_server_node PRIVATE
  ${GRPCPP_LDFLAGS_OTHER}
)

ament_target_dependencies(ros_server_node
  rclcpp
  sensor_msgs
  nav_msgs
  geometry_msgs
)

add_dependencies(ros_server_node generate_proto_sources)

# ─── Install ──────────────────────────────────────────────────────────────────
install(TARGETS ros_server_node
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()