// buddy_share.cpp - see buddy_share.h
#include "buddy_share.h"
#include <algorithm>
#include <cstring>
#include <thread>
#include "game/platform/platform_common.h"

namespace {

// Reading a pack's pictures can take a second, which would stop the waiting room: it is done on threads of its own, and on
// few at a time, since another player decides how many packs come.
const int READERS = 2;
std::atomic<int> s_readers{0};

} // namespace

BuddyShare::Entry* BuddyShare::find(u64 hash) {
    for (Entry& entry : entries_) if (entry.hash == hash) return &entry;
    return nullptr;
}

void BuddyShare::ask_for_all(Entry& entry) {
    entry.missing = (entry.bytes.size() + BUDDY_SHARE_CHUNK - 1) / BUDDY_SHARE_CHUNK;
    entry.arrived.assign(entry.missing, false);
}

void BuddyShare::room(const u64* hashes, const u32* sizes, int players) {
    const auto nobody_has = [&](const Entry& entry) { return std::find(hashes, hashes + players, entry.hash) == hashes + players; };
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(), nobody_has), entries_.end());
    for (int player = 0; player < players; player++) {
        const u64 hash = hashes[player];
        const u32 size = sizes[player];
        if (!hash || !size || size > BUDDY_SHARE_MAX || find(hash)) continue;
        Entry entry;
        entry.hash = hash;
        if (hash == buddy_pack_hash()) entry.bytes = buddy_pack_file(); // this machine has that one itself
        else {
            entry.bytes.assign(size, 0);
            ask_for_all(entry);
        }
        entries_.push_back(std::move(entry));
    }
}

bool BuddyShare::ask(u64 hash, u32 now, u32 every, BuddyAsk& request) {
    Entry* entry = find(hash);
    if (!entry || !entry->missing) return false;
    if (entry->asked_at && now - entry->asked_at <= every) return false;
    entry->asked_at = now ? now : 1; // 0 is "never"
    request = BuddyAsk();
    request.hash = hash;
    while (entry->arrived[request.first]) request.first++;
    const size_t chunks = entry->arrived.size();
    for (u32 i = 0; i < BuddyAsk::CHUNKS && request.first + i < chunks; i++)
        if (!entry->arrived[request.first + i]) request.bits[i / 8] |= (u8)(1 << (i % 8));
    return true;
}

void BuddyShare::chunk(u64 hash, u32 index, const u8* data, size_t length) {
    Entry* entry = find(hash);
    if (!entry || index >= entry->arrived.size() || entry->arrived[index]) return;
    const size_t at = index * BUDDY_SHARE_CHUNK;
    if (length != std::min(BUDDY_SHARE_CHUNK, entry->bytes.size() - at)) return;
    memcpy(&entry->bytes[at], data, length);
    entry->arrived[index] = true;
    if (--entry->missing) return;
    if (buddy_pack_hash_of(entry->bytes) != hash) ask_for_all(*entry); // damaged on the way: all of it again
    else plog("netplay: a Buddy pack is here (%zu bytes)\n", entry->bytes.size());
}

const std::vector<u8>* BuddyShare::file(u64 hash) const {
    for (const Entry& entry : entries_) if (entry.hash == hash) return entry.missing ? nullptr : &entry.bytes;
    return nullptr;
}

void BuddyShare::read_when_complete(Entry& entry) {
    if (entry.id != NO_ID || entry.missing) return;
    if (!read_) {
        entry.id = BUDDY_PACK_NONE;
        return;
    }
    entry.id = buddy_pack_known(entry.hash); // from an earlier session, or this machine's own
    if (entry.id != NO_ID) return;
    if (!entry.result) {
        if (s_readers >= READERS) return; // at a later call
        s_readers++;
        entry.result = std::make_shared<Result>();
        // the thread has copies of its own: the room may forget the entry while it reads
        std::thread([result = entry.result, bytes = entry.bytes] {
            result->usable = buddy_pack_read(bytes, result->pack, result->error);
            result->done = true;
            s_readers--;
        }).detach();
        return;
    }
    if (!entry.result->done) return;
    if (entry.result->usable) entry.id = buddy_pack_add(entry.hash, std::move(entry.result->pack));
    else {
        plog("netplay: a player's Buddy pack is not used: %s\n", entry.result->error.c_str());
        entry.id = BUDDY_PACK_NONE;
    }
    entry.result.reset();
}

bool BuddyShare::settled(u64 hash) {
    Entry* entry = find(hash);
    if (!entry) return true;
    read_when_complete(*entry);
    return entry->id != NO_ID;
}

int BuddyShare::pack(u64 hash) {
    const bool is_settled = settled(hash);
    const Entry* entry = find(hash);
    return entry && is_settled ? entry->id : (int)BUDDY_PACK_NONE;
}
