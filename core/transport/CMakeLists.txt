target_sources(smo_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/secure_session.cpp
)

target_sources(smo_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/transport.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/framing.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tcp_transport.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/socket_platform.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/secure_session.hpp
)
