// buddy_share.h - the players' Buddy packs in an online waiting room: which ones to get, in chunks, and what came of them.
//
// Each player sends its pack to the host, and the host passes it on to the others (netplay.cpp sends and receives). A pack
// only changes how Buddies look, so nothing here changes what the game computes, and a pack that does not arrive or cannot
// be used just leaves that player's Buddies in the port's own looks.
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include "game/hd/buddies/buddy_pack.h"

const size_t BUDDY_SHARE_CHUNK = 1024;       // bytes of a pack in one packet
const size_t BUDDY_SHARE_MAX = 256 * 1024;   // a larger pack stays on its own PC

// A request for the chunks of a pack that are still missing: bit i stands for chunk first + i
struct BuddyAsk {
    static const u32 CHUNKS = 256;
    u64 hash;
    u32 first;
    u8 bits[CHUNKS / 8];
};

class BuddyShare {
public:
    // read: this machine shows the packs too; without the HD graphics it only passes them on
    explicit BuddyShare(bool read) : read_(read) {}
    // The packs of the players in the room now, by their files' hashes (0: none) and sizes. Begins on those that are new
    // and forgets those that nobody has any more.
    void room(const u64* hashes, const u32* sizes, int players);
    // Fills in what to ask for. false: nothing is missing, or the last request is less than `every` ms old.
    bool ask(u64 hash, u32 now, u32 every, BuddyAsk& request);
    void chunk(u64 hash, u32 index, const u8* data, size_t length);
    // The whole file as it was sent; null while it is not here
    const std::vector<u8>* file(u64 hash) const;
    // Nothing more is to come of it: it was read or refused, or there is none
    bool settled(u64 hash);
    // Its number for buddy_pack_session()
    int pack(u64 hash);

private:
    // What the thread that reads a pack leaves behind
    struct Result {
        std::atomic<bool> done{false};
        bool usable = false;
        BuddyPack pack;
        std::string error;
    };
    struct Entry {
        u64 hash = 0;
        std::vector<u8> bytes;
        std::vector<bool> arrived;          // by chunk
        size_t missing = 0;                 // chunks
        u32 asked_at = 0;                   // ms, 0: never
        std::shared_ptr<Result> result;     // null: nobody reads it yet
        int id = NO_ID;                     // its number, once settled
    };
    static const int NO_ID = -1;
    Entry* find(u64 hash);
    void ask_for_all(Entry& entry);
    void read_when_complete(Entry& entry);
    bool read_;
    std::vector<Entry> entries_;
};
