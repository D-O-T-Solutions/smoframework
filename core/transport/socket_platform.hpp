// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

#pragma once

#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#endif

namespace smo {

#ifdef _WIN32
    using SocketHandle = std::uintptr_t;
    using SocketLength = int;
    inline constexpr SocketHandle kInvalidSocket = static_cast<SocketHandle>(INVALID_SOCKET);
    static_assert(sizeof(SocketHandle) == sizeof(SOCKET), "SocketHandle must preserve the native socket width");
#else
    // Preserve the existing Linux descriptor signatures and source compatibility.
    using SocketHandle = int;
    using SocketLength = socklen_t;
    inline constexpr SocketHandle kInvalidSocket = -1;
#endif

    namespace socket_platform {

        inline bool is_valid(SocketHandle socket) noexcept
        {
            return socket != kInvalidSocket;
        }

        struct BlockingState
        {
            int flags = 0;
        };

        bool initialize() noexcept;
        SocketHandle create_tcp_socket() noexcept;
        SocketHandle accept(SocketHandle socket, sockaddr* address, SocketLength* length) noexcept;
        std::ptrdiff_t read(SocketHandle socket, void* data, size_t length) noexcept;
        std::ptrdiff_t write(SocketHandle socket, const void* data, size_t length) noexcept;
        int close(SocketHandle socket) noexcept;
        int shutdown(SocketHandle socket) noexcept;
        int last_error() noexcept;
        bool interrupted(int error) noexcept;
        bool connect_pending(int error) noexcept;
        int transport_error_code(int error) noexcept;
        bool set_nonblocking(SocketHandle socket, BlockingState& previous) noexcept;
        bool restore_blocking(SocketHandle socket, const BlockingState& previous) noexcept;
        int wait_writable(SocketHandle socket, int timeout_ms) noexcept;
        int set_reuse_address(SocketHandle socket) noexcept;
        int pending_error(SocketHandle socket, int& error) noexcept;

    } // namespace socket_platform

} // namespace smo
