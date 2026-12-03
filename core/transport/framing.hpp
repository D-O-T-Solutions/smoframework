#pragma once

#include "../errors/error.hpp"
#include "../types.hpp"
#include "socket_platform.hpp"

#include <cstdint>

namespace smo {

    // FrameHeader (RFC 0042): magic(4) + payload_len(4) + flags(1) + channel_id(2) = 11 bytes
    // For backward compatibility, channel_id=0 means "no channel" (legacy single-stream mode)
#pragma pack(push, 1)
    struct FrameHeader
    {
        uint32_t magic{0x534D4F01}; // "SMO\1"
        uint32_t payload_len{0};
        uint8_t flags{0};
        uint16_t channel_id{0}; // 0 = legacy/no channel
    };
#pragma pack(pop)

    static_assert(sizeof(FrameHeader) == 11, "FrameHeader must be 11 bytes");

    // Flags
    inline constexpr uint8_t kFrameFlagNone = 0x00;
    inline constexpr uint8_t kFrameFlagVersion = 0x01; // version handshake frame
    inline constexpr uint8_t kFrameFlagClose = 0x02;   // graceful close
    inline constexpr uint8_t kFrameFlagChannel = 0x04; // frame carries channel_id

    // Write a frame with optional channel_id: header + payload.
    // If channel_id != 0, kFrameFlagChannel is set automatically.
    void frame_write(BytesView payload, uint8_t flags, uint16_t channel_id, Bytes& out);

    // Legacy overload for backward compatibility (channel_id=0, no channel flag)
    inline void frame_write(BytesView payload, uint8_t flags, Bytes& out)
    {
        frame_write(payload, flags, 0, out);
    }

    // Read a frame from buf. On success returns the frame size (header + payload).
    // Returns 0 if the buffer is too small to contain a complete frame.
    // Fills out_header and out_payload with the parsed frame.
    // out_payload references the input buffer (zero-copy).
    size_t frame_read(BytesView buf, FrameHeader& out_header, BytesView& out_payload);

    // Version handshake constants
    inline constexpr uint32_t kTransportVersion = 1;

    // Connection purpose negotiated during the version handshake.
    //   Join = enrollment (plain CBOR JoinRequest, no certificate yet)
    //   Sync = authenticated PQ SecureSession + raw application CBOR
    //          (e.g. BootstrapSyncRequest); NOT G3 packets
    //   Data = authenticated PQ SecureSession + G3 packets
    enum class ConnectionType : uint8_t
    {
        Data = 0,
        Join = 1,
        Sync = 2,
    };

    // Perform a version handshake on an already-connected socket fd.
    // Wire: [version:4][connection_type:1] both directions.
    // Client declares the type; server reports the received type via out_type.
    // Returns the negotiated version on success.
    Result<uint32_t> version_handshake_client(SocketHandle fd, ConnectionType type = ConnectionType::Data);
    Result<uint32_t> version_handshake_server(SocketHandle fd, ConnectionType* out_type = nullptr);

    // Length-prefixed field framing over a raw socket (u16 BE length + payload).
    // Used by the join domain to send JoinRequest/JoinResponse CBOR before a
    // SecureSession exists. Exposed here so both client and server share one
    // implementation (RFC 0007 AMEND-5).
    Result<void> write_field(SocketHandle fd, BytesView data);
    Result<Bytes> read_field(SocketHandle fd);

} // namespace smo
