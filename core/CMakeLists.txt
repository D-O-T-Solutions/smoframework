add_library(smo_core STATIC
    runtime/span.hpp
    runtime/telemetry.hpp
)
target_include_directories(smo_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include/smo>
)
target_include_directories(smo_core PUBLIC
    ${CMAKE_SOURCE_DIR}/third_party/blake3
)
target_link_libraries(smo_core PUBLIC fmt::fmt)
target_link_libraries(smo_core PUBLIC smo::foundation smo::telemetry smo::listener_bindings)
target_link_libraries(smo_core PUBLIC smo::tcp_transport)
target_link_libraries(smo_core PUBLIC smo_blake3_provider)

# ── Sub-modules ──────────────────────────────────────────────────────
add_subdirectory(intent)
add_subdirectory(opcode)
add_subdirectory(contract)
add_subdirectory(capability)
add_subdirectory(session)
add_subdirectory(state)
add_subdirectory(errors)
add_subdirectory(crypto)
add_subdirectory(storage)
add_subdirectory(identity)
add_subdirectory(certificate)
add_subdirectory(fsm)
add_subdirectory(transport)
add_subdirectory(discovery)
add_subdirectory(governance)
add_subdirectory(trust)
add_subdirectory(select)
add_subdirectory(network)
add_subdirectory(enroll)
add_subdirectory(authority)
add_subdirectory(mesh)
add_subdirectory(genesis)
add_subdirectory(recovery)
add_subdirectory(bootstrap)
add_subdirectory(runtime)
add_subdirectory(join)
add_subdirectory(consensus)
add_subdirectory(acl)
add_subdirectory(observability)
add_subdirectory(cbor)
add_subdirectory(federation)
