#include "join_protocol.hpp"

#include "core/bootstrap/cbor.hpp"
#include "core/opcode/opcode.h"
#include "core/crypto/suite.hpp"
#include "core/crypto/impl.hpp"
#include "core/crypto/registry.hpp"
#include "core/crypto/hash_provider.hpp"
#include "core/enroll/join_token.hpp"
#include "core/errors/error.hpp"
#include "core/authority/authority.hpp"
#include "core/recovery/crl.hpp"
#include "core/certificate/certificate.hpp"
#include "core/network/ice/ice_candidate.hpp"
#include "core/mesh/mesh_manager.hpp"

#include <mutex>
#include <random>
#include <chrono>
#include <cstring>
#include <unordered_map>

namespace smo::join {

    // ── CBOR key constants ──────────────────────────────────────────────
    namespace {
        // JoinRequest keys (DISCUSSION_0039 §5.17, DISCUSSION_0040 §F2)
        constexpr uint64_t K_REQ_TOKEN = 1;
        constexpr uint64_t K_REQ_CSR = 2;
        constexpr uint64_t K_REQ_TIMESTAMP = 3;
        constexpr uint64_t K_REQ_NONCE = 4;
        constexpr uint64_t K_REQ_CSR_HASH = 5;
        constexpr uint64_t K_REQ_SIG = 6;
        constexpr uint64_t K_REQ_PROTOCOL_VER = 7;
        constexpr uint64_t K_REQ_CAPABILITIES = 8;
        constexpr uint64_t K_REQ_ICE_CANDIDATES = 9; // N4: ICE candidates

        // JoinResponse keys
        constexpr uint64_t K_RESP_CERT = 1;
        constexpr uint64_t K_RESP_MESH_ID = 2;
        constexpr uint64_t K_RESP_BOOT_TICKET = 3;
        constexpr uint64_t K_RESP_NONCE = 6;
        constexpr uint64_t K_RESP_SERVER_TIME = 7;
        constexpr uint64_t K_RESP_CAPABILITIES = 8;
        constexpr uint64_t K_RESP_ICE_CANDIDATES = 9; // N4: ICE candidates

        // SeedInfo sub-keys (encoded as CBOR map within seeds array)
        constexpr uint64_t K_SEED_ENDPOINT = 1;
        constexpr uint64_t K_SEED_REGION = 2;
        constexpr uint64_t K_SEED_WEIGHT = 3;
        constexpr uint64_t K_SEED_HEALTH_SCORE = 4;

        // BootstrapSyncRequest keys
        constexpr uint64_t K_SYNC_REQ_MESH_ID = 1;
        constexpr uint64_t K_SYNC_REQ_NODE_ID = 2;
        constexpr uint64_t K_SYNC_REQ_MF_REV = 3;
        constexpr uint64_t K_SYNC_REQ_CRL_REV = 4;
        constexpr uint64_t K_SYNC_REQ_MEMBER_REV = 5;
        constexpr uint64_t K_SYNC_REQ_POLICY_REV = 6;
        constexpr uint64_t K_SYNC_REQ_BOOT_TICKET = 7;
        constexpr uint64_t K_SYNC_REQ_PROTOCOL_VER = 9;

        // BootstrapSyncResponse keys
        constexpr uint64_t K_SYNC_RESP_MF_DELTA = 1;
        constexpr uint64_t K_SYNC_RESP_MEMBER_DELTA = 2;
        constexpr uint64_t K_SYNC_RESP_POLICY_DELTA = 3;
        constexpr uint64_t K_SYNC_RESP_CRL_DELTA = 4;
        constexpr uint64_t K_SYNC_RESP_MF_REV = 5;
        constexpr uint64_t K_SYNC_RESP_MEMBER_REV = 6;
        constexpr uint64_t K_SYNC_RESP_CRL_REV = 7;
        constexpr uint64_t K_SYNC_RESP_POLICY_REV = 8;
        constexpr uint64_t K_SYNC_RESP_SERVER_TIME = 10;
        constexpr uint64_t K_SYNC_RESP_SEEDS = 11;
    } // anonymous namespace

    // ── JoinRequest ──────────────────────────────────────────────────────
    Bytes JoinRequest::encode_cbor() const
    {
        cbor::Encoder enc;
        int fields = 2; // token + csr
        if (timestamp > 0)
            fields++;
        if (csr_hash.size() > 0)
            fields++;
        if (request_signature.size() > 0)
            fields++;
        fields++; // nonce always present
        fields++; // protocol_version always present
        if (capability_bitmap > 0)
            fields++;
        if (ice_candidates_cbor.size() > 0)
            fields++;
        enc.encode_map(fields);
        enc.encode_uint(K_REQ_PROTOCOL_VER);
        enc.encode_uint(protocol_version);
        enc.encode_uint(K_REQ_TOKEN);
        enc.encode_string(token);
        enc.encode_uint(K_REQ_CSR);
        enc.encode_string(csr_pem);
        if (timestamp > 0)
        {
            enc.encode_uint(K_REQ_TIMESTAMP);
            enc.encode_int(timestamp);
        }
        enc.encode_uint(K_REQ_NONCE);
        enc.encode_bytes(BytesView(nonce.data(), nonce.size()));
        if (csr_hash.size() > 0)
        {
            enc.encode_uint(K_REQ_CSR_HASH);
            enc.encode_bytes(BytesView(csr_hash));
        }
        if (request_signature.size() > 0)
        {
            enc.encode_uint(K_REQ_SIG);
            enc.encode_bytes(BytesView(request_signature));
        }
        if (capability_bitmap > 0)
        {
            enc.encode_uint(K_REQ_CAPABILITIES);
            enc.encode_uint(capability_bitmap);
        }
        if (ice_candidates_cbor.size() > 0)
        {
            enc.encode_uint(K_REQ_ICE_CANDIDATES);
            enc.encode_bytes(BytesView(ice_candidates_cbor));
        }
        return enc.take();
    }

    Result<JoinRequest> JoinRequest::decode_cbor(BytesView data)
    {
        cbor::Decoder dec(data);
        JoinRequest req;
        auto map_sz = dec.decode_map_size();
        if (!map_sz)
            return map_sz.error();

        for (size_t i = 0; i < map_sz.value(); ++i)
        {
            auto key = dec.decode_uint();
            if (!key)
                return key.error();
            switch (key.value())
            {
            case K_REQ_TOKEN: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                req.token = std::move(v.value());
                break;
            }
            case K_REQ_CSR: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                req.csr_pem = std::move(v.value());
                break;
            }
            case K_REQ_TIMESTAMP: {
                auto v = dec.decode_int();
                if (!v)
                    return v.error();
                req.timestamp = v.value();
                break;
            }
            case K_REQ_NONCE: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                if (v.value().size() == 8)
                    std::memcpy(req.nonce.data(), v.value().data(), 8);
                break;
            }
            case K_REQ_CSR_HASH: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                req.csr_hash = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_REQ_SIG: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                req.request_signature = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_REQ_PROTOCOL_VER: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.protocol_version = static_cast<uint8_t>(v.value());
                break;
            }
            case K_REQ_CAPABILITIES: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.capability_bitmap = v.value();
                break;
            }
            case K_REQ_ICE_CANDIDATES: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                req.ice_candidates_cbor = Bytes(v.value().begin(), v.value().end());
                break;
            }
            default: {
                auto r = dec.skip();
                if (!r)
                    return r.error();
            }
            }
        }
        return req;
    }

    // ── JoinResponse ────────────────────────────────────────────────────
    static void encode_seed_info(cbor::Encoder& enc, const SeedInfo& si)
    {
        enc.encode_map(4);
        enc.encode_uint(K_SEED_ENDPOINT);
        enc.encode_string(si.endpoint);
        if (!si.region.empty())
        {
            enc.encode_uint(K_SEED_REGION);
            enc.encode_string(si.region);
        }
        enc.encode_uint(K_SEED_WEIGHT);
        enc.encode_uint(si.weight);
        enc.encode_uint(K_SEED_HEALTH_SCORE);
        uint64_t fixed = 0;
        std::memcpy(&fixed, &si.health_score, sizeof(double));
        enc.encode_uint(fixed);
    }

    static SeedInfo decode_seed_info(cbor::Decoder& dec)
    {
        SeedInfo si;
        auto map_sz = dec.decode_map_size();
        if (!map_sz)
            return si;
        for (size_t i = 0; i < map_sz.value(); ++i)
        {
            auto key = dec.decode_uint();
            if (!key)
                return si;
            switch (key.value())
            {
            case K_SEED_ENDPOINT: {
                auto v = dec.decode_string();
                if (v)
                    si.endpoint = std::move(v.value());
                break;
            }
            case K_SEED_REGION: {
                auto v = dec.decode_string();
                if (v)
                    si.region = std::move(v.value());
                break;
            }
            case K_SEED_WEIGHT: {
                auto v = dec.decode_uint();
                if (v)
                    si.weight = static_cast<uint32_t>(v.value());
                break;
            }
            case K_SEED_HEALTH_SCORE: {
                auto v = dec.decode_uint();
                if (v)
                {
                    uint64_t f = v.value();
                    std::memcpy(&si.health_score, &f, sizeof(double));
                }
                break;
            }
            default: {
                auto r = dec.skip();
                if (!r)
                    return si;
            }
            }
        }
        return si;
    }

    Bytes JoinResponse::encode_cbor() const
    {
        cbor::Encoder enc;
        int fields = 0;
        if (!certificate_pem.empty())
            fields++;
        if (!mesh_id.empty())
            fields++;
        if (!bootstrap_ticket.empty())
            fields++;
        fields++; // nonce always present
        if (server_time > 0)
            fields++;
        if (capability_bitmap > 0)
            fields++;
        if (ice_candidates_cbor.size() > 0)
            fields++;
        if (fields == 0)
            fields = 1;
        enc.encode_map(fields);
        if (!certificate_pem.empty())
        {
            enc.encode_uint(K_RESP_CERT);
            enc.encode_string(certificate_pem);
        }
        if (!mesh_id.empty())
        {
            enc.encode_uint(K_RESP_MESH_ID);
            enc.encode_string(mesh_id);
        }
        if (!bootstrap_ticket.empty())
        {
            enc.encode_uint(K_RESP_BOOT_TICKET);
            enc.encode_bytes(BytesView(bootstrap_ticket));
        }
        enc.encode_uint(K_RESP_NONCE);
        enc.encode_bytes(BytesView(nonce.data(), nonce.size()));
        if (server_time > 0)
        {
            enc.encode_uint(K_RESP_SERVER_TIME);
            enc.encode_int(server_time);
        }
        if (capability_bitmap > 0)
        {
            enc.encode_uint(K_RESP_CAPABILITIES);
            enc.encode_uint(capability_bitmap);
        }
        if (ice_candidates_cbor.size() > 0)
        {
            enc.encode_uint(K_RESP_ICE_CANDIDATES);
            enc.encode_bytes(BytesView(ice_candidates_cbor));
        }
        return enc.take();
    }

    Result<JoinResponse> JoinResponse::decode_cbor(BytesView data)
    {
        cbor::Decoder dec(data);
        JoinResponse resp;
        auto map_sz = dec.decode_map_size();
        if (!map_sz)
            return map_sz.error();

        for (size_t i = 0; i < map_sz.value(); ++i)
        {
            auto key = dec.decode_uint();
            if (!key)
                return key.error();
            switch (key.value())
            {
            case K_RESP_CERT: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                resp.certificate_pem = std::move(v.value());
                break;
            }
            case K_RESP_MESH_ID: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                resp.mesh_id = std::move(v.value());
                break;
            }
            case K_RESP_BOOT_TICKET: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.bootstrap_ticket = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_RESP_NONCE: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                if (v.value().size() == 8)
                    std::memcpy(resp.nonce.data(), v.value().data(), 8);
                break;
            }
            case K_RESP_SERVER_TIME: {
                auto v = dec.decode_int();
                if (!v)
                    return v.error();
                resp.server_time = v.value();
                break;
            }
            case K_RESP_CAPABILITIES: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                resp.capability_bitmap = v.value();
                break;
            }
            case K_RESP_ICE_CANDIDATES: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.ice_candidates_cbor = Bytes(v.value().begin(), v.value().end());
                break;
            }
            default: {
                auto r = dec.skip();
                if (!r)
                    return r.error();
            }
            }
        }
        return resp;
    }

    // ── BootstrapSyncRequest ───────────────────────────────────────────
    Bytes BootstrapSyncRequest::encode_cbor() const
    {
        cbor::Encoder enc;
        int fields = 1; // protocol_version always present
        if (!mesh_id.empty())
            fields++;
        if (!node_id.empty())
            fields++;
        if (!bootstrap_ticket.empty())
            fields++;
        if (manifest_revision > 0)
            fields++;
        if (crl_revision > 0)
            fields++;
        if (membership_revision > 0)
            fields++;
        if (policy_revision > 0)
            fields++;
        enc.encode_map(fields);
        enc.encode_uint(K_SYNC_REQ_PROTOCOL_VER);
        enc.encode_uint(protocol_version);
        if (!mesh_id.empty())
        {
            enc.encode_uint(K_SYNC_REQ_MESH_ID);
            enc.encode_string(mesh_id);
        }
        if (!node_id.empty())
        {
            enc.encode_uint(K_SYNC_REQ_NODE_ID);
            enc.encode_string(node_id);
        }
        if (!bootstrap_ticket.empty())
        {
            enc.encode_uint(K_SYNC_REQ_BOOT_TICKET);
            enc.encode_bytes(BytesView(bootstrap_ticket));
        }
        if (manifest_revision > 0)
        {
            enc.encode_uint(K_SYNC_REQ_MF_REV);
            enc.encode_uint(manifest_revision);
        }
        if (crl_revision > 0)
        {
            enc.encode_uint(K_SYNC_REQ_CRL_REV);
            enc.encode_uint(crl_revision);
        }
        if (membership_revision > 0)
        {
            enc.encode_uint(K_SYNC_REQ_MEMBER_REV);
            enc.encode_uint(membership_revision);
        }
        if (policy_revision > 0)
        {
            enc.encode_uint(K_SYNC_REQ_POLICY_REV);
            enc.encode_uint(policy_revision);
        }
        return enc.take();
    }

    Result<BootstrapSyncRequest> BootstrapSyncRequest::decode_cbor(BytesView data)
    {
        cbor::Decoder dec(data);
        BootstrapSyncRequest req;
        auto map_sz = dec.decode_map_size();
        if (!map_sz)
            return map_sz.error();

        for (size_t i = 0; i < map_sz.value(); ++i)
        {
            auto key = dec.decode_uint();
            if (!key)
                return key.error();
            switch (key.value())
            {
            case K_SYNC_REQ_MESH_ID: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                req.mesh_id = std::move(v.value());
                break;
            }
            case K_SYNC_REQ_NODE_ID: {
                auto v = dec.decode_string();
                if (!v)
                    return v.error();
                req.node_id = std::move(v.value());
                break;
            }
            case K_SYNC_REQ_BOOT_TICKET: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                req.bootstrap_ticket = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_SYNC_REQ_MF_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.manifest_revision = v.value();
                break;
            }
            case K_SYNC_REQ_CRL_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.crl_revision = v.value();
                break;
            }
            case K_SYNC_REQ_MEMBER_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.membership_revision = v.value();
                break;
            }
            case K_SYNC_REQ_POLICY_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.policy_revision = v.value();
                break;
            }
            case K_SYNC_REQ_PROTOCOL_VER: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                req.protocol_version = static_cast<uint8_t>(v.value());
                break;
            }
            default: {
                auto r = dec.skip();
                if (!r)
                    return r.error();
            }
            }
        }
        return req;
    }

    // ── BootstrapSyncResponse ───────────────────────────────────────────
    Bytes BootstrapSyncResponse::encode_cbor() const
    {
        cbor::Encoder enc;
        int fields = 0;
        if (!manifest_delta.empty())
            fields++;
        if (!membership_delta.empty())
            fields++;
        if (!policy_delta.empty())
            fields++;
        if (!crl_delta.empty())
            fields++;
        if (manifest_revision > 0)
            fields++;
        if (membership_revision > 0)
            fields++;
        if (crl_revision > 0)
            fields++;
        if (policy_revision > 0)
            fields++;
        if (!seeds.empty())
            fields++;
        if (server_time > 0)
            fields++;
        if (fields == 0)
            fields = 1;
        enc.encode_map(fields);
        if (!manifest_delta.empty())
        {
            enc.encode_uint(K_SYNC_RESP_MF_DELTA);
            enc.encode_bytes(BytesView(manifest_delta));
        }
        if (!membership_delta.empty())
        {
            enc.encode_uint(K_SYNC_RESP_MEMBER_DELTA);
            enc.encode_bytes(BytesView(membership_delta));
        }
        if (!policy_delta.empty())
        {
            enc.encode_uint(K_SYNC_RESP_POLICY_DELTA);
            enc.encode_bytes(BytesView(policy_delta));
        }
        if (!crl_delta.empty())
        {
            enc.encode_uint(K_SYNC_RESP_CRL_DELTA);
            enc.encode_bytes(BytesView(crl_delta));
        }
        if (manifest_revision > 0)
        {
            enc.encode_uint(K_SYNC_RESP_MF_REV);
            enc.encode_uint(manifest_revision);
        }
        if (membership_revision > 0)
        {
            enc.encode_uint(K_SYNC_RESP_MEMBER_REV);
            enc.encode_uint(membership_revision);
        }
        if (crl_revision > 0)
        {
            enc.encode_uint(K_SYNC_RESP_CRL_REV);
            enc.encode_uint(crl_revision);
        }
        if (policy_revision > 0)
        {
            enc.encode_uint(K_SYNC_RESP_POLICY_REV);
            enc.encode_uint(policy_revision);
        }
        if (!seeds.empty())
        {
            enc.encode_uint(K_SYNC_RESP_SEEDS);
            enc.encode_array(seeds.size());
            for (auto& si : seeds)
                encode_seed_info(enc, si);
        }
        if (server_time > 0)
        {
            enc.encode_uint(K_SYNC_RESP_SERVER_TIME);
            enc.encode_int(server_time);
        }
        return enc.take();
    }

    Result<BootstrapSyncResponse> BootstrapSyncResponse::decode_cbor(BytesView data)
    {
        cbor::Decoder dec(data);
        BootstrapSyncResponse resp;
        auto map_sz = dec.decode_map_size();
        if (!map_sz)
            return map_sz.error();

        for (size_t i = 0; i < map_sz.value(); ++i)
        {
            auto key = dec.decode_uint();
            if (!key)
                return key.error();
            switch (key.value())
            {
            case K_SYNC_RESP_MF_DELTA: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.manifest_delta = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_SYNC_RESP_MEMBER_DELTA: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.membership_delta = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_SYNC_RESP_POLICY_DELTA: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.policy_delta = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_SYNC_RESP_CRL_DELTA: {
                auto v = dec.decode_bytes();
                if (!v)
                    return v.error();
                resp.crl_delta = Bytes(v.value().begin(), v.value().end());
                break;
            }
            case K_SYNC_RESP_MF_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                resp.manifest_revision = v.value();
                break;
            }
            case K_SYNC_RESP_MEMBER_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                resp.membership_revision = v.value();
                break;
            }
            case K_SYNC_RESP_CRL_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                resp.crl_revision = v.value();
                break;
            }
            case K_SYNC_RESP_POLICY_REV: {
                auto v = dec.decode_uint();
                if (!v)
                    return v.error();
                resp.policy_revision = v.value();
                break;
            }
            case K_SYNC_RESP_SEEDS: {
                auto arr_sz = dec.decode_array_size();
                if (!arr_sz)
                    return arr_sz.error();
                for (size_t j = 0; j < arr_sz.value(); ++j)
                {
                    resp.seeds.push_back(decode_seed_info(dec));
                }
                break;
            }
            case K_SYNC_RESP_SERVER_TIME: {
                auto v = dec.decode_int();
                if (!v)
                    return v.error();
                resp.server_time = v.value();
                break;
            }
            default: {
                auto r = dec.skip();
                if (!r)
                    return r.error();
            }
            }
        }
        return resp;
    }

    // ── Join FSM transition table ────────────────────────────────────────

    std::vector<smo::TransitionRule> join_transition_table()
    {
        using enum JoinState;
        using enum JoinEvent;
        return {
            // Main path
            {static_cast<int64_t>(NEW), static_cast<int64_t>(TOKEN_PARSED), static_cast<int64_t>(TOKEN_RECEIVED)},
            {static_cast<int64_t>(TOKEN_RECEIVED), static_cast<int64_t>(CSR_BUILT), static_cast<int64_t>(CSR_CREATED)},
            {static_cast<int64_t>(CSR_CREATED), static_cast<int64_t>(MSG_SENT), static_cast<int64_t>(JOIN_SENT)},
            {static_cast<int64_t>(JOIN_SENT), static_cast<int64_t>(RESPONSE_RCVD), static_cast<int64_t>(WAIT_RESPONSE)},
            {static_cast<int64_t>(WAIT_RESPONSE), static_cast<int64_t>(RESPONSE_RCVD),
             static_cast<int64_t>(CERT_RECEIVED)},

            // CERT_VERIFY — new state per §5.21
            {static_cast<int64_t>(CERT_RECEIVED), static_cast<int64_t>(CERT_VERIFIED),
             static_cast<int64_t>(CERT_VERIFY)},
            {static_cast<int64_t>(CERT_RECEIVED), static_cast<int64_t>(CERT_INVALID), static_cast<int64_t>(FAILED)},

            // Bootstrap sync
            {static_cast<int64_t>(CERT_VERIFY), static_cast<int64_t>(SYNC_REQUESTED),
             static_cast<int64_t>(BOOTSTRAP_SYNC)},
            {static_cast<int64_t>(BOOTSTRAP_SYNC), static_cast<int64_t>(SYNC_COMPLETE),
             static_cast<int64_t>(WAIT_SYNC)},

            // Gossip sync
            {static_cast<int64_t>(WAIT_SYNC), static_cast<int64_t>(GOSSIP_STARTED), static_cast<int64_t>(GOSSIP_SYNC)},
            {static_cast<int64_t>(GOSSIP_SYNC), static_cast<int64_t>(GOSSIP_COMPLETE),
             static_cast<int64_t>(WAIT_GOSSIP)},
            {static_cast<int64_t>(WAIT_GOSSIP), static_cast<int64_t>(GOSSIP_COMPLETE), static_cast<int64_t>(READY)},

            // DEGRADED state (P2): timeout from WAIT_GOSSIP if no peers
            {static_cast<int64_t>(WAIT_GOSSIP), static_cast<int64_t>(GOSSIP_TIMEOUT), static_cast<int64_t>(DEGRADED)},
            {static_cast<int64_t>(DEGRADED), static_cast<int64_t>(GOSSIP_COMPLETE), static_cast<int64_t>(READY)},
            {static_cast<int64_t>(DEGRADED), static_cast<int64_t>(TIMEOUT), static_cast<int64_t>(FAILED)},
            {static_cast<int64_t>(DEGRADED), static_cast<int64_t>(FAIL), static_cast<int64_t>(FAILED)},

            // Retry / failure
            {static_cast<int64_t>(WAIT_RESPONSE), static_cast<int64_t>(TIMEOUT), static_cast<int64_t>(JOIN_SENT)},
            {static_cast<int64_t>(WAIT_SYNC), static_cast<int64_t>(TIMEOUT), static_cast<int64_t>(BOOTSTRAP_SYNC)},
            {static_cast<int64_t>(WAIT_GOSSIP), static_cast<int64_t>(TIMEOUT), static_cast<int64_t>(GOSSIP_SYNC)},
            {static_cast<int64_t>(WAIT_RESPONSE), static_cast<int64_t>(FAIL), static_cast<int64_t>(FAILED)},
            {static_cast<int64_t>(WAIT_SYNC), static_cast<int64_t>(FAIL), static_cast<int64_t>(FAILED)},
            {static_cast<int64_t>(WAIT_GOSSIP), static_cast<int64_t>(FAIL), static_cast<int64_t>(FAILED)},
            {static_cast<int64_t>(CERT_VERIFY), static_cast<int64_t>(FAIL), static_cast<int64_t>(FAILED)},
        };
    }

    std::vector<smo::StateTimeout> join_timeout_table()
    {
        using enum JoinState;
        return {
            {static_cast<int64_t>(WAIT_RESPONSE), 30'000'000'000ULL, static_cast<int64_t>(FAILED)}, // 30s → FAILED
            {static_cast<int64_t>(WAIT_SYNC), 30'000'000'000ULL, static_cast<int64_t>(FAILED)},     // 30s → FAILED
            {static_cast<int64_t>(WAIT_GOSSIP), 60'000'000'000ULL, static_cast<int64_t>(DEGRADED)}, // 60s → DEGRADED
            {static_cast<int64_t>(DEGRADED), 120'000'000'000ULL, static_cast<int64_t>(FAILED)},     // 120s → FAILED
        };
    }

    namespace {
        Bytes hex_to_bytes(const std::string& hex)
        {
            Bytes out;
            out.reserve(hex.size() / 2);
            for (size_t i = 0; i + 1 < hex.size(); i += 2)
            {
                char buf[3] = {hex[i], hex[i + 1], 0};
                out.push_back(static_cast<uint8_t>(std::strtoul(buf, nullptr, 16)));
            }
            return out;
        }

        // ── Nonce dedup cache (P6) ────────────────────────────────────
        // Key: Blake3(mesh_id || nonce)
        // Value: expiry_unix_sec
        // Thread-safe via mutex.
        struct NonceCache
        {
            std::mutex mtx;
            std::unordered_map<std::string, int64_t> map;

            bool check_and_insert(const std::string& mesh_id, const std::array<uint8_t, 8>& nonce, int64_t ttl_sec,
                                  int64_t now_sec)
            {
                // Build key: Blake3(mesh_id || nonce)
                Bytes raw;
                raw.insert(raw.end(), mesh_id.begin(), mesh_id.end());
                raw.insert(raw.end(), nonce.begin(), nonce.end());
                auto& hp = HashProvider::default_provider();
                auto key_bytes = hp.hash(BytesView(raw));
                std::string key(key_bytes.begin(), key_bytes.end());

                std::lock_guard<std::mutex> lock(mtx);

                // Evict expired entries on access
                for (auto it = map.begin(); it != map.end();)
                {
                    if (it->second <= now_sec)
                        it = map.erase(it);
                    else
                        ++it;
                }

                auto it = map.find(key);
                if (it != map.end())
                {
                    return false; // replay detected
                }

                int64_t expiry = (ttl_sec > 0) ? ttl_sec : (now_sec + 300); // default 5min
                map[key] = expiry;
                return true;
            }
        };

        NonceCache g_nonce_cache;
    } // namespace

    void clear_nonce_cache()
    {
        std::lock_guard<std::mutex> lock(g_nonce_cache.mtx);
        g_nonce_cache.map.clear();
    }

    // ── process_join_request ────────────────────────────────────────────
    // Server-side: validates JoinRequest → issues cert → returns JoinResponse

    Result<JoinResponse> process_join_request(const JoinRequest& req, MeshManager& mesh_mgr,
                                              authority::MeshAuthority& authority)
    {
        // 1. Parse token
        auto token_result = enroll::parse_token(req.token);
        if (!token_result)
        {
            return SMO_ERR_CERT(213, Error, NoRetry, None, "Invalid join token: " + token_result.error().message);
        }
        const auto& token = token_result.value();

        // 2. Verify timestamp (±30s window)
        auto now_sec =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
                .count();
        if (std::llabs(now_sec - req.timestamp) > 30)
        {
            return SMO_ERR_CERT(214, Error, NoRetry, None, "JoinRequest timestamp outside ±30s window");
        }

        // 3. Check token expiry
        if (token.expiry_unix_sec > 0 && now_sec > token.expiry_unix_sec)
        {
            return SMO_ERR_CERT(213, Error, NoRetry, None, "Join token expired");
        }

        // 3.5 Nonce dedup (P6): Blake3(mesh_id || nonce) scoped per mesh
        if (!g_nonce_cache.check_and_insert(token.mesh_id, req.nonce, token.expiry_unix_sec, now_sec))
        {
            return SMO_ERR_CERT(219, Error, NoRetry, None, "JoinRequest nonce replay detected");
        }

        // 4. Verify request_signature: sign(token || timestamp || nonce || csr_hash)
        //    The joining node signs with its own identity key, so we must verify
        //    against the public key embedded in the CSR (csr.new_public_key).
        //    The token issuer field only identifies the issuing authority; it is
        //    NOT the key used to sign this request.
        auto& reg = CryptoRegistry::instance();
        auto crypto_result = reg.get_suite(token.cipher_suite_id);
        if (!crypto_result)
            return crypto_result.error();
        const auto* crypto = crypto_result.value();

        // 3.75 Token signature verification (P0-S1): the joining node's request
        // signature proves knowledge of its CSR key, but it does NOT prove the
        // token itself was issued by our authority. An attacker can mint a token
        // with an arbitrary role/admission and present a self-created CSR. We
        // must verify the token's own signature against the issuing authority's
        // public key (root or authority) before trusting token.admission.role.
        {
            // v1 (HMAC) tokens carry no issuer and no issuer signature → the
            // packet path cannot authenticate them; reject explicitly.
            if (enroll::token_is_v1(token))
            {
                return SMO_ERR_CERT(212, Error, NoRetry, ManualIntervention,
                                    "v1 HMAC join token rejected: use a v2 token issued by this mesh authority");
            }

            // Resolve issuer key: "root:<fingerprint>" → mesh root key (loaded by
            // the authority from the mesh manifest), "authority:<fingerprint>" →
            // the seed authority's own public key.
            const Bytes* issuer_key = nullptr;
            std::string expected_fp;
            if (token.issuer.rfind("root:", 0) == 0)
            {
                issuer_key = &authority.root_public_key();
                expected_fp = token.issuer.substr(5);
            }
            else if (token.issuer.rfind("authority:", 0) == 0)
            {
                issuer_key = &authority.authority_public_key();
                expected_fp = token.issuer.substr(10);
            }
            else
            {
                return SMO_ERR_CERT(212, Error, NoRetry, ManualIntervention,
                                    "Join token has unrecognized issuer: " + token.issuer);
            }

            if (issuer_key->empty())
            {
                return SMO_ERR_CERT(212, Error, NoRetry, ManualIntervention,
                                    "Authority public key not loaded; cannot verify join token");
            }

            // Fingerprint bound: issuer's "<fingerprint>" is the leading hex of
            // the resolved public key (see smo-admin generate-invite), so a token
            // claiming "root:<X>" must be bound to the actual mesh root key.
            std::string actual_fp = bytes_to_hex(*issuer_key).substr(0, expected_fp.size());
            if (expected_fp != actual_fp)
            {
                return SMO_ERR_CERT(212, Error, NoRetry, ManualIntervention, "Join token issuer fingerprint mismatch");
            }

            auto validate_res = enroll::validate_token(token, crypto->signer, BytesView(*issuer_key), crypto->hash);
            if (!validate_res)
            {
                return validate_res.error();
            }
        }

        Bytes csr_bytes = hex_to_bytes(req.csr_pem);
        auto csr_result = CertificateSigningRequest::deserialize(BytesView(csr_bytes));
        if (!csr_result)
        {
            return SMO_ERR_CERT(217, Error, NoRetry, None, "Invalid CSR: " + csr_result.error().message);
        }

        {
            Bytes sig_check;
            sig_check.insert(sig_check.end(), req.token.begin(), req.token.end());
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 56) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 48) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 40) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 32) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 24) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 16) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>((req.timestamp >> 8) & 0xFF));
            sig_check.push_back(static_cast<uint8_t>(req.timestamp & 0xFF));
            sig_check.insert(sig_check.end(), req.nonce.begin(), req.nonce.end());
            sig_check.insert(sig_check.end(), req.csr_hash.begin(), req.csr_hash.end());

            auto verify_res = crypto->signer.verify(BytesView(sig_check), BytesView(req.request_signature),
                                                    BytesView(csr_result.value().new_public_key));
            if (!verify_res || !verify_res.value())
            {
                return SMO_ERR_CERT(216, Error, NoRetry, None, "JoinRequest signature verification failed");
            }
        }

        // 6. Issue certificate via Authority
        auto cert_result = authority.sign_csr(BytesView(csr_bytes), token.mesh_id);
        if (!cert_result)
        {
            return SMO_ERR_CERT(218, Error, NoRetry, None,
                                "Failed to issue certificate: " + cert_result.error().message);
        }

        // 7. Register node in registry
        const auto& cert = cert_result.value();
        auto hash_res = cert.cert_hash(crypto->hash);
        std::string fp = hash_res ? bytes_to_hex(hash_res.value()) : "unknown";

        authority::NodeRecord node_rec;
        node_rec.node_id_hex = bytes_to_hex(cert.subject_pubkey);
        node_rec.mesh_id = token.mesh_id;
        node_rec.role = token.admission.role;
        node_rec.status = "active";
        node_rec.epoch = static_cast<uint64_t>(cert.epoch);
        node_rec.last_seen = now_sec;
        node_rec.cert_fingerprint = fp;
        (void)authority.registry().register_node(node_rec);

        // 8. Build lightweight JoinResponse: certificate + mesh_id + bootstrap ticket
        JoinResponse resp;
        resp.nonce = req.nonce;
        resp.certificate_pem = bytes_to_hex(cert.serialize_full());
        resp.mesh_id = token.mesh_id;
        resp.capability_bitmap =
            req.capability_bitmap & (join::CAP_DELTA_SYNC | join::CAP_COMPRESSION | join::CAP_CRT |
                                     join::CAP_CONTRACT_SYNC | join::CAP_ANTI_ENTROPY | join::CAP_COMPRESSION_ZSTD |
                                     join::CAP_COMPRESSION_BROTLI | join::CAP_STREAM_CONTRACT | join::CAP_FILE_VAULT |
                                     join::CAP_GPU_COMPUTE | join::CAP_RUNTIME_NEGOTIATE | join::CAP_ICE_LITE);

        // N4: Include authority's ICE candidates in response if client supports ICE
        if (req.capability_bitmap & join::CAP_ICE_LITE)
        {
            // For now, include a minimal set - in production the authority would gather its own candidates
            // This is a placeholder; the actual ICE candidates would come from the authority's IceAgent
            network::ice::IceConfig ice_cfg;
            network::ice::IceAgent ice_agent(ice_cfg);
            // Gather with minimal endpoints (authority's public endpoints)
            std::vector<Endpoint> auth_endpoints;
            for (const auto& bep : mesh_mgr.get_current_mesh().value()->config.bootstrap_endpoints)
            {
                Endpoint ep;
                // Parse bootstrap endpoint string
                size_t colon = bep.find(':');
                if (colon != std::string::npos)
                {
                    ep.scheme = "tcp";
                    ep.host = bep.substr(0, colon);
                    ep.port = static_cast<uint16_t>(std::stoi(bep.substr(colon + 1)));
                    auth_endpoints.push_back(ep);
                }
            }
            if (!auth_endpoints.empty())
            {
                auto gather_res = ice_agent.gather(auth_endpoints);
                if (gather_res)
                {
                    resp.ice_candidates_cbor = ice_agent.encode_candidates_cbor();
                }
            }
        }

        // Bootstrap ticket: opaque CBOR with {mesh_id, node_id, timestamp, hmac}
        // Used by BOOTSTRAP_SYNC to authenticate the node.
        {
            // Build bootstrap ticket payload (without signature)
            cbor::Encoder enc;
            enc.encode_map(4);
            enc.encode_uint(1);
            enc.encode_string(token.mesh_id);
            enc.encode_uint(2);
            enc.encode_string(bytes_to_hex(cert.subject_pubkey));
            enc.encode_uint(3);
            enc.encode_int(now_sec);
            // 4: signature field - will be filled after signing
            enc.encode_uint(4);
            enc.encode_bytes(Bytes{}); // placeholder for signature
            Bytes ticket_payload = enc.take();

            // Sign the ticket payload with authority's private key
            auto sig_res = authority.sign_data(BytesView(ticket_payload), authority.rng());
            if (!sig_res)
            {
                return sig_res.error();
            }

            // Now encode the final ticket with the signature
            cbor::Encoder enc2;
            enc2.encode_map(4);
            enc2.encode_uint(1);
            enc2.encode_string(token.mesh_id);
            enc2.encode_uint(2);
            enc2.encode_string(bytes_to_hex(cert.subject_pubkey));
            enc2.encode_uint(3);
            enc2.encode_int(now_sec);
            enc2.encode_uint(4);
            enc2.encode_bytes(BytesView(sig_res.value()));
            resp.bootstrap_ticket = enc2.take();
        }

        return resp;
    }

    // ── process_bootstrap_sync ───────────────────────────────────────────
    // Server-side: epoch-based delta sync for post-join bootstrap

    Result<BootstrapSyncResponse> process_bootstrap_sync(const BootstrapSyncRequest& req, MeshManager& mesh_mgr,
                                                         authority::MeshAuthority& authority, recovery::CRL* crl)
    {
        auto mesh_res = mesh_mgr.get_current_mesh();
        if (!mesh_res)
        {
            return SMO_ERR_PROTOCOL(900, Error, NoRetry, None, "No active mesh for bootstrap sync");
        }
        auto& ctx = mesh_res.value();
        auto& cfg = ctx->config;
        uint64_t current_epoch = static_cast<uint64_t>(cfg.epoch);

        BootstrapSyncResponse resp;
        resp.nonce = req.nonce;
        resp.manifest_revision = current_epoch;

        // Manifest delta (signed envelope)
        if (req.manifest_revision < current_epoch)
        {
            // Build manifest data payload
            cbor::Encoder enc;
            enc.encode_map(4);
            enc.encode_uint(1);
            enc.encode_string(cfg.mesh_id);
            enc.encode_uint(2);
            enc.encode_uint(current_epoch);
            enc.encode_uint(3);
            enc.encode_string(cfg.display_name.empty() ? cfg.mesh_id : cfg.display_name);
            enc.encode_uint(4);
            enc.encode_array(cfg.bootstrap_endpoints.size());
            for (auto& ep : cfg.bootstrap_endpoints)
                enc.encode_string(ep);
            Bytes manifest_data = enc.take();

            // Sign canonical(data || epoch) — spec Q6; prev_hash pending
            Bytes sign_msg = manifest_data;
            for (int b = 7; b >= 0; --b)
                sign_msg.push_back(static_cast<uint8_t>((current_epoch >> (b * 8)) & 0xFF));

            auto sig_res = authority.sign_data(BytesView(sign_msg), authority.rng());
            if (!sig_res)
            {
                return sig_res.error();
            }

            // Build final signed envelope
            cbor::Encoder enc_final;
            enc_final.encode_map(3);
            enc_final.encode_uint(1);
            enc_final.encode_bytes(BytesView(manifest_data));
            enc_final.encode_uint(2);
            enc_final.encode_bytes(BytesView(sig_res.value()));
            enc_final.encode_uint(3);
            enc_final.encode_uint(current_epoch);
            resp.manifest_delta = enc_final.take();
        }

        // Membership delta
        resp.membership_revision = current_epoch;
        if (req.membership_revision < current_epoch)
        {
            auto nodes = authority.registry().list_nodes(cfg.mesh_id);
            if (nodes && !nodes.value().empty())
            {
                cbor::Encoder enc;
                enc.encode_array(nodes.value().size());
                for (auto& n : nodes.value())
                {
                    enc.encode_map(5);
                    enc.encode_uint(1);
                    enc.encode_string(n.node_id_hex);
                    enc.encode_uint(2);
                    enc.encode_string(n.role);
                    enc.encode_uint(3);
                    enc.encode_string(n.status);
                    enc.encode_uint(4);
                    enc.encode_uint(n.epoch);
                    enc.encode_uint(5);
                    enc.encode_int(n.last_seen);
                }
                resp.membership_delta = enc.take();
            }
        }

        // CRL delta
        resp.crl_revision = current_epoch;
        if (crl && req.crl_revision < current_epoch)
        {
            auto entries = crl->entries_since(req.crl_revision);
            if (!entries.empty())
            {
                cbor::Encoder enc;
                enc.encode_array(entries.size());
                for (auto& e : entries)
                {
                    enc.encode_map(4);
                    enc.encode_uint(1);
                    enc.encode_string(e.cert_fingerprint);
                    enc.encode_uint(2);
                    enc.encode_string(e.node_id_hex);
                    enc.encode_uint(3);
                    enc.encode_uint(e.epoch);
                    enc.encode_uint(4);
                    enc.encode_int(e.revoked_at);
                }
                resp.crl_delta = enc.take();
            }
        }

        // Policy delta
        resp.policy_revision = current_epoch;

        // Seed info for gossip bootstrap (moved from JOIN_RESPONSE)
        auto mesh_res_seeds = mesh_mgr.get_mesh(req.mesh_id);
        if (mesh_res_seeds)
        {
            for (auto& ep : mesh_res_seeds.value()->config.bootstrap_endpoints)
            {
                SeedInfo si;
                si.endpoint = ep;
                resp.seeds.push_back(si);
            }
        }

        return resp;
    }

} // namespace smo::join
