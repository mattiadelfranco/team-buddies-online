// buddy_pack.h - a Buddy pack (.tbbuddy): how Buddies move and look in the HD look, from a file.
// Format: docs/TBBUDDY_FORMAT.md. A pack changes the picture only, but for the
// animations that say they count in the rules (buddy_rules.h).
#pragma once
#include <string>
#include <vector>
#include "buddy_skin.h"
#include "psx.h"

enum BuddyPartName { BUDDY_BODY, BUDDY_RIGHT_HAND, BUDDY_LEFT_HAND, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT, BUDDY_PARTS };
// What a Buddy is doing, as the game has it (buddy_pose.cpp)
enum BuddyMove {
    BUDDY_STILL, BUDDY_WALK, BUDDY_IDLE, BUDDY_LOOKOUT, BUDDY_JUMP, BUDDY_KICK, BUDDY_ORDER, BUDDY_BRAKE, BUDDY_CELEBRATE,
    BUDDY_VICTORY, BUDDY_DEFEAT, BUDDY_MOVES
};
struct BuddyKey { float at = 0, move[3] = {}, turn[3] = {}; };   // ticks; right, up, forward; degrees: forward, to its right, over to its right
struct BuddyAnimation {
    u32 looks = 0;                        // a bit for each of hd_buddy_look()'s
    int move = 0;                         // a BuddyMove
    float length = 0;                     // ticks, 25 a second
    bool loop = false;
    bool counts = false;                  // in the rules (buddy_rules.h), not only in the picture
    std::vector<BuddyKey> parts[BUDDY_PARTS];   // a part with none stays the game's
};
struct BuddyPack { std::string name; std::vector<BuddyAnimation> animations; BuddySkins skins; };

// The pack of g_settings.buddy_pack (TB_BUDDY: another file) is read and checked; none, or one that is refused (a line in
// the log says why), leaves the port's own Buddies.
void buddy_pack_init();
// The packs this run knows, by a number each; never forgotten, for what is drawn from them is kept
enum { BUDDY_PACK_OWN = 0, BUDDY_PACK_NONE = 1, BUDDY_PACKS = 256 };
const BuddyPack& buddy_pack(int id = BUDDY_PACK_OWN);
// Online each player's team shows in that player's pack (buddy_share.h): the file of this machine's own, to send (empty:
// none, or too large), and the others', by the file's hash
u64 buddy_pack_hash_of(const std::vector<u8>& file);    // never 0
u64 buddy_pack_hash();                                  // of buddy_pack_file(), 0: none
const std::vector<u8>& buddy_pack_file();
int buddy_pack_known(u64 hash);                         // -1: not yet
int buddy_pack_add(u64 hash, BuddyPack&& pack);         // BUDDY_PACK_NONE when there is no more room
void buddy_pack_session(const int* packs, int players); // each player's; 0 players: no session, all Buddies in this machine's own
int buddy_pack_session_players();                       // 0: no session
int buddy_pack_of(int player);                          // -1: nobody's
// a pack from its bytes; false with err set when it is not a usable one
bool buddy_pack_read(const std::vector<u8>& bytes, BuddyPack& out, std::string& err);
