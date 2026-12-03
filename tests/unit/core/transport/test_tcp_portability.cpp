// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
//
// Bounded transport-only fixture driver. No daemon, contracts, or admission path.

#include <core/transport/tcp_transport.hpp>

#include <bit>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

    constexpr size_t max_payload = 65536;

    // A failed native socket operation must not leave the test waiting forever.
    class Deadline
    {
    public:
        Deadline()
            : worker_([this] {
                  std::unique_lock<std::mutex> lock(mutex_);
                  if (!condition_.wait_for(lock, std::chrono::seconds(30), [this] { return finished_; }))
                  {
                      std::fprintf(stderr, "TCP portability fixture timed out\n");
                      std::fflush(stderr);
                      std::_Exit(1);
                  }
              })
        {
        }

        ~Deadline()
        {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                finished_ = true;
            }
            condition_.notify_one();
            worker_.join();
        }

    private:
        std::mutex mutex_;
        std::condition_variable condition_;
        bool finished_ = false;
        std::thread worker_;
    };

    void require(bool passed, const char* message)
    {
        if (!passed)
            throw std::runtime_error(message);
    }

    template <typename T> T take(smo::Result<T> result)
    {
        if (!result)
            throw std::runtime_error(result.error().to_string());
        return std::move(result).value();
    }

    void check(smo::Result<void> result)
    {
        if (!result)
            throw std::runtime_error(result.error().to_string());
    }

    std::vector<smo::Bytes> payloads()
    {
        const std::string text = "SMO native TCP fixture";
        smo::Bytes patterned(4096);
        for (size_t index = 0; index < patterned.size(); ++index)
            patterned[index] = static_cast<uint8_t>(index % 256);
        return {{}, smo::Bytes(text.begin(), text.end()), {0x00, 0xff, 0x01, 0x7f, 0x80}, std::move(patterned)};
    }

    smo::Endpoint endpoint(const std::string& host, uint16_t port)
    {
        smo::Endpoint result;
        result.scheme = "tcp";
        result.host = host;
        result.port = port;
        return result;
    }

    smo::TcpSession& tcp_session(smo::SessionPtr& session)
    {
        auto* tcp = dynamic_cast<smo::TcpSession*>(session.get());
        require(tcp != nullptr, "TcpTransport returned a non-TCP session");
        return *tcp;
    }

    void close_twice(smo::SessionPtr& session)
    {
        check(session->close());
        check(session->close());
        require(!session->is_open(), "double close left session open");
        require(tcp_session(session).native_handle() == smo::kInvalidSocket, "close retained an owned socket");
    }

    void serve(smo::TransportListener& listener, bool fields)
    {
        auto session = take(listener.accept());
        require(session->is_open(), "accepted session is closed");
        require(session->remote_endpoint().port != 0, "accepted remote port is zero");
        require(tcp_session(session).connection_type() == smo::ConnectionType::Data, "unexpected connection type");
        for (const auto& expected : payloads())
        {
            auto received =
                fields ? take(smo::read_field(tcp_session(session).native_handle())) : take(session->recv(max_payload));
            require(received == expected, "server received unexpected fixture bytes");
            require(session->is_open(), "empty data frame was treated as a close frame");
            if (fields)
                check(smo::write_field(tcp_session(session).native_handle(), received));
            else
                check(session->send(received));
        }
        const auto closed = take(session->recv(max_payload));
        require(closed.empty() && !session->is_open(), "server did not observe graceful close");
        close_twice(session);
        check(listener.close());
        check(listener.close());
    }

    void connect_and_echo(const smo::Endpoint& remote, bool fields)
    {
        smo::TcpTransport transport;
        auto session = take(transport.connect(remote));
        require(session->remote_endpoint().port == remote.port, "client remote port differs");

        // The detached handle must survive destruction of its former owner.
        auto& original = tcp_session(session);
        const auto connection_type = original.connection_type();
        const auto native = original.release_native_handle();
        require(native != smo::kInvalidSocket, "release returned an invalid socket");
        require(!original.is_open() && original.native_handle() == smo::kInvalidSocket,
                "release did not clear the original owner");
        session.reset();
        session = std::make_unique<smo::TcpSession>(native, remote, connection_type);

        for (const auto& expected : payloads())
        {
            if (fields)
                check(smo::write_field(tcp_session(session).native_handle(), expected));
            else
                check(session->send(expected));
            const auto received =
                fields ? take(smo::read_field(tcp_session(session).native_handle())) : take(session->recv(max_payload));
            require(received == expected, "client received unexpected fixture bytes");
            require(session->is_open(), "empty reply frame was treated as a close frame");
        }
        close_twice(session);
        require(!session->send(smo::Bytes{}), "closed session accepted a send");
    }

    void golden_frames()
    {
        require(std::endian::native == std::endian::little, "legacy golden fixture covers little-endian hosts only");
        const smo::Bytes payload{0x41, 0x00, 0xff};
        const smo::Bytes data{0x01, 0x4f, 0x4d, 0x53, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41, 0x00, 0xff};
        const smo::Bytes channel{0x01, 0x4f, 0x4d, 0x53, 0x03, 0x00, 0x00, 0x00, 0x04, 0x34, 0x12, 0x41, 0x00, 0xff};
        const smo::Bytes close{0x01, 0x4f, 0x4d, 0x53, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00};
        smo::Bytes actual;
        smo::frame_write(payload, smo::kFrameFlagNone, actual);
        require(actual == data, "legacy data frame differs from 11-byte golden header");
        smo::frame_write(payload, smo::kFrameFlagNone, 0x1234, actual);
        require(actual == channel, "channel frame differs from golden bytes");
        smo::FrameHeader header;
        smo::BytesView parsed;
        require(smo::frame_read(channel, header, parsed) == channel.size(), "golden channel frame did not parse");
        require(header.channel_id == 0x1234 && header.flags == smo::kFrameFlagChannel, "channel header fields changed");
        require(smo::Bytes(parsed.begin(), parsed.end()) == payload, "parsed golden payload differs");
        require(parsed.data() == channel.data() + 11, "frame parser copied its payload");
        smo::frame_write(smo::BytesView{}, smo::kFrameFlagClose, actual);
        require(actual == close, "close frame differs from golden bytes");
    }

    void loopback(bool fields)
    {
        smo::TcpTransport transport;
        auto listener = take(transport.listen(endpoint("127.0.0.1", 0)));
        const auto local = listener->local_endpoint();
        require(local.port != 0, "ephemeral listener did not report its assigned port");
        std::exception_ptr server_error;
        std::thread server([&] {
            try
            {
                serve(*listener, fields);
            }
            catch (...)
            {
                server_error = std::current_exception();
            }
        });
        std::exception_ptr client_error;
        try
        {
            connect_and_echo(local, fields);
        }
        catch (...)
        {
            client_error = std::current_exception();
            (void)listener->close();
        }
        server.join();
        if (client_error)
            std::rethrow_exception(client_error);
        if (server_error)
            std::rethrow_exception(server_error);
    }

    struct Options
    {
        std::string role;
        std::string host = "127.0.0.1";
        uint16_t port = 0;
        bool fields = false;
    };

    Options options(int argc, char* argv[])
    {
        Options result;
        bool address_option = false;
        for (int index = 1; index < argc; ++index)
        {
            const std::string argument = argv[index];
            if (argument == "--server" || argument == "--client")
            {
                require(result.role.empty(), "specify one role");
                result.role = argument.substr(2);
            }
            else if (argument == "--fields")
            {
                result.fields = true;
            }
            else if (argument == "--host" || argument == "--port")
            {
                require(index + 1 < argc, "missing option value");
                address_option = true;
                const std::string value = argv[++index];
                if (argument == "--host")
                    result.host = value;
                else
                {
                    size_t consumed = 0;
                    const auto number = std::stoul(value, &consumed);
                    require(consumed == value.size() && number <= 65535, "invalid port");
                    result.port = static_cast<uint16_t>(number);
                }
            }
            else
                throw std::runtime_error("unknown option");
        }
        require(!result.role.empty() || (!address_option && !result.fields), "options require an explicit role");
        require(result.role != "client" || result.port != 0, "client requires a nonzero port");
        return result;
    }

} // namespace

int main(int argc, char* argv[])
{
    try
    {
        const auto config = options(argc, argv);
        Deadline deadline;
        if (config.role == "server")
        {
            smo::TcpTransport transport;
            auto listener = take(transport.listen(endpoint(config.host, config.port)));
            std::printf("{\"status\":\"ready\",\"port\":%u,\"mode\":\"%s\"}\n",
                        static_cast<unsigned>(listener->local_endpoint().port), config.fields ? "fields" : "frames");
            std::fflush(stdout);
            serve(*listener, config.fields);
        }
        else if (config.role == "client")
        {
            connect_and_echo(endpoint(config.host, config.port), config.fields);
        }
        else
        {
            golden_frames();
            loopback(false);
            loopback(true);
        }
        std::printf("{\"status\":\"passed\",\"payloads\":4}\n");
        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "TCP portability fixture failed: %s\n", error.what());
        return 1;
    }
}
