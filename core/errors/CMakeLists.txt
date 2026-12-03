# Error implementation belongs to smo::foundation, shared by the daemon and SDK.

target_sources(smo_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/error.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/errors.h
)
