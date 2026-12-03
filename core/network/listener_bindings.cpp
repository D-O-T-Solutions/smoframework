// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

#include "core/network/listener_bindings.hpp"

#include <string>
#include <utility>

namespace smo::network {

    namespace {

        Result<void> bind_listener(ListenerPtr& binding, Transport& transport, const Endpoint& endpoint,
                                   const char* name)
        {
            if (binding)
                return SMO_ERR_TRANSPORT(306, Error, NoRetry, None, std::string(name) + " listener already bound");

            auto listener = transport.listen(endpoint);
            if (!listener)
                return std::move(listener).error();
            if (!listener.value())
                return SMO_ERR_TRANSPORT(306, Error, NoRetry, None,
                                         std::string(name) + " transport returned an empty listener");

            binding = std::move(listener).value();
            return {};
        }

        Result<void> close_listener(ListenerPtr& binding)
        {
            // Detach first so a failed close cannot leave an apparently live
            // binding behind, and destruction always releases the handle.
            auto listener = std::move(binding);
            if (!listener)
                return {};
            return listener->close();
        }

    } // namespace

    ListenerBindings::~ListenerBindings() noexcept
    {
        // Concrete listeners should return errors. Keep destruction best-effort
        // even if an implementation unexpectedly throws during one close.
        try
        {
            (void)close_listener(tcp_);
        }
        catch (...)
        {
        }
        try
        {
            (void)close_listener(udp_);
        }
        catch (...)
        {
        }
    }

    Result<void> ListenerBindings::bind_udp(Transport& transport, const Endpoint& endpoint)
    {
        return bind_listener(udp_, transport, endpoint, "UDP");
    }

    Result<void> ListenerBindings::bind_tcp(Transport& transport, const Endpoint& endpoint)
    {
        return bind_listener(tcp_, transport, endpoint, "TCP");
    }

    Result<void> ListenerBindings::close()
    {
        auto tcp_result = close_listener(tcp_);
        auto udp_result = close_listener(udp_);
        if (!tcp_result)
            return std::move(tcp_result).error();
        return udp_result;
    }

} // namespace smo::network
