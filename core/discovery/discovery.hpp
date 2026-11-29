#pragma once

#include "../certificate/certificate.hpp"
#include "../errors/error.hpp"
#include "../identity/identity.hpp"
#include "../transport/transport.hpp"
#include "../types.hpp"
#include "core/network/ice/ice_candidate.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace smo {

    namespace network::sync {
        class MembershipSync;
    }

    // ===========================================================================
    // Discovery error codes (400-409)
    // ===========================================================================
    namespace DiscoveryErrc {
        inline constexpr ErrorCode PeerNotFound(ErrorCategory::Discovery, 400, Severity::Info, RetryClass::RetrySafe,
                                                Recovery::None);
        inline constexpr ErrorCode PeerUnreachable(ErrorCategory::Discovery, 401, Severity::Warn,
                                                   RetryClass::RetryBackoff, Recovery::None);
        inline constexpr ErrorCode PeerSuspect(ErrorCategory::Discovery, 402, Severity::Info, RetryClass::RetrySafe,
                                               Recovery::None);
        inline constexpr ErrorCode PeerTimeout(ErrorCategory::Discovery, 403, Severity::Warn, RetryClass::NoRetry,
                                               Recovery::None);
        inline constexpr ErrorCode MembershipTableFull(ErrorCategory::Discovery, 405, Severity::Warn,
                                                       RetryClass::NoRetry, Recovery::None);
        inline constexpr ErrorCode BootstrapNoSeeds(ErrorCategory::Discovery, 406, Severity::Error,
                                                    RetryClass::RetryBackoff, Recovery::ManualIntervention);
    } // namespace DiscoveryErrc

    // ===========================================================================
    // PeerState
    // ===========================================================================
    enum class PeerState : uint8_t
    {
        Unknown = 0,
        Online = 1,
        Suspect = 2,
        Offline = 3,
    };

    const char* to_string(PeerState s) noexcept;

    // ===========================================================================
    // PeerRecord
    // ===========================================================================
    // Mapped address from STUN (RFC 5389) — the public IP:port as seen by STUN server
    struct MappedAddress
    {
        std::string ip; // IPv4 or IPv6
        uint16_t port = 0;
        bool is_ipv6 = false;
        int64_t discovered_at = 0; // timestamp when discovered

        bool empty() const noexcept { return ip.empty() || port == 0; }
        std::string to_string() const
        {
            if (empty())
                return "";
            if (is_ipv6)
                return "[" + ip + "]:" + std::to_string(port);
            return ip + ":" + std::to_string(port);
        }
    };

    struct PeerRecord
    {
        NodeID node_id;
        std::string display_name;         // human-friendly name (from cert)
        std::string hostname;             // OS hostname
        std::string mesh_name;            // mesh this record belongs to
        Role role = Role::Reader;         // from Membership Certificate
        std::vector<std::string> tags;    // user-defined tags
        std::string platform;             // "linux", "windows", ...
        std::string arch;                 // "x86_64", "arm64", ...
        std::string version;              // SMO runtime version
        std::string location;             // optional physical/logical location
        std::vector<std::string> aliases; // alternative names
        Endpoint endpoint;
        MappedAddress mapped_address; // STUN-discovered public address
        bool relay_capable = false;   // N3: node can act as relay (relay:true)
        PeerState state = PeerState::Unknown;
        int64_t last_seen = 0;
        int ping_misses = 0;
        double rtt_ms = 0.0;                                 // moving average RTT
        std::vector<network::ice::Candidate> ice_candidates; // N4: ICE candidates

        Bytes serialize() const;
        static Result<PeerRecord> deserialize(BytesView data);
    };

    // ===========================================================================
    // MembershipTable
    // ===========================================================================
    class MembershipTable
    {
    public:
        MembershipTable() = default;
        explicit MembershipTable(size_t capacity) : capacity_(capacity) {}

        Result<void> upsert(PeerRecord record);
        Result<PeerRecord> lookup(const NodeID& id) const;
        Result<PeerRecord> lookup_by_name(const std::string& name) const;
        std::vector<PeerRecord> peers() const;
        std::vector<PeerRecord> peers_with_state(PeerState state) const;

        // Filter methods for Selection Engine
        std::vector<PeerRecord> peers_by_role(Role role) const;
        std::vector<PeerRecord> peers_by_tag(const std::string& tag) const;
        std::vector<PeerRecord> peers_by_os(const std::string& os) const;
        std::vector<PeerRecord> peers_by_arch(const std::string& arch) const;
        std::vector<PeerRecord> peers_by_mesh(const std::string& mesh_name) const;

        Result<void> remove(const NodeID& id);
        size_t count() const noexcept { return records_.size(); }
        size_t capacity() const noexcept { return capacity_; }
        void set_capacity(size_t cap) noexcept { capacity_ = cap; }

        Bytes serialize() const;
        static Result<MembershipTable> deserialize(BytesView data);

    private:
        static uint64_t to_key(const NodeID& id);

        std::unordered_map<uint64_t, PeerRecord> records_;
        size_t capacity_ = 1000;
    };

    // ===========================================================================
    // HealthMonitor
    // ===========================================================================
    class HealthMonitor
    {
    public:
        void record_ping(const NodeID& id, int64_t now);
        Result<void> record_pong(const NodeID& id, int64_t now);

        // Advance time; mark peers as Suspect/Offline based on misses
        void tick(MembershipTable& table, int64_t now,
                  int64_t ping_timeout_ns = 5000000000LL, // 5s
                  int max_misses = 3);

        PeerState state(const NodeID& id) const;
        int ping_misses(const NodeID& id) const;

    private:
        struct PingRecord
        {
            int64_t sent_at;
            int misses;
        };
        static uint64_t to_key(const NodeID& id);
        std::unordered_map<uint64_t, PingRecord> pings_;
    };

    // ===========================================================================
    // Discovery protocol messages (HELLO, WELCOME, PING, PONG, DISCOVER,
    // NODE_INFO, OFFLINE)
    // ===========================================================================
    struct HelloMsg
    {
        NodeID node_id;
        uint64_t pubkey_fingerprint = 0; // first 8 bytes of pubkey hash
        uint16_t protocol_version = 1;
        Endpoint endpoint; // advertised reachable endpoint (tcp://host:port)

        Bytes serialize() const;
        static Result<HelloMsg> deserialize(BytesView data);
    };

    struct WelcomeMsg
    {
        NodeID node_id;
        PeerRecord peer_record;

        Bytes serialize() const;
        static Result<WelcomeMsg> deserialize(BytesView data);
    };

    struct PingMsg
    {
        int64_t timestamp = 0;
        uint64_t sequence = 0;
        NodeID sender_id; // node that sent the PING

        Bytes serialize() const;
        static Result<PingMsg> deserialize(BytesView data);
    };

    struct PongMsg
    {
        int64_t timestamp = 0; // echo of PingMsg.timestamp
        NodeID sender_id;      // node that sent the PONG

        Bytes serialize() const;
        static Result<PongMsg> deserialize(BytesView data);
    };

    struct DiscoverMsg
    {
        Bytes serialize() const;
        static Result<DiscoverMsg> deserialize(BytesView data);
    };

    struct NodeInfoMsg
    {
        PeerRecord peer_record;

        Bytes serialize() const;
        static Result<NodeInfoMsg> deserialize(BytesView data);
    };

    struct OfflineMsg
    {
        NodeID node_id;
        uint8_t reason = 0;

        Bytes serialize() const;
        static Result<OfflineMsg> deserialize(BytesView data);
    };

    // ===========================================================================
    // UDP Discovery Protocol — wire format helpers
    //
    // Every UDP datagram carries: [magic:uint8=0x44('D')][type:uint8][payload]
    // ===========================================================================
    inline constexpr uint8_t kDiscoveryMagic = 0x44; // 'D'

    enum class DiscoveryMsgType : uint8_t
    {
        Hello = 1,
        Welcome = 2,
        Ping = 3,
        Pong = 4,
        Discover = 5,
        NodeInfo = 6,
        Offline = 7,
    };

    // Wrap serialized payload with magic + type header for UDP transmission
    inline Bytes wrap_discovery_msg(DiscoveryMsgType type, BytesView payload)
    {
        Bytes out;
        out.reserve(2 + payload.size());
        out.push_back(kDiscoveryMagic);
        out.push_back(static_cast<uint8_t>(type));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    // Peek first two bytes and return true if the buffer is a valid discovery frame
    inline bool is_discovery_msg(BytesView data)
    {
        return data.size() >= 2 && data[0] == kDiscoveryMagic;
    }

    // Extract type from a discovery frame (caller must check is_discovery_msg first)
    inline DiscoveryMsgType discovery_msg_type(BytesView data)
    {
        return static_cast<DiscoveryMsgType>(data[1]);
    }

    // Strip magic+type header and return payload. Returns empty view if too short.
    inline BytesView discovery_payload(BytesView data)
    {
        if (data.size() < 2)
            return {};
        return data.subspan(2);
    }

    // ===========================================================================
    // Bootstrap
    // ===========================================================================
    class Bootstrap
    {
    public:
        // Try each seed endpoint until one responds with WELCOME.
        // Returns the first peer that responds.
        static Result<PeerRecord> find_seed(const std::vector<Endpoint>& seeds, Transport& transport,
                                            const NodeID& local_id, int64_t now);
    };

    // ===========================================================================
    // DiscoveryEngine
    // ===========================================================================
    // Dispatch a UDP discovery datagram to the appropriate Engine handler.
    // Extracts magic+type header, deserializes payload, calls handle_*.
    // Returns OK (possibly empty) for known types; propagates errors only for
    // structural deserialization failures.
    Result<void> dispatch_discovery_datagram(BytesView data, class DiscoveryEngine& engine, const Endpoint& from,
                                             int64_t now_ns);

    class DiscoveryEngine
    {
    public:
        DiscoveryEngine(MembershipTable& table, HealthMonitor& monitor, Transport& transport);

        // Receive a pointer to the membership event sync so membership changes
        // discovered here are emitted as events for gossip propagation.
        void set_membership_sync(network::sync::MembershipSync* ms) noexcept { membership_sync_ = ms; }

        // Handle incoming discovery messages
        Result<void> handle_hello(const HelloMsg& msg, const Endpoint& from, int64_t now);
        Result<void> handle_welcome(const WelcomeMsg& msg, int64_t now);
        Result<void> handle_ping(const PingMsg& msg, int64_t now);
        Result<void> handle_pong(const PongMsg& msg, int64_t now);
        Result<void> handle_discover(const DiscoverMsg& msg, const Endpoint& from, int64_t now);
        Result<void> handle_node_info(const NodeInfoMsg& msg, int64_t now);
        Result<void> handle_offline(const OfflineMsg& msg, int64_t now);

        // Periodic maintenance
        void tick(int64_t now);

        const MembershipTable& table() const noexcept { return table_; }
        const HealthMonitor& monitor() const noexcept { return monitor_; }

    private:
        MembershipTable& table_;
        HealthMonitor& monitor_;
        Transport& transport_;
        network::sync::MembershipSync* membership_sync_ = nullptr;

        void send_node_info(const Endpoint& to) const;
    };

} // namespace smo
