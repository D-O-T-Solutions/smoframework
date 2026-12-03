cmake_minimum_required(VERSION 3.20)

set(SMO_OBSERVABILITY_COMPONENT_STANDALONE OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(SmoObservabilityComponent LANGUAGES CXX)
    set(SMO_OBSERVABILITY_COMPONENT_STANDALONE ON)
    include(CTest)
endif()

get_filename_component(SMO_OBSERVABILITY_COMPONENT_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET smo_telemetry)
    add_subdirectory("${SMO_OBSERVABILITY_COMPONENT_ROOT}/core/runtime/engine"
        "${CMAKE_CURRENT_BINARY_DIR}/engine")
endif()
if(NOT TARGET smo_observability)
    add_subdirectory("${SMO_OBSERVABILITY_COMPONENT_ROOT}/core/observability"
        "${CMAKE_CURRENT_BINARY_DIR}/observability")
endif()

# This harness must link the actual adapter without either monolithic target.
if(SMO_OBSERVABILITY_COMPONENT_STANDALONE AND (TARGET smo_core OR TARGET smo_runtime))
    message(FATAL_ERROR "Observability component unexpectedly depends on a monolithic target")
endif()

add_executable(smo_test_observability_component main.cpp)
target_link_libraries(smo_test_observability_component PRIVATE smo_observability)
target_compile_features(smo_test_observability_component PRIVATE cxx_std_20)
set_target_properties(smo_test_observability_component PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME observability_component_model COMMAND smo_test_observability_component)
set_tests_properties(observability_component_model PROPERTIES LABELS smo TIMEOUT 15)
