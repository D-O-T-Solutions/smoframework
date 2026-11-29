#pragma once

#include "../errors/error.hpp"
#include "../types.hpp"
#include "../crypto/impl.hpp"
#include "../crypto/suite.hpp"
#include "../session/session_crypto_context.hpp"
#include "../session/session_id.hpp"

#include <cstdint>
#include <vector>

namespace smo {

    // ── Constants for nonce construction ─────────────────────────────────
    inline constexpr size_t kNoncePrefixLen = 16;
    inline constexpr size_t kCounterLen = 8;
    inline constexpr size_t kSecureNonceLen = 24; // XChaCha20 needs 24-byte nonce

    // ── SecureSession ────────────────────────────────────────────────────
    //
    // Per DISCUSSION_0039 §5.5: PQ-secure handshake + AEAD transport.
    // Uses the configured CryptoProvider's KEM + AEAD + Signer + KDF.
    //
    // Handshake (1-RTT PQ key exchange):
    //   Client → Server: [pk_len(2)][kem_pk_client(use_pk_len)]
    //   Server → Client: [pk][ct][cert][sig] (each 2-byte length-prefixed)
    //   Client → Server: [ct_len(2)][ct2]
    //   Both derive session keys via HKDF(ss1 || ss2 || pk_client || pk_server)
    //
    // Post-handshake: all data encrypted with XChaCha20-Poly1305.
    // Wire format per message: [4-byte len][24-byte nonce][AEAD output]
    // ──────────────────────────────────────────────────────────────────────
    class SecureSession
    {
    public:
        enum class Role
        {
            Client,
            Server
        };

        // Handshake context string
        static constexpr uint8_t kHandshakeCtx[] = "smo-pq-handshake-v1";

        struct Config
        {
            Role role = Role::Client;

            // Server authentication (required for Role::Server)
            Bytes server_cert;        // signed certificate to present
            Bytes signing_secret_key; // identity key matching cert's pubkey

            // Client authentication (required for Role::Client)
            Bytes client_cert;               // signed certificate to present
            Bytes client_signing_secret_key; // identity key matching cert's pubkey

            // Trust & authorization (used by both Client and Server)
            Bytes root_public_key;      // mesh root public key for chain verification
            std::string mesh_id;        // mesh ID for authorization
            uint64_t current_epoch = 1; // Capability Epoch (C1.3): certs with epoch < current_epoch are revoked
        };

        // Take ownership of a connected socket fd.
        SecureSession(int fd, Config config, const CryptoProvider& crypto);
        ~SecureSession();

        SecureSession(SecureSession&&) noexcept;
        SecureSession& operator=(SecureSession&&) noexcept;
        SecureSession(const SecureSession&) = delete;
        SecureSession& operator=(const SecureSession&) = delete;

        // Perform the PQ handshake. Returns error on failure.
        Result<void> handshake();

        // Encrypted send: encrypts plaintext, writes to socket.
        Result<void> send(BytesView plaintext);

        // Encrypted recv: reads from socket, decrypts, returns plaintext.
        Result<Bytes> recv();

        // Transport framing only: [4-byte big-endian len][payload bytes].
        // NO AEAD is applied here — the G3 packet codec owns DATA-plane AEAD.
        // Used by the Packet path; non-Packet CBOR keeps using send()/recv().
        Result<void> send_framed(BytesView payload);
        Result<Bytes> recv_framed();

        // Accessors
        bool is_secure() const { return secure_; }
        BytesView peer_certificate() const { return peer_cert_; }
        BytesView peer_public_key() const { return peer_pk_; }
        int fd() const { return fd_; }

        // Packet crypto capability, populated after a successful handshake.
        const SessionCryptoContext& crypto_context() const { return crypto_context_; }

    private:
        int fd_ = -1;
        bool secure_ = false;
        Config config_;
        const CryptoProvider& crypto_;

        // Helper to verify certificate chain, expiry, Capability Epoch, and mesh authorization
        Result<void> verify_peer_certificate(BytesView cert_blob) const;

#ifdef SMO_TEST
        // Test access to verify_peer_certificate
    public:
        Result<void> test_verify_peer_certificate(BytesView cert_blob) const
        {
            return verify_peer_certificate(cert_blob);
        }
#endif

        // Handshake transcript state
        Bytes peer_pk_;   // peer's KEM public key
        Bytes peer_cert_; // peer's certificate (server cert for client)
        Bytes local_pk_;  // our KEM public key
        Bytes local_sk_;  // our KEM secret key

        // Session keys
        Bytes tx_key_;       // 32 bytes
        Bytes rx_key_;       // 32 bytes
        Bytes tx_nonce_pre_; // 16 bytes
        Bytes rx_nonce_pre_; // 16 bytes
        uint64_t tx_counter_ = 0;
        uint64_t rx_counter_ = 0;

        // G3 (B2/B3): session identity + packet crypto capability, derived
        // exactly once during derive_keys() and assembled after the handshake.
        SessionId session_id_{};
        SessionCryptoContext crypto_context_{};

        Result<void> client_handshake();
        Result<void> server_handshake();

        void derive_keys(BytesView ss1, BytesView ss2, BytesView pk_client, BytesView pk_server);
        void build_nonce(BytesView prefix, uint64_t counter, BytesMutView out);
    };

} // namespace smo
