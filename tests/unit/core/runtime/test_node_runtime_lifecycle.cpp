// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

// Linux-only composition tests using the actual NodeRuntime and local sockets.
// No daemon run loop, external discovery or authenticated sessions are started.
#include "core/runtime/node_runtime.hpp"
#include "core/crypto/registry.hpp"
#include "core/crypto/suite.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

using smo::runtime::NodeRuntime;
using smo::runtime::NodeRuntimeConfig;

namespace {

    enum class Outcome
    {
        Pass,
        Fail,
        Unavailable,
    };

    // Production commands/daemon startup each register providers once per process.
    // Preserve that boundary instead of resetting or replacing the global registry.
    template <typename Function> Outcome run_isolated(Function&& run)
    {
        std::fflush(nullptr);
        const pid_t child = ::fork();
        if (child < 0)
            throw std::runtime_error(std::string("fork failed: ") + std::strerror(errno));
        if (child == 0)
        {
            Outcome outcome = Outcome::Fail;
            try
            {
                outcome = run();
            }
            catch (const std::exception& error)
            {
                std::printf("FAIL: %s\n", error.what());
            }
            std::fflush(nullptr);
            // Normal process exit retains sanitizer atexit/leak checks.
            std::exit(outcome == Outcome::Pass ? 0 : outcome == Outcome::Unavailable ? 77 : 1);
        }
        int status = 0;
        while (::waitpid(child, &status, 0) < 0)
        {
            if (errno != EINTR)
                throw std::runtime_error(std::string("waitpid failed: ") + std::strerror(errno));
        }
        if (!WIFEXITED(status))
            return Outcome::Fail;
        if (WEXITSTATUS(status) == 77)
            return Outcome::Unavailable;
        return WEXITSTATUS(status) == 0 ? Outcome::Pass : Outcome::Fail;
    }

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);                                                   \
            return Outcome::Fail;                                                                                      \
        }                                                                                                              \
    } while (false)

    class TempDirectory
    {
    public:
        TempDirectory()
        {
            auto pattern = (std::filesystem::temp_directory_path() / "smo-node-lifecycle-XXXXXX").string();
            if (!::mkdtemp(pattern.data()))
                throw std::runtime_error(std::string("mkdtemp failed: ") + std::strerror(errno));
            path_ = std::move(pattern);
        }

        ~TempDirectory()
        {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
        }

        TempDirectory(const TempDirectory&) = delete;
        TempDirectory& operator=(const TempDirectory&) = delete;

        const std::string& path() const { return path_; }
        bool has_session_store() const
        {
            return std::filesystem::exists(std::filesystem::path(path_) / "session_store.bin");
        }

    private:
        std::string path_;
    };

    class Socket
    {
    public:
        explicit Socket(int type) : fd_(::socket(AF_INET, type, 0))
        {
            if (fd_ < 0)
                throw std::runtime_error(std::string("socket failed: ") + std::strerror(errno));
        }
        ~Socket()
        {
            if (fd_ >= 0)
                ::close(fd_);
        }

        Socket(const Socket&) = delete;
        Socket& operator=(const Socket&) = delete;
        Socket(Socket&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
        Socket& operator=(Socket&&) = delete;

        int fd() const { return fd_; }

    private:
        int fd_;
    };

    bool bind_socket(const Socket& socket, uint16_t port, uint32_t address)
    {
        sockaddr_in endpoint{};
        endpoint.sin_family = AF_INET;
        endpoint.sin_addr.s_addr = htonl(address);
        endpoint.sin_port = htons(port);
        // No SO_REUSEADDR: this must fail while any overlapping binding remains.
        return ::bind(socket.fd(), reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0;
    }

    struct OccupiedTcpPort
    {
        Socket socket;
        uint16_t port;
    };

    OccupiedTcpPort reserve_tcp_port_with_available_udp()
    {
        for (int attempt = 0; attempt < 16; ++attempt)
        {
            Socket tcp(SOCK_STREAM);
            if (!bind_socket(tcp, 0, INADDR_LOOPBACK) || ::listen(tcp.fd(), 1) != 0)
                continue;

            sockaddr_in endpoint{};
            socklen_t length = sizeof(endpoint);
            if (::getsockname(tcp.fd(), reinterpret_cast<sockaddr*>(&endpoint), &length) != 0)
                throw std::runtime_error(std::string("getsockname failed: ") + std::strerror(errno));
            const auto port = ntohs(endpoint.sin_port);

            // Reserve only TCP for the test. Probing UDP first avoids choosing
            // a port that is already occupied by an unrelated local UDP socket.
            Socket udp_probe(SOCK_DGRAM);
            if (bind_socket(udp_probe, port, INADDR_ANY))
                return OccupiedTcpPort{std::move(tcp), port};
        }
        throw std::runtime_error("could not reserve a TCP port with available UDP after 16 attempts");
    }

    NodeRuntimeConfig config_for(const TempDirectory& directory, int port = 0)
    {
        NodeRuntimeConfig config;
        config.data_dir = directory.path();
        config.node_name = "lifecycle-test";
        config.port = port;
        config.admin_port = 0;
        return config;
    }

    Outcome stop_before_initialize()
    {
        TempDirectory directory;
        {
            NodeRuntime runtime(config_for(directory));
            CHECK(!directory.has_session_store());
            runtime.shutdown();
            runtime.shutdown();
            CHECK(!directory.has_session_store());
        }
        CHECK(!directory.has_session_store());
        return Outcome::Pass;
    }

    Outcome stop_after_missing_identity()
    {
        TempDirectory directory;
        CHECK(!std::filesystem::exists(std::filesystem::path(directory.path()) / "identity.json"));
        {
            NodeRuntime runtime(config_for(directory));
            auto result = runtime.initialize();
            CHECK(!result);
            auto suite = smo::CryptoRegistry::instance().get_suite(smo::kSuitePurePQC);
            if (suite)
            {
                CHECK(result.error().code.category == smo::ErrorCategory::Storage);
                CHECK(result.error().code.code == 900);
                CHECK(result.error().message.find("cannot open identity file") != std::string::npos);
            }
            else
            {
#ifdef SMO_WITH_PQC
                CHECK(suite);
#else
                CHECK(result.error().code.category == smo::ErrorCategory::Crypto);
                std::printf("NOTE: PQC-off failed initialization stops before identity lookup; cleanup is checked.\n");
#endif
            }
            runtime.shutdown();
            runtime.shutdown();
            CHECK(!directory.has_session_store());
        }
        CHECK(!directory.has_session_store());
        return Outcome::Pass;
    }

    Outcome failed_tcp_bind_releases_udp_before_destruction()
    {
#ifndef SMO_WITH_PQC
        std::printf("UNAVAILABLE: TCP/UDP rollback case requires the daemon's PQC suite; no positive PQC coverage.\n");
        return Outcome::Unavailable;
#else
        TempDirectory directory;
        // Use the public command's real generation path; no crypto replacement
        // or alternate suite is introduced. CLI generation runs in its own process,
        // just as `smo-node init` does before a separate daemon invocation.
        CHECK(run_isolated([&directory] {
                  return NodeRuntime::cmd_init("lifecycle-rollback", directory.path()) == 0 ? Outcome::Pass
                                                                                            : Outcome::Fail;
              }) == Outcome::Pass);
        CHECK(std::filesystem::exists(std::filesystem::path(directory.path()) / "identity.json"));

        auto occupied_tcp = reserve_tcp_port_with_available_udp();
        {
            NodeRuntime runtime(config_for(directory, occupied_tcp.port));
            auto result = runtime.initialize();
            CHECK(!result);
            CHECK(result.error().code.category == smo::ErrorCategory::Transport);
            CHECK(result.error().code.code == 307);
            CHECK(result.error().message == "TCP bind failed");

            // This assertion runs while runtime is still alive, before another
            // shutdown call. It detects rollback deferred until destruction.
            Socket udp_rebound(SOCK_DGRAM);
            CHECK(bind_socket(udp_rebound, occupied_tcp.port, INADDR_ANY));
            CHECK(!directory.has_session_store());
            runtime.shutdown();
            runtime.shutdown();
            CHECK(!directory.has_session_store());
        }
        CHECK(!directory.has_session_store());
        return Outcome::Pass;
#endif
    }

} // namespace

int main()
{
    struct Test
    {
        const char* name;
        Outcome (*run)();
    };
    const Test tests[] = {
        {"shutdown before initialize is safe and does not persist sessions", stop_before_initialize},
        {"shutdown after failed initialization does not persist sessions", stop_after_missing_identity},
        {"failed mandatory TCP bind immediately releases acquired UDP",
         failed_tcp_bind_releases_udp_before_destruction},
    };
    int passed = 0;
    int failed = 0;
    int unavailable = 0;
    for (const auto& test : tests)
    {
        std::printf("TEST %s\n", test.name);
        try
        {
            const auto result = run_isolated(test.run);
            if (result == Outcome::Pass)
            {
                ++passed;
                std::printf("PASS\n");
            }
            else if (result == Outcome::Unavailable)
            {
                ++unavailable;
            }
            else
            {
                ++failed;
            }
        }
        catch (const std::exception& error)
        {
            std::printf("FAIL: %s\n", error.what());
            ++failed;
        }
    }
    std::printf("NodeRuntime lifecycle: %d passed, %d failed, %d unavailable\n", passed, failed, unavailable);
    return failed == 0 ? 0 : 1;
}
