# Network Layer — connectivity, bootstrap, topology management
# Sprint 4: UDP transport, heartbeat, bootstrap integration
# Sprint 5C: Interface enumeration, public IP detection, port check, DNS, NAT detect
# Sprint 5D: STUN client (RFC 5389)
# N3: Relay service (TURN-Lite)
# N4: ICE-Lite candidate gathering & connectivity checks

# UDP transport + heartbeat + gossip + sync + relay + ice are part of smo_core
target_sources(smo_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/udp_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/heartbeat_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/membership_sync.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/sync_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/sync_backend.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/version_vector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/merkle_tree.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/anti_entropy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/interface.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/public_ip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/port_check.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dns.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/nat_detect.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/packet_dispatcher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/connection_manager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/udp_server.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stun/stun_client.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/relay/relay_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ice/ice_candidate.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/turn/turn_client.cpp
)

target_sources(smo_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/udp_transport.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/heartbeat_service.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tcp/listener.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tcp/connector.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tcp/session.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/heartbeat.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/udp/gossip.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/bootstrap/seed_resolver.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/bootstrap/peer_cache.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/selector.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/dispatcher.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/membership_sync.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sync/sync_service.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stun/stun_client.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/relay/relay_service.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ice/ice_candidate.hpp
)
