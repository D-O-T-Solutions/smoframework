#include "tcp_transport.hpp"

#include <cstring>
#include <memory>
#include <string>

namespace smo {

    // ── Helpers ─────────────────────────────────────────────────────────────

    static int socket_error_to_code()
    {
        return socket_platform::transport_error_code(socket_platform::last_error());
    }

    static Result<SocketHandle> create_tcp_socket()
    {
        SocketHandle fd = socket_platform::create_tcp_socket();
        if (!socket_platform::is_valid(fd))
        {
            return SMO_ERR_TRANSPORT(306, Error, NoRetry, RestartFSM, "failed to create TCP socket");
        }
        return fd;
    }

    static Result<sockaddr_in> resolve_endpoint(const Endpoint& ep)
    {
        sockaddr_in addr{};
        std::memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons(ep.port);

        if (ep.host.empty() || ep.host == "0.0.0.0" || ep.host == "*")
        {
            addr.sin_addr.s_addr = INADDR_ANY;
        }
        else if (ep.host == "127.0.0.1" || ep.host == "localhost")
        {
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        }
        else
        {
            // Attempt DNS resolution
            struct addrinfo hints
            {
            };
            std::memset(&hints, 0, sizeof(hints));
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            struct addrinfo* result = nullptr;

            int rc = ::getaddrinfo(ep.host.c_str(), nullptr, &hints, &result);
            if (rc != 0 || result == nullptr)
            {
                return SMO_ERR_TRANSPORT(308, Error, NoRetry, Reconnect, "DNS resolution failed for " + ep.host);
            }

            std::memcpy(&addr.sin_addr, &((struct sockaddr_in*)result->ai_addr)->sin_addr, sizeof(addr.sin_addr));
            ::freeaddrinfo(result);
        }

        return addr;
    }

    // ── TcpSession ──────────────────────────────────────────────────────────

    TcpSession::TcpSession(SocketHandle fd, Endpoint remote)
        : fd_(fd), remote_(std::move(remote)), conn_type_(ConnectionType::Data), open_(true)
    {
    }

    TcpSession::TcpSession(SocketHandle fd, Endpoint remote, ConnectionType conn_type)
        : fd_(fd), remote_(std::move(remote)), conn_type_(conn_type), open_(true)
    {
    }

    TcpSession::~TcpSession() noexcept
    {
        if (socket_platform::is_valid(fd_))
        {
            socket_platform::close(fd_);
        }
    }

    Result<void> TcpSession::send(BytesView data)
    {
        if (!open_)
        {
            return SMO_ERR_TRANSPORT(303, Error, NoRetry, None, "session is closed");
        }

        // Frame the data before sending
        Bytes framed;
        frame_write(data, kFrameFlagNone, framed);

        const auto* ptr = framed.data();
        size_t remaining = framed.size();

        while (remaining > 0)
        {
            std::ptrdiff_t n = socket_platform::write(fd_, ptr, remaining);
            if (n < 0)
            {
                if (socket_platform::interrupted(socket_platform::last_error()))
                    continue;
                int ec = socket_error_to_code();
                if (ec == 302)
                    open_ = false; // connection reset
                return SMO_ERR_TRANSPORT(ec, Error, RetrySafe, Reconnect, "TCP send failed");
            }
            ptr += n;
            remaining -= static_cast<size_t>(n);
        }

        return {};
    }

    Result<Bytes> TcpSession::recv(size_t max_bytes)
    {
        if (!open_)
        {
            return SMO_ERR_TRANSPORT(303, Error, NoRetry, None, "session is closed");
        }

        // First read the frame header
        FrameHeader hdr;
        size_t hdr_read = 0;
        while (hdr_read < sizeof(FrameHeader))
        {
            std::ptrdiff_t n =
                socket_platform::read(fd_, reinterpret_cast<uint8_t*>(&hdr) + hdr_read, sizeof(FrameHeader) - hdr_read);
            if (n < 0)
            {
                if (socket_platform::interrupted(socket_platform::last_error()))
                    continue;
                int ec = socket_error_to_code();
                if (ec == 302)
                    open_ = false;
                return SMO_ERR_TRANSPORT(ec, Error, RetrySafe, Reconnect, "TCP recv header failed");
            }
            if (n == 0)
            {
                open_ = false;
                return SMO_ERR_TRANSPORT(303, Info, NoRetry, None, "connection closed by peer");
            }
            hdr_read += static_cast<size_t>(n);
        }

        if (hdr.magic != 0x534D4F01)
        {
            return SMO_ERR_TRANSPORT(310, Warn, NoRetry, RestartFSM, "invalid frame magic");
        }

        // Check for close frame
        if (hdr.flags & kFrameFlagClose)
        {
            open_ = false;
            return Bytes{};
        }

        // Clamp payload size
        size_t payload_len = hdr.payload_len;
        if (payload_len > max_bytes)
        {
            payload_len = max_bytes;
        }

        // Read the payload
        Bytes payload(payload_len);
        size_t payload_read = 0;
        while (payload_read < payload_len)
        {
            std::ptrdiff_t n = socket_platform::read(fd_, payload.data() + payload_read, payload_len - payload_read);
            if (n < 0)
            {
                if (socket_platform::interrupted(socket_platform::last_error()))
                    continue;
                int ec = socket_error_to_code();
                if (ec == 302)
                    open_ = false;
                return SMO_ERR_TRANSPORT(ec, Error, RetrySafe, Reconnect, "TCP recv payload failed");
            }
            if (n == 0)
            {
                open_ = false;
                return SMO_ERR_TRANSPORT(303, Info, NoRetry, None, "connection closed during payload read");
            }
            payload_read += static_cast<size_t>(n);
        }

        return payload;
    }

    Result<void> TcpSession::close()
    {
        if (!socket_platform::is_valid(fd_))
        {
            open_ = false;
            return {};
        }

        // Protocol state and ownership are separate: peer EOF may have marked
        // the protocol closed while this object still owns its native socket.
        if (open_)
        {
            Bytes framed;
            frame_write(BytesView{}, kFrameFlagClose, framed);
            socket_platform::write(fd_, framed.data(), framed.size());
        }

        open_ = false;
        socket_platform::shutdown(fd_);
        socket_platform::close(fd_);
        fd_ = kInvalidSocket;
        return {};
    }

    Endpoint TcpSession::remote_endpoint() const
    {
        return remote_;
    }

    bool TcpSession::is_open() const
    {
        return open_;
    }

    // ── TcpListener ─────────────────────────────────────────────────────────

    TcpListener::TcpListener(SocketHandle fd, Endpoint local) : fd_(fd), local_(std::move(local)) {}

    TcpListener::~TcpListener() noexcept
    {
        if (socket_platform::is_valid(fd_))
        {
            socket_platform::close(fd_);
        }
    }

    Result<SessionPtr> TcpListener::accept()
    {
        sockaddr_in peer_addr{};
        SocketLength addrlen = sizeof(peer_addr);

        SocketHandle client_fd = socket_platform::accept(fd_, (struct sockaddr*)&peer_addr, &addrlen);
        if (!socket_platform::is_valid(client_fd))
        {
            if (socket_platform::interrupted(socket_platform::last_error()))
            {
                return accept(); // retry on signal
            }
            return SMO_ERR_TRANSPORT(304, Error, RetrySafe, RestartFSM, "TCP accept failed");
        }

        // Version handshake
        auto ver = version_handshake_server(client_fd);
        if (!ver)
        {
            socket_platform::close(client_fd);
            return std::move(ver.error());
        }

        char peer_host[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &peer_addr.sin_addr, peer_host, sizeof(peer_host));

        Endpoint remote;
        remote.scheme = "tcp";
        remote.host = peer_host;
        remote.port = ntohs(peer_addr.sin_port);

        return std::unique_ptr<TransportSession>(new TcpSession(client_fd, std::move(remote)));
    }

    Result<void> TcpListener::close()
    {
        if (socket_platform::is_valid(fd_))
        {
            socket_platform::close(fd_);
            fd_ = kInvalidSocket;
        }
        return {};
    }

    Endpoint TcpListener::local_endpoint() const
    {
        return local_;
    }

    // ── TcpTransport ────────────────────────────────────────────────────────

    Result<ListenerPtr> TcpTransport::listen(const Endpoint& ep)
    {
        SocketHandle fd;
        SMO_TRY_VAL(fd, create_tcp_socket());

        // Reuse address
        socket_platform::set_reuse_address(fd);

        auto addr = resolve_endpoint(ep);
        if (!addr)
        {
            socket_platform::close(fd);
            return std::move(addr.error());
        }

        if (::bind(fd, (struct sockaddr*)&addr.value(), sizeof(addr.value())) < 0)
        {
            int ec = socket_error_to_code();
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(ec, Error, NoRetry, RestartFSM, "TCP bind failed");
        }

        if (::listen(fd, 128) < 0)
        {
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(306, Error, NoRetry, RestartFSM, "TCP listen failed");
        }

        // Query actual bound address (port may be ephemeral)
        Endpoint actual = ep;
        sockaddr_in bound_addr{};
        SocketLength bound_len = sizeof(bound_addr);
        if (::getsockname(fd, (struct sockaddr*)&bound_addr, &bound_len) == 0)
        {
            char host[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &bound_addr.sin_addr, host, sizeof(host));
            actual.host = host;
            actual.port = ntohs(bound_addr.sin_port);
        }

        return std::unique_ptr<TransportListener>(new TcpListener(fd, std::move(actual)));
    }

    Result<SessionPtr> TcpTransport::connect(const Endpoint& ep)
    {
        SocketHandle fd;
        SMO_TRY_VAL(fd, create_tcp_socket());

        auto addr = resolve_endpoint(ep);
        if (!addr)
        {
            socket_platform::close(fd);
            return std::move(addr.error());
        }

        // Non-blocking connect with timeout
        socket_platform::BlockingState flags;
        if (!socket_platform::set_nonblocking(fd, flags))
        {
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to enable non-blocking TCP connect");
        }

        int rc = ::connect(fd, (struct sockaddr*)&addr.value(), sizeof(addr.value()));
        if (rc < 0 && !socket_platform::connect_pending(socket_platform::last_error()))
        {
            int ec = socket_error_to_code();
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(ec, Error, NoRetry, Reconnect, "TCP connect failed");
        }

        if (rc < 0)
        {
            // Wait for connection with poll
            int prc = socket_platform::wait_writable(fd, 2000); // 2s timeout
            if (prc <= 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(301, Error, RetryBackoff, Reconnect, "TCP connect timed out");
            }
            // Check for socket error
            int so_error = 0;
            if (socket_platform::pending_error(fd, so_error) != 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to query TCP connection status");
            }
            if (so_error != 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(300, Error, RetryBackoff, Reconnect, "TCP connection refused");
            }
        }

        // Restore blocking mode
        if (!socket_platform::restore_blocking(fd, flags))
        {
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to restore blocking TCP socket");
        }

        // Version handshake
        auto ver = version_handshake_client(fd);
        if (!ver)
        {
            socket_platform::close(fd);
            return std::move(ver.error());
        }

        Endpoint remote = ep;
        return std::unique_ptr<TransportSession>(new TcpSession(fd, std::move(remote)));
    }

    Result<SessionPtr> TcpTransport::connect(const Endpoint& ep, ConnectionType conn_type)
    {
        SocketHandle fd;
        SMO_TRY_VAL(fd, create_tcp_socket());

        auto addr = resolve_endpoint(ep);
        if (!addr)
        {
            socket_platform::close(fd);
            return std::move(addr.error());
        }

        // Non-blocking connect with timeout
        socket_platform::BlockingState flags;
        if (!socket_platform::set_nonblocking(fd, flags))
        {
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to enable non-blocking TCP connect");
        }

        int rc = ::connect(fd, (struct sockaddr*)&addr.value(), sizeof(addr.value()));
        if (rc < 0 && !socket_platform::connect_pending(socket_platform::last_error()))
        {
            int ec = socket_error_to_code();
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(ec, Error, NoRetry, Reconnect, "TCP connect failed");
        }

        if (rc < 0)
        {
            // Wait for connection with poll
            int prc = socket_platform::wait_writable(fd, 2000); // 2s timeout
            if (prc <= 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(301, Error, RetryBackoff, Reconnect, "TCP connect timed out");
            }
            // Check for socket error
            int so_error = 0;
            if (socket_platform::pending_error(fd, so_error) != 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to query TCP connection status");
            }
            if (so_error != 0)
            {
                socket_platform::close(fd);
                return SMO_ERR_TRANSPORT(300, Error, RetryBackoff, Reconnect, "TCP connection refused");
            }
        }

        // Restore blocking mode
        if (!socket_platform::restore_blocking(fd, flags))
        {
            socket_platform::close(fd);
            return SMO_ERR_TRANSPORT(304, Error, NoRetry, Reconnect, "failed to restore blocking TCP socket");
        }

        // Version handshake with connection type
        auto ver = version_handshake_client(fd, conn_type);
        if (!ver)
        {
            socket_platform::close(fd);
            return std::move(ver.error());
        }

        Endpoint remote = ep;
        return std::unique_ptr<TransportSession>(new TcpSession(fd, std::move(remote), conn_type));
    }

} // namespace smo
