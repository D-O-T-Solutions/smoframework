// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

#include "core/network/listener_bindings.hpp"

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

using namespace smo;
using smo::network::ListenerBindings;

namespace {

    struct ListenerState
    {
        int closes = 0;
        int destructions = 0;
        int close_error = 0;
        bool throw_on_close = false;
    };

    class FakeListener final : public TransportListener
    {
    public:
        FakeListener(std::shared_ptr<ListenerState> state, Endpoint endpoint)
            : state_(std::move(state)), endpoint_(std::move(endpoint))
        {
        }
        ~FakeListener() override { ++state_->destructions; }

        Result<SessionPtr> accept() override
        {
            return SMO_ERR_TRANSPORT(305, Error, NoRetry, None, "accept is not part of listener ownership tests");
        }

        Result<void> close() override
        {
            ++state_->closes;
            if (state_->throw_on_close)
                throw std::runtime_error("unexpected listener close exception");
            if (state_->close_error)
                return SMO_ERR_TRANSPORT(state_->close_error, Error, NoRetry, None, "listener close failed");
            return {};
        }

        Endpoint local_endpoint() const override { return endpoint_; }

    private:
        std::shared_ptr<ListenerState> state_;
        Endpoint endpoint_;
    };

    class FakeTransport final : public Transport
    {
    public:
        std::shared_ptr<ListenerState> state = std::make_shared<ListenerState>();
        int listens = 0;
        int listen_error = 0;
        bool empty_listener = false;

        std::string_view name() const override { return "fake"; }

        Result<ListenerPtr> listen(const Endpoint& endpoint) override
        {
            ++listens;
            if (listen_error)
                return SMO_ERR_TRANSPORT(listen_error, Error, RetryBackoff, Reconnect, "transport listen failed");
            if (empty_listener)
                return ListenerPtr{};
            return ListenerPtr(std::make_unique<FakeListener>(state, endpoint));
        }

        Result<SessionPtr> connect(const Endpoint&) override
        {
            return SMO_ERR_TRANSPORT(300, Error, NoRetry, None, "connect is not part of listener ownership tests");
        }
    };

    Endpoint endpoint(const char* scheme)
    {
        return Endpoint{scheme, "127.0.0.1", 7777, ""};
    }

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);                                                   \
            return false;                                                                                              \
        }                                                                                                              \
    } while (false)

    bool closes_owned_handles_once()
    {
        FakeTransport udp, tcp;
        {
            ListenerBindings bindings;
            CHECK(bindings.bind_udp(udp, endpoint("udp")));
            CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
            CHECK(bindings.udp() && bindings.tcp());
            CHECK(bindings.udp()->local_endpoint().scheme == "udp");
            CHECK(bindings.tcp()->local_endpoint().host == "127.0.0.1");
            CHECK(bindings.tcp()->local_endpoint().port == 7777);
            CHECK(udp.state->closes == 0 && udp.state->destructions == 0);
            CHECK(tcp.state->closes == 0 && tcp.state->destructions == 0);
            CHECK(bindings.close());
            CHECK(!bindings.udp() && !bindings.tcp());
            CHECK(bindings.close());
        }
        CHECK(udp.state->closes == 1 && udp.state->destructions == 1);
        CHECK(tcp.state->closes == 1 && tcp.state->destructions == 1);
        return true;
    }

    bool preserves_listen_errors_and_partial_bindings()
    {
        FakeTransport udp, tcp;
        tcp.listen_error = 307;
        ListenerBindings bindings;
        CHECK(bindings.bind_udp(udp, endpoint("udp")));
        auto result = bindings.bind_tcp(tcp, endpoint("tcp"));
        CHECK(!result && result.error().code.code == 307);
        CHECK(result.error().code.retry == RetryClass::RetryBackoff);
        CHECK(result.error().code.recovery == Recovery::Reconnect);
        CHECK(result.error().message == "transport listen failed");
        CHECK(bindings.udp() && !bindings.tcp());
        CHECK(udp.state->closes == 0);
        CHECK(bindings.close());
        CHECK(udp.state->closes == 1 && udp.state->destructions == 1);
        CHECK(tcp.state->closes == 0 && tcp.state->destructions == 0);
        return true;
    }

    bool caller_can_continue_after_udp_failure()
    {
        FakeTransport udp, tcp;
        udp.listen_error = 306;
        ListenerBindings bindings;
        CHECK(!bindings.bind_udp(udp, endpoint("udp")));
        CHECK(!bindings.udp());
        CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        CHECK(bindings.tcp());
        CHECK(bindings.close());
        CHECK(tcp.state->closes == 1 && tcp.state->destructions == 1);
        return true;
    }

    bool empty_cleanup_is_safe()
    {
        ListenerBindings bindings;
        CHECK(!bindings.udp() && !bindings.tcp());
        CHECK(bindings.close());
        CHECK(bindings.close());
        return true;
    }

    bool rejects_rebinding_without_replacing_handles()
    {
        FakeTransport udp, tcp, replacement;
        ListenerBindings bindings;
        CHECK(bindings.bind_udp(udp, endpoint("udp")));
        CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        auto* original_udp = bindings.udp();
        auto* original_tcp = bindings.tcp();
        CHECK(!bindings.bind_udp(replacement, endpoint("udp")));
        CHECK(!bindings.bind_tcp(replacement, endpoint("tcp")));
        CHECK(replacement.listens == 0);
        CHECK(bindings.udp() == original_udp && bindings.tcp() == original_tcp);
        CHECK(udp.state->closes == 0 && tcp.state->closes == 0);
        CHECK(bindings.close());
        CHECK(bindings.bind_tcp(replacement, endpoint("tcp")));
        CHECK(replacement.listens == 1);
        CHECK(bindings.close());
        CHECK(replacement.state->closes == 1 && replacement.state->destructions == 1);
        return true;
    }

    bool close_failure_does_not_skip_the_other_listener()
    {
        FakeTransport udp, tcp;
        udp.state->close_error = 305;
        tcp.state->close_error = 306;
        ListenerBindings bindings;
        CHECK(bindings.bind_udp(udp, endpoint("udp")));
        CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        auto result = bindings.close();
        CHECK(!result && result.error().code.code == 306);
        CHECK(!bindings.udp() && !bindings.tcp());
        CHECK(udp.state->closes == 1 && udp.state->destructions == 1);
        CHECK(tcp.state->closes == 1 && tcp.state->destructions == 1);
        CHECK(bindings.close());
        CHECK(udp.state->closes == 1 && tcp.state->closes == 1);
        return true;
    }

    bool returns_udp_close_error_after_tcp_cleanup()
    {
        FakeTransport udp, tcp;
        udp.state->close_error = 305;
        ListenerBindings bindings;
        CHECK(bindings.bind_udp(udp, endpoint("udp")));
        CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        auto result = bindings.close();
        CHECK(!result && result.error().code.code == 305);
        CHECK(udp.state->closes == 1 && tcp.state->closes == 1);
        return true;
    }

    bool destructor_releases_both_handles()
    {
        FakeTransport udp, tcp;
        {
            ListenerBindings bindings;
            CHECK(bindings.bind_udp(udp, endpoint("udp")));
            CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        }
        CHECK(udp.state->closes == 1 && udp.state->destructions == 1);
        CHECK(tcp.state->closes == 1 && tcp.state->destructions == 1);
        return true;
    }

    bool destructor_continues_after_unexpected_close_exception()
    {
        FakeTransport udp, tcp;
        tcp.state->throw_on_close = true;
        {
            ListenerBindings bindings;
            CHECK(bindings.bind_udp(udp, endpoint("udp")));
            CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        }
        CHECK(udp.state->closes == 1 && udp.state->destructions == 1);
        CHECK(tcp.state->closes == 1 && tcp.state->destructions == 1);
        return true;
    }

    bool rejects_empty_successful_listen()
    {
        FakeTransport empty, tcp;
        empty.empty_listener = true;
        ListenerBindings bindings;
        CHECK(!bindings.bind_udp(empty, endpoint("udp")));
        CHECK(!bindings.bind_tcp(empty, endpoint("tcp")));
        CHECK(!bindings.udp() && !bindings.tcp());
        CHECK(bindings.bind_tcp(tcp, endpoint("tcp")));
        CHECK(bindings.close());
        CHECK(tcp.state->closes == 1);
        return true;
    }

} // namespace

int main()
{
    struct Test
    {
        const char* name;
        bool (*run)();
    };
    const Test tests[] = {
        {"owned handles close once", closes_owned_handles_once},
        {"listen errors preserve partial bindings", preserves_listen_errors_and_partial_bindings},
        {"caller controls UDP failure policy", caller_can_continue_after_udp_failure},
        {"empty cleanup is safe", empty_cleanup_is_safe},
        {"rebind never replaces a live handle", rejects_rebinding_without_replacing_handles},
        {"close failure still cleans both handles", close_failure_does_not_skip_the_other_listener},
        {"UDP close failure follows TCP cleanup", returns_udp_close_error_after_tcp_cleanup},
        {"destructor releases both handles", destructor_releases_both_handles},
        {"destructor tolerates unexpected close exception", destructor_continues_after_unexpected_close_exception},
        {"successful empty handles are rejected", rejects_empty_successful_listen},
    };
    int failures = 0;
    for (const auto& test : tests)
    {
        const bool passed = test.run();
        std::printf("%s: %s\n", test.name, passed ? "PASS" : "FAIL");
        failures += passed ? 0 : 1;
    }
    return failures == 0 ? 0 : 1;
}
