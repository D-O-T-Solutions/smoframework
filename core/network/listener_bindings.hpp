// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions

#pragma once

#include "core/transport/transport.hpp"

namespace smo::network {

    // Owns only the daemon's bound listeners; no transport reference is stored.
    // The caller keeps concrete listener dependencies alive until cleanup and
    // decides UDP optionality and TCP startup policy.
    class ListenerBindings
    {
    public:
        ListenerBindings() = default;
        ~ListenerBindings() noexcept;

        ListenerBindings(const ListenerBindings&) = delete;
        ListenerBindings& operator=(const ListenerBindings&) = delete;
        ListenerBindings(ListenerBindings&&) = delete;
        ListenerBindings& operator=(ListenerBindings&&) = delete;

        // A live binding cannot be replaced. Close it before binding again.
        Result<void> bind_udp(Transport& transport, const Endpoint& endpoint);
        Result<void> bind_tcp(Transport& transport, const Endpoint& endpoint);

        // Borrowed handles remain valid until close() or owner destruction.
        TransportListener* udp() const noexcept { return udp_.get(); }
        TransportListener* tcp() const noexcept { return tcp_.get(); }

        // Attempt both closes, release both handles, then return the first error
        // in TCP/UDP order. Repeated close() calls are harmless.
        Result<void> close();

    private:
        ListenerPtr udp_;
        ListenerPtr tcp_;
    };

} // namespace smo::network
