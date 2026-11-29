include(FetchContent)

# ── Dependency: Google Test ────────────────────────────────────────────
FetchContent_Declare(
    gtest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
    GIT_SHALLOW    TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
# Test targets remain available in-tree; their headers/libraries are not SMO SDK artifacts.
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(gtest)

# ── Dependency: fmt (formatting) ─────────────────────────────────────
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG        11.0.2
    GIT_SHALLOW    TRUE
)
set(FMT_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(fmt)

# ── Dependency: spdlog (logging) ─────────────────────────────────────
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG        v1.14.1
    GIT_SHALLOW    TRUE
)
set(SPDLOG_FMT_EXTERNAL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(spdlog)

# ── Dependency: simdjson (zero-copy JSON) ────────────────────────────
FetchContent_Declare(
    simdjson
    GIT_REPOSITORY https://github.com/simdjson/simdjson.git
    GIT_TAG        v3.10.1
    GIT_SHALLOW    TRUE
)
set(SIMDJSON_DEVELOPER_MODE OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(simdjson)

# liboqs is configured once in third_party/liboqs, gated by WITH_PQC in the
# root CMakeLists.txt. Keep disabled builds free of PQC downloads and targets.

# ── Dependency: Google Benchmark ───────────────────────────────────────
FetchContent_Declare(
    benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.8.3
    GIT_SHALLOW    TRUE
)
set(BENCHMARK_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(benchmark)

# ── Dependency: Catch2 ─────────────────────────────────────────────────
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.5.3
    GIT_SHALLOW    TRUE
)
set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_HELPERS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(Catch2)

# Keep dependency self-tests enabled and distinct from SMO behavior suites.
# Label already-configured nested directories without editing fetched files.
# The inventory gate rejects any tests still lacking a scope label.
include("${CMAKE_CURRENT_LIST_DIR}/TestScopes.cmake")
set(smo_test_dependencies yaml-cpp gtest fmt spdlog simdjson benchmark catch2)
if(WITH_PQC)
    list(APPEND smo_test_dependencies liboqs)
endif()
foreach(smo_test_dependency IN LISTS smo_test_dependencies)
    FetchContent_GetProperties(${smo_test_dependency}
        SOURCE_DIR smo_test_source POPULATED smo_test_populated)
    if(smo_test_populated)
        smo_label_upstream_tests("${smo_test_source}")
    endif()
endforeach()
unset(smo_test_dependencies)
unset(smo_test_dependency)
unset(smo_test_source)
unset(smo_test_populated)
