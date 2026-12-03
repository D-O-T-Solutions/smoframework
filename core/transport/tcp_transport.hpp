#pragma once

#include "transport.hpp"
#include "framing.hpp"

namespace smo {

    // ── TcpSession ──────────────────────────────────────────────────────────

    class TcpSession final : public TransportSession
    {
    public:
        TcpSession(SocketHandle fd, Endpoint remote);
        TcpSession(SocketHandle fd, Endpoint remote, ConnectionType conn_type);
        ~TcpSession() noexcept override;

        TcpSession(const TcpSession&) = delete;
        TcpSession& operator=(const TcpSession&) = delete;

        Result<void> send(BytesView data) override;
        Result<Bytes> recv(size_t max_bytes) override;
        Result<void> close() override;
        Endpoint remote_endpoint() const override;
        bool is_open() const override;

        SocketHandle native_handle() const noexcept { return fd_; }
        SocketHandle release_native_handle() noexcept
        {
            SocketHandle f = fd_;
            fd_ = kInvalidSocket;
            open_ = false;
            return f;
        }

        // These aliases retain their exact int signatures on Linux. Windows
        // callers receive the full-width socket handle instead of narrowing it.
        SocketHandle fd() const { return native_handle(); }
        SocketHandle release_fd() { return release_native_handle(); }

        ConnectionType connection_type() const { return conn_type_; }

    private:
        SocketHandle fd_;
        Endpoint remote_;
        ConnectionType conn_type_;
        bool open_;
    };

    // ── TcpListener ─────────────────────────────────────────────────────────

    class TcpListener final : public TransportListener
    {
    public:
        TcpListener(SocketHandle fd, Endpoint local);
        ~TcpListener() noexcept override;

        TcpListener(const TcpListener&) = delete;
        TcpListener& operator=(const TcpListener&) = delete;

        Result<SessionPtr> accept() override;
        Result<void> close() override;
        Endpoint local_endpoint() const override;

    private:
        SocketHandle fd_;
        Endpoint local_;
    };

    // ── TcpTransport ────────────────────────────────────────────────────────

    class TcpTransport final : public Transport
    {
    public:
        TcpTransport() = default;

        std::string_view name() const override { return "TCP"; }

        Result<ListenerPtr> listen(const Endpoint& ep) override;
        Result<SessionPtr> connect(const Endpoint& ep) override;
        Result<SessionPtr> connect(const Endpoint& ep, ConnectionType conn_type) override;
    };

} // namespace smo
