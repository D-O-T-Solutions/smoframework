cmake_minimum_required(VERSION 3.20)

set(SMO_TCP_STANDALONE OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(SmoTcpTransport LANGUAGES CXX)
    set(SMO_TCP_STANDALONE ON)
    include(CTest)
endif()

get_filename_component(SMO_TCP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET smo_foundation)
    add_subdirectory("${SMO_TCP_ROOT}/core/runtime/engine" "${CMAKE_CURRENT_BINARY_DIR}/engine")
endif()

# One implementation of the existing TCP protocol, shared with the Linux daemon.
# SecureSession and daemon/domain composition are deliberately separate targets.
add_library(smo_tcp_transport STATIC
    "${SMO_TCP_ROOT}/core/transport/transport.cpp"
    "${SMO_TCP_ROOT}/core/transport/framing.cpp"
    "${SMO_TCP_ROOT}/core/transport/tcp_transport.cpp"
    "${SMO_TCP_ROOT}/core/transport/socket_platform.cpp"
)
add_library(smo::tcp_transport ALIAS smo_tcp_transport)
target_compile_features(smo_tcp_transport PUBLIC cxx_std_20)
set_target_properties(smo_tcp_transport PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(smo_tcp_transport PUBLIC
    $<BUILD_INTERFACE:${SMO_TCP_ROOT}>
    $<BUILD_INTERFACE:${SMO_TCP_ROOT}/core>
    $<INSTALL_INTERFACE:include/smo>
)
target_link_libraries(smo_tcp_transport PUBLIC smo::foundation)
if(WIN32)
    target_link_libraries(smo_tcp_transport PUBLIC ws2_32)
endif()
if(MSVC)
    target_compile_options(smo_tcp_transport PRIVATE /W4 /permissive-)
else()
    target_compile_options(smo_tcp_transport PRIVATE -Wall -Wextra -Wpedantic)
endif()
install(TARGETS smo_tcp_transport ARCHIVE DESTINATION lib)
install(FILES "${SMO_TCP_ROOT}/core/transport/tcp_transport.hpp"
    DESTINATION include/smo/core/transport)

if(SMO_TCP_STANDALONE AND BUILD_TESTING)
    find_package(Threads REQUIRED)
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    add_executable(smo_test_tcp_portability
        "${SMO_TCP_ROOT}/tests/unit/core/transport/test_tcp_portability.cpp")
    target_link_libraries(smo_test_tcp_portability PRIVATE smo::tcp_transport Threads::Threads)
    add_test(NAME tcp_portability_model COMMAND smo_test_tcp_portability)
    add_test(NAME tcp_wire_compatibility COMMAND ${Python3_EXECUTABLE}
        "${SMO_TCP_ROOT}/tests/integration/test_tcp_portability.py"
        --binary $<TARGET_FILE:smo_test_tcp_portability>)
    set_tests_properties(tcp_portability_model tcp_wire_compatibility
        PROPERTIES LABELS smo TIMEOUT 45)
endif()
