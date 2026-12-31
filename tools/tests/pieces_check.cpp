// pieces_check.cpp - game/online/match_pieces.h over a line that loses, repeats and reorders packets.
// Run by test_match_pieces.py.
#include "game/online/match_pieces.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>

static int s_bad;
static void is(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok   " : "WRONG", what.c_str()); s_bad += !ok; }

// The block goes over a simulated line, one millisecond at a time. Returns how many ms it took, 0: it never arrived whole.
static uint32_t pass(size_t bytes, uint32_t rate, int loss_percent, uint32_t delay_ms, uint32_t start_ms, size_t* sent_bytes,
                     uint32_t seed = 7) {
    std::mt19937 random(seed);
    std::vector<uint8_t> block(bytes);
    for (uint8_t& b : block) b = (uint8_t)random();
    using Packet = std::vector<uint8_t>;
    std::multimap<uint32_t, Packet> to_receiver, to_sender; // by how many ms after the start they arrive
    PieceSender sender;
    PieceReceiver receiver;
    sender.start(5, block, rate, start_ms);
    receiver.start(5, start_ms);
    *sent_bytes = 0;
    const auto put = [&](std::multimap<uint32_t, Packet>& line, uint32_t at, Packet packet) {
        if ((int)(random() % 100) < loss_percent) return;
        line.emplace(at + delay_ms + random() % 5, packet);
        if (random() % 100 == 0) line.emplace(at + delay_ms + 9, packet); // now and then one comes twice
    };
    for (uint32_t t = 0; t < 120000; t++) {
        const uint32_t now = start_ms + t;
        uint8_t packet[PIECE_PACKET_MOST];
        while (size_t n = sender.next_packet(packet, now)) {
            *sent_bytes += n;
            put(to_receiver, t, Packet(packet, packet + n));
        }
        while (!to_receiver.empty() && to_receiver.begin()->first <= t) {
            receiver.piece(to_receiver.begin()->second.data(), to_receiver.begin()->second.size(), now);
            to_receiver.erase(to_receiver.begin());
        }
        MissingPacket report;
        if (receiver.report_due(report, now)) put(to_sender, t, Packet((uint8_t*)&report, (uint8_t*)&report + sizeof report));
        while (!to_sender.empty() && to_sender.begin()->first <= t) {
            sender.missing(*(const MissingPacket*)to_sender.begin()->second.data(), now);
            to_sender.erase(to_sender.begin());
        }
        if (receiver.complete()) return receiver.block() == block ? t + 1 : 0;
    }
    return 0;
}

int main() {
    const uint32_t rate = 512 * 1024;
    size_t sent = 0;
    uint32_t ms = pass(1100000, rate, 0, 30, 1000, &sent);
    is(ms > 1900 && ms < 2500, "1.1 MB, no loss: " + std::to_string(ms) + " ms");
    is(sent < 1100000 * 102 / 100, "nothing is sent twice for nothing");
    ms = pass(1100000, rate, 10, 80, 0xFFFFFF00u, &sent); // the ms counter starts over on the way
    is(ms > 0 && ms < 5000, "1.1 MB, 10% lost, 80 ms each way: " + std::to_string(ms) + " ms");
    is(sent < 1100000 * 125 / 100, "what is lost goes out again, and little else");
    is(pass(1, rate, 0, 5, 0, &sent) > 0, "one byte");
    uint32_t longest = 0, arrived = 0;
    const uint32_t tries = 50;
    for (uint32_t seed = 0; seed < tries; seed++) {
        ms = pass(10, rate, 30, 40, 1000, &sent, seed);
        arrived += ms > 0;
        longest = ms > longest ? ms : longest;
    }
    is(arrived == tries && longest < 4000, "a block of one piece, 30% lost, each time: at most " + std::to_string(longest) + " ms");
    is(pass(PIECE_BYTES * 3, rate, 30, 5, 0, &sent) > 0, "whole pieces, 30% lost");

    PieceReceiver receiver;
    receiver.start(5, 0);
    uint8_t packet[PIECE_PACKET_MOST] = {};
    PiecePacket head = {6, 2000, 0};
    memcpy(packet, &head, sizeof head);
    receiver.piece(packet, sizeof packet, 0);
    head = {5, 0xFFFFFFFF, 0};
    memcpy(packet, &head, sizeof head);
    receiver.piece(packet, sizeof packet, 0);
    head = {5, 2000, 1}; // the last piece of 2000 bytes is shorter than this packet
    memcpy(packet, &head, sizeof head);
    receiver.piece(packet, sizeof packet, 0);
    head = {5, 2000, 0xFFFFFFFF};
    memcpy(packet, &head, sizeof head);
    receiver.piece(packet, sizeof packet, 0);
    is(!receiver.complete() && receiver.percent() == 0, "another transfer's, too large, of a wrong size, out of place: refused");
    printf("%s\n", s_bad ? "WRONG" : "all ok");
    return s_bad != 0;
}
