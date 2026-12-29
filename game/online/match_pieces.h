// match_pieces.h - passing a large block of bytes (a match's snapshot) to another player in packets that can get lost.
//
// The sender cuts the block into pieces, numbers them and sends them in order, never faster than it is told. The
// receiver puts each one in its place and says now and then which ones are missing; the sender sends those again.
// Neither knows the network: netplay.cpp hands the packets over (tbmatch_proto.h, SYNC_DATA).
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

const uint32_t PIECE_BYTES = 1024;          // of the block, in one packet
const uint32_t PIECES_MOST = 40 * 1024;     // a block is refused above this (40 MB)
const uint32_t MISSING_SPAN = 1024;         // pieces one MissingPacket speaks of

#pragma pack(push, 1)
struct PiecePacket {                        // sender -> receiver; the piece's bytes follow
    uint32_t id;                            // the transfer's, given by the server
    uint32_t block_bytes;                   // of the whole block
    uint32_t index;                         // which piece: its first byte is index * PIECE_BYTES
};
struct MissingPacket {                      // receiver -> sender
    uint32_t id;
    uint32_t first;                         // the first piece the bits below speak of
    uint8_t missing[MISSING_SPAN / 8];      // bit k: piece first + k has not come
};
#pragma pack(pop)

const size_t PIECE_PACKET_MOST = sizeof(PiecePacket) + PIECE_BYTES;

class PieceSender {
public:
    void start(uint32_t id, std::vector<uint8_t> block, uint32_t bytes_per_second, uint32_t now_ms);
    void stop();
    bool running() const { return !block_.empty(); }
    // The next packet to send now, into packet (room for PIECE_PACKET_MOST). 0: none is due.
    size_t next_packet(uint8_t* packet, uint32_t now_ms);
    void missing(const MissingPacket& report, uint32_t now_ms);

private:
    uint32_t pieces() const { return (uint32_t)sent_at_.size(); }
    uint32_t id_ = 0;
    std::vector<uint8_t> block_;
    std::vector<uint32_t> sent_at_;         // when each piece last went out, ms
    std::vector<uint32_t> again_;           // pieces to send again, before any new one
    uint32_t next_new_ = 0;                 // the first piece never sent
    uint32_t rate_ = 0;                     // bytes a second, the packets' heads included
    double allowance_ = 0;                  // bytes that may go out now
    uint32_t filled_at_ = 0;                // when the allowance last grew, ms
};

class PieceReceiver {
public:
    void start(uint32_t id, uint32_t now_ms);
    void piece(const uint8_t* packet, size_t size, uint32_t now_ms);
    bool complete() const { return !here_.empty() && here_count_ == here_.size(); }
    int percent() const { return here_.empty() ? 0 : (int)(here_count_ * 100 / here_.size()); }
    // True when the sender should hear what is missing: report is filled in.
    bool report_due(MissingPacket& report, uint32_t now_ms);
    std::vector<uint8_t>& block() { return block_; }

private:
    bool first_piece_due(MissingPacket& report, uint32_t now_ms);

    uint32_t id_ = 0;
    std::vector<uint8_t> block_;
    std::vector<uint8_t> here_;             // 1: that piece has come
    size_t here_count_ = 0;
    uint32_t first_missing_ = 0;            // every piece before it has come
    uint32_t past_newest_ = 0;              // one past the highest piece that has come
    uint32_t heard_at_ = 0, reported_at_ = 0;
};
