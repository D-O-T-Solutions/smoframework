cmake_minimum_required(VERSION 3.20)

set(SMO_RUNTIME_ENGINE_STANDALONE OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(SmoRuntimeEngine VERSION 0.0.5 LANGUAGES CXX)
    set(SMO_RUNTIME_ENGINE_STANDALONE ON)
    include(CTest)
endif()

get_filename_component(SMO_RUNTIME_ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
find_package(Threads REQUIRED)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# These are the production implementation files, shared with the daemon build.
# The engine package deliberately has no providers, sockets, database, or fetched dependencies.
add_library(smo_foundation STATIC "${SMO_RUNTIME_ENGINE_ROOT}/core/errors/error.cpp")
add_library(smo_telemetry STATIC "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/telemetry.cpp")
add_library(smo_runtime_engine STATIC
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/event_bus.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/dispatcher.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/output_manager.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/runtime_kernel.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/runtime_bridge.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/runtime_kernel_service.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/core/runtime/runtime_context.cpp"
    "${SMO_RUNTIME_ENGINE_ROOT}/runtime/workerpool/workerpool.cpp"
)
add_library(smo_listener_bindings STATIC "${SMO_RUNTIME_ENGINE_ROOT}/core/network/listener_bindings.cpp")

target_link_libraries(smo_telemetry PUBLIC smo_foundation Threads::Threads)
target_link_libraries(smo_runtime_engine PUBLIC smo_foundation smo_telemetry Threads::Threads)
target_link_libraries(smo_listener_bindings PUBLIC smo_foundation)

foreach(role foundation telemetry runtime_engine listener_bindings)
    set(target "smo_${role}")
    set_target_properties(${target} PROPERTIES
        EXPORT_NAME "${role}" POSITION_INDEPENDENT_CODE ON CXX_EXTENSIONS OFF)
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${SMO_RUNTIME_ENGINE_ROOT}>
        $<BUILD_INTERFACE:${SMO_RUNTIME_ENGINE_ROOT}/core>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/smo>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/smo/core>
    )
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(NOT TARGET smo::${role})
        add_library(smo::${role} ALIAS ${target})
    endif()
endforeach()

install(TARGETS smo_foundation smo_telemetry smo_runtime_engine smo_listener_bindings
    EXPORT SmoRuntimeEngineTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Preserve the include layout needed by the public composition and health API.
# This closure is intentionally curated; it does not install every core header as an SDK.
set(SMO_RUNTIME_ENGINE_PUBLIC_HEADERS
    core/types.hpp
    core/errors/error.hpp
    core/errors/errors.h
    core/crypto/impl.hpp
    core/crypto/fwd.hpp
    core/opcode/opcode.h
    core/runtime/runtime_types.hpp
    core/runtime/runtime_context.hpp
    core/runtime/event_bus.hpp
    core/runtime/output_manager.hpp
    core/runtime/runtime_kernel.hpp
    core/runtime/runtime_bridge.hpp
    core/runtime/dispatcher.hpp
    core/runtime/contract_interface.hpp
    core/runtime/runtime_kernel_service.hpp
    core/runtime/telemetry.hpp
    core/runtime/span.hpp
    core/network/listener_bindings.hpp
    core/transport/transport.hpp
    core/transport/framing.hpp
    core/transport/socket_platform.hpp
    protocol/packet/packet.h
)
foreach(header IN LISTS SMO_RUNTIME_ENGINE_PUBLIC_HEADERS)
    get_filename_component(directory "${header}" DIRECTORY)
    install(FILES "${SMO_RUNTIME_ENGINE_ROOT}/${header}"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/smo/${directory}")
endforeach()

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/SmoRuntimeEngineConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/SmoRuntimeEngineConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/SmoRuntimeEngine"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/SmoRuntimeEngineConfigVersion.cmake"
    # Pre-alpha consumers must request the exact package version when specifying one.
    VERSION 0.0.5 COMPATIBILITY ExactVersion
)
install(EXPORT SmoRuntimeEngineTargets NAMESPACE smo::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/SmoRuntimeEngine")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/SmoRuntimeEngineConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/SmoRuntimeEngineConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/SmoRuntimeEngine"
)
install(FILES "${SMO_RUNTIME_ENGINE_ROOT}/LICENSE" "${SMO_RUNTIME_ENGINE_ROOT}/NOTICE"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/licenses/SmoRuntimeEngine")

# Root builds register their existing examples and tests once, in their own directories.
if(SMO_RUNTIME_ENGINE_STANDALONE)
    add_executable(smo-runtime-embedding "${SMO_RUNTIME_ENGINE_ROOT}/examples/runtime_embedding.cpp")
    target_link_libraries(smo-runtime-embedding PRIVATE smo::runtime_engine)
    if(BUILD_TESTING)
        find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
        add_executable(smo_test_error "${SMO_RUNTIME_ENGINE_ROOT}/tests/unit/core/errors/test_error.cpp")
        target_link_libraries(smo_test_error PRIVATE smo::foundation)
        add_test(NAME error_model COMMAND smo_test_error)

        add_executable(smo_test_runtime_composition
            "${SMO_RUNTIME_ENGINE_ROOT}/tests/unit/core/runtime/test_runtime_kernel_service.cpp")
        target_link_libraries(smo_test_runtime_composition PRIVATE smo::runtime_engine)
        add_test(NAME runtime_composition_model COMMAND smo_test_runtime_composition)

        add_executable(smo_test_telemetry_health
            "${SMO_RUNTIME_ENGINE_ROOT}/tests/unit/core/runtime/test_telemetry_health.cpp")
        target_link_libraries(smo_test_telemetry_health PRIVATE smo::telemetry)
        add_test(NAME telemetry_health_model COMMAND smo_test_telemetry_health)

        add_executable(smo_test_listener_bindings
            "${SMO_RUNTIME_ENGINE_ROOT}/tests/unit/core/network/test_listener_bindings.cpp")
        target_link_libraries(smo_test_listener_bindings PRIVATE smo::listener_bindings)
        add_test(NAME listener_bindings_model COMMAND smo_test_listener_bindings)

        add_test(NAME runtime_embedding_demo COMMAND ${Python3_EXECUTABLE}
            "${SMO_RUNTIME_ENGINE_ROOT}/tests/integration/test_runtime_embedding.py"
            --binary $<TARGET_FILE:smo-runtime-embedding>)
        set_tests_properties(error_model runtime_composition_model telemetry_health_model listener_bindings_model
            runtime_embedding_demo PROPERTIES LABELS smo)
    endif()
endif()
