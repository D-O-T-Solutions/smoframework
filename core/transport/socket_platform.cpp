// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

#include "socket_platform.hpp"

#include <algorithm>
#include <cerrno>
#include <limits>

#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#endif

namespace smo::socket_platform {

    bool initialize() noexcept
    {
#ifdef _WIN32
        struct SocketSystem
        {
            bool ready;
            SocketSystem() noexcept
            {
                WSADATA data{};
                ready = ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
            }
            ~SocketSystem() noexcept
            {
                if (ready)
                    ::WSACleanup();
            }
        };
        static SocketSystem system;
        return system.ready;
#else
        return true;
#endif
    }

    SocketHandle create_tcp_socket() noexcept
    {
        if (!initialize())
            return kInvalidSocket;
        return static_cast<SocketHandle>(::socket(AF_INET, SOCK_STREAM, 0));
    }

    SocketHandle accept(SocketHandle socket, sockaddr* address, SocketLength* length) noexcept
    {
        return static_cast<SocketHandle>(::accept(socket, address, length));
    }

    std::ptrdiff_t read(SocketHandle socket, void* data, size_t length) noexcept
    {
#ifdef _WIN32
        const auto count = static_cast<int>(std::min(length, static_cast<size_t>(std::numeric_limits<int>::max())));
        return ::recv(socket, static_cast<char*>(data), count, 0);
#else
        return ::read(socket, data, length);
#endif
    }

    std::ptrdiff_t write(SocketHandle socket, const void* data, size_t length) noexcept
    {
#ifdef _WIN32
        const auto count = static_cast<int>(std::min(length, static_cast<size_t>(std::numeric_limits<int>::max())));
        return ::send(socket, static_cast<const char*>(data), count, 0);
#else
        // A closed peer is reported through the existing transport error path.
        return ::send(socket, data, length, MSG_NOSIGNAL);
#endif
    }

    int close(SocketHandle socket) noexcept
    {
#ifdef _WIN32
        return ::closesocket(socket);
#else
        return ::close(socket);
#endif
    }

    int shutdown(SocketHandle socket) noexcept
    {
#ifdef _WIN32
        return ::shutdown(socket, SD_BOTH);
#else
        return ::shutdown(socket, SHUT_RDWR);
#endif
    }

    int last_error() noexcept
    {
#ifdef _WIN32
        return ::WSAGetLastError();
#else
        return errno;
#endif
    }

    bool interrupted(int error) noexcept
    {
#ifdef _WIN32
        return error == WSAEINTR;
#else
        return error == EINTR;
#endif
    }

    bool connect_pending(int error) noexcept
    {
#ifdef _WIN32
        return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEALREADY;
#else
        return error == EINPROGRESS;
#endif
    }

    int transport_error_code(int error) noexcept
    {
        switch (error)
        {
#ifdef _WIN32
        case WSAECONNREFUSED:
            return 300;
        case WSAETIMEDOUT:
            return 301;
        case WSAECONNRESET:
            return 302;
        case WSAEADDRINUSE:
            return 307;
        case WSAEMFILE:
        case WSAENOBUFS:
            return 314;
#else
        case ECONNREFUSED:
            return 300;
        case ETIMEDOUT:
            return 301;
        case ECONNRESET:
            return 302;
        case EADDRINUSE:
            return 307;
        case EMFILE:
        case ENFILE:
            return 314;
#endif
        default:
            return 304;
        }
    }

    bool set_nonblocking(SocketHandle socket, BlockingState& previous) noexcept
    {
#ifdef _WIN32
        previous.flags = 0;
        u_long enabled = 1;
        return ::ioctlsocket(socket, static_cast<long>(FIONBIO), &enabled) == 0;
#else
        previous.flags = ::fcntl(socket, F_GETFL, 0);
        if (previous.flags < 0)
            return false;
        return ::fcntl(socket, F_SETFL, previous.flags | O_NONBLOCK) == 0;
#endif
    }

    bool restore_blocking(SocketHandle socket, const BlockingState& previous) noexcept
    {
#ifdef _WIN32
        u_long enabled = static_cast<u_long>(previous.flags);
        return ::ioctlsocket(socket, static_cast<long>(FIONBIO), &enabled) == 0;
#else
        return ::fcntl(socket, F_SETFL, previous.flags) == 0;
#endif
    }

    int wait_writable(SocketHandle socket, int timeout_ms) noexcept
    {
#ifdef _WIN32
        WSAPOLLFD descriptor{};
        descriptor.fd = socket;
        descriptor.events = POLLWRNORM;
        return ::WSAPoll(&descriptor, 1, timeout_ms);
#else
        pollfd descriptor{};
        descriptor.fd = socket;
        descriptor.events = POLLOUT;
        return ::poll(&descriptor, 1, timeout_ms);
#endif
    }

    int set_reuse_address(SocketHandle socket) noexcept
    {
        const int enabled = 1;
#ifdef _WIN32
        return ::setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
#else
        return ::setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
#endif
    }

    int pending_error(SocketHandle socket, int& error) noexcept
    {
        SocketLength length = sizeof(error);
#ifdef _WIN32
        return ::getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length);
#else
        return ::getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &length);
#endif
    }

} // namespace smo::socket_platform
