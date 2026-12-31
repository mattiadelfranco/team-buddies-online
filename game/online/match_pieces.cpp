// match_pieces.cpp - a large block of bytes in packets that can get lost (match_pieces.h).
#include "match_pieces.h"
#include <algorithm>
#include <cstring>

namespace {
const uint32_t UDP_HEAD_BYTES = 28;         // what every packet costs on the line besides its own bytes (IP and UDP)
const uint32_t RELAY_HEAD_BYTES = 24;       // ... and the match server's head
const double BURST_BYTES = 32 * 1024;       // after a pause at most this much goes out at once
const uint32_t RESEND_MS = 300;             // a piece sent less than this ago may still be on its way
const uint32_t REPORT_MS = 100;             // the receiver speaks of what is missing this often
const uint32_t SILENCE_MS = 300;            // nothing came for this long: the last pieces may be lost too

uint32_t pieces_in(size_t bytes) { return (uint32_t)((bytes + PIECE_BYTES - 1) / PIECE_BYTES); }
}

void PieceSender::start(uint32_t id, std::vector<uint8_t> block, uint32_t bytes_per_second, uint32_t now_ms) {
    id_ = id;
    block_ = std::move(block);
    sent_at_.assign(pieces_in(block_.size()), 0);
    again_.clear();
    next_new_ = 0;
    rate_ = bytes_per_second;
    allowance_ = BURST_BYTES;
    filled_at_ = now_ms;
}

void PieceSender::stop() {
    block_ = {};
    sent_at_ = {};
    again_ = {};
}

size_t PieceSender::next_packet(uint8_t* packet, uint32_t now_ms) {
    if (!running()) return 0;
    allowance_ = std::min(BURST_BYTES, allowance_ + rate_ / 1000.0 * (now_ms - filled_at_));
    filled_at_ = now_ms;
    if (allowance_ <= 0) return 0;

    uint32_t index;
    if (!again_.empty()) {
        index = again_.front();
        again_.erase(again_.begin());
    } else if (next_new_ < pieces()) {
        index = next_new_++;
    } else return 0;

    const size_t from = (size_t)index * PIECE_BYTES;
    const size_t size = std::min<size_t>(PIECE_BYTES, block_.size() - from);
    const PiecePacket head = {id_, (uint32_t)block_.size(), index};
    memcpy(packet, &head, sizeof head);
    memcpy(packet + sizeof head, block_.data() + from, size);
    sent_at_[index] = now_ms;
    allowance_ -= (double)(sizeof head + size + UDP_HEAD_BYTES + RELAY_HEAD_BYTES);
    return sizeof head + size;
}

void PieceSender::missing(const MissingPacket& report, uint32_t now_ms) {
    if (!running() || report.id != id_) return;
    for (uint32_t k = 0; k < MISSING_SPAN; k++) {
        if (!((report.missing[k / 8] >> (k % 8)) & 1)) continue;
        if (report.first >= next_new_ || k >= next_new_ - report.first) break; // not sent yet: it goes out in its turn
        const uint32_t index = report.first + k;
        if (now_ms - sent_at_[index] < RESEND_MS) continue;
        sent_at_[index] = now_ms;           // the next report does not ask for it a second time
        again_.push_back(index);
    }
}

void PieceReceiver::start(uint32_t id, uint32_t now_ms) {
    *this = PieceReceiver();
    id_ = id;
    heard_at_ = reported_at_ = now_ms;
}

void PieceReceiver::piece(const uint8_t* packet, size_t size, uint32_t now_ms) {
    PiecePacket head;
    if (size <= sizeof head) return;
    memcpy(&head, packet, sizeof head);
    const size_t piece_bytes = size - sizeof head;
    if (head.id != id_ || head.block_bytes == 0 || head.block_bytes > (uint64_t)PIECES_MOST * PIECE_BYTES) return;
    if (here_.empty()) {                    // the first piece tells the block's size
        block_.resize(head.block_bytes);
        here_.assign(pieces_in(head.block_bytes), 0);
    }
    if (head.block_bytes != block_.size() || head.index >= here_.size()) return;
    const size_t from = (size_t)head.index * PIECE_BYTES;
    if (piece_bytes != std::min<size_t>(PIECE_BYTES, block_.size() - from)) return;

    heard_at_ = now_ms;
    if (here_[head.index]) return;
    memcpy(block_.data() + from, packet + sizeof head, piece_bytes);
    here_[head.index] = 1;
    here_count_++;
    past_newest_ = std::max(past_newest_, head.index + 1);
    while (first_missing_ < here_.size() && here_[first_missing_]) first_missing_++;
}

// Nothing has come at all: the sender may still be making the block, or its only piece was lost
bool PieceReceiver::first_piece_due(MissingPacket& report, uint32_t now_ms) {
    if (now_ms - reported_at_ < SILENCE_MS) return false;
    report = MissingPacket{};
    report.id = id_;
    report.missing[0] = 1;
    reported_at_ = now_ms;
    return true;
}

bool PieceReceiver::report_due(MissingPacket& report, uint32_t now_ms) {
    if (here_.empty()) return first_piece_due(report, now_ms);
    if (complete() || now_ms - reported_at_ < REPORT_MS) return false;
    // Pieces come in order, so one that is not here while a later one is has been lost. Those after the newest are
    // most likely still to come, unless nothing has come for a while.
    const uint32_t end = now_ms - heard_at_ > SILENCE_MS ? (uint32_t)here_.size() : past_newest_;
    report = MissingPacket{};
    report.id = id_;
    report.first = first_missing_;
    bool any = false;
    for (uint32_t k = 0; k < MISSING_SPAN && first_missing_ + k < end; k++) {
        if (here_[first_missing_ + k]) continue;
        report.missing[k / 8] |= (uint8_t)(1 << (k % 8));
        any = true;
    }
    if (any) reported_at_ = now_ms;
    return any;
}
