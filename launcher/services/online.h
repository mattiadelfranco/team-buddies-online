// online.h - the launcher's ONLINE page asks the matchmaking server (server/tbmatch, protocol in
// server/tbmatch_proto.h) for its listed rooms, as the game's ROOM LIST does (game/online/netplay.cpp): LIST every 2 s
// from a thread of its own while the page is open, answered with ROOMS (LIST_ALL and ROOMS_ALL, with the
// rooms this game can't join and what their hosts run, where the server knows them). Joining, creating and Quick Match are the
// game's: the launcher starts it with --code, --listed, --room or --quick.
#pragma once
#include "server/tbmatch_proto.h"
#include "shared/tbmap.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

enum OnlineState { ONL_OFF, ONL_ASKING, ONL_OK, ONL_NO_ANSWER, ONL_NO_SERVER };
struct OnlineRoom {
    std::string code; // 5 letters of tbm::CODE_ALPHABET
    int players = 0;
    tbm::Seats seats = {};    // how many it takes, and who has its map's bases; all 0: not known
    uint8_t how_far = tbm::FAR_NOT_KNOWN; // tbm::Far: how far its host is from here
    std::string country;      // and its country's two letters, when it shows it; else empty
    std::string host;         // the host's name, "" not known; reg: a registered player's
    bool reg = false;
    uint8_t device = tbm::DEVICE_NOT_KNOWN; // tbm::Device: what the host plays on
    bool can_join = true;     // the same game build and disc as this game's
    bool told = false;        // the server says what the host runs: about and same (tbm::SameFlags)
    uint8_t same = 0;
    tbm::About about = {};    // proto 0: a game too old to say
};
struct OnlineList {
    OnlineState state = ONL_OFF;
    int total = 0;                 // listed rooms this game could join (more than rooms: not all fit in one answer)
    int others = 0;                // open rooms it can't join, which are in rooms too (told; older servers: 0)
    std::vector<OnlineRoom> rooms; // the ones it can join first, then the fullest
    // players waiting in open rooms this game can't join (the server's OTHERS; older servers don't say: all 0):
    // another version (same disc), another disc image or custom levels (same version), or both differ
    int other_build = 0, other_disc = 0, other_both = 0;
};

// server: match_server of teambuddies.ini (host name or IPv4, optionally :port); build and disc: the game's own
// fingerprints (--online-ids), which the server matches. Stops a list that runs. on_change: called from the list's
// thread when the answer changes.
void online_list_start(const std::string& server, uint64_t build, uint64_t disc, void (*on_change)());
void online_list_stop();
OnlineList online_list(); // a copy, any time
void online_list_feed(const OnlineList& l); // test harness: a list as if the server sent it (no thread, no socket)

// The waiting room of a game the ONLINE page started in the background (--background --control PORT, the game's
// game/app/launcher_link.cpp): its state as the game sends it, and the launcher's commands back. Window thread only.
struct RoomView {
    bool heard = false;         // a state line came
    int stage = 0;              // the game's LobbyStage: 0 off, 1 searching, 2 connecting, 3 cards, 4 waiting,
                                // 5 starting, 6 leaving, 7 failed
    bool host = false, quick = false, can_start = false, playing = false, solo = false; // solo: the Offline Battle's room
    bool battle = false, between = false; // in a battle (the game's window up); back at BATTLE SELECT after one
    int players = 0;                       // the session's players (the waiting room's count before it)
    int pick[7] = {};                      // the host's battle so far: on, type, map, limit, toys, computer teams, buddies
    tbmap::TeamStars stars = {};           // and its teams' strength stars
    int bases = 0;                         // those of its map, 0 not known
    std::string level;                     // the custom level it is on, by name (pick's map is -1 when it is not on this PC); empty: a map of the game
    int rules[4] = {1, 0, 1, 1};           // the host's rules: radar, the rivals' health, the server as referee, orders with the mouse
    int pads = 0;                          // solo: the controllers the game sees
    int count = 0, me = 0, slots = 6, percent = 0;
    int slot[6] = {}, ping[6] = {-1, -1, -1, -1, -1, -1}; // LobbySlot: 0 empty, 1 joining, 2 in, 3 ready; ms
    std::string code, error;
    std::string name[6]; // nicknames ("" = none chosen)
    uint32_t kick[6] = {}; // the players that this host can put out of the room: their ids for "kick ID", 0 the others
    // the host: what its game advises about the referee once everyone has measured the ways (the game's referee_advice.h)
    enum Advice { ADVICE_NONE, ADVICE_ON, ADVICE_OFF };
    int advice[3] = {};    // Advice; how late the others' moves are seen without the referee, and with it: ms
    bool reg[6] = {};    // the match server knows that player as registered; else a guest
    int device[6] = {};  // tbm::Device: what that player plays on
};
// BATTLE SELECT's choices as the game sends them (TBMAPS, TBTEXT): each map's records (battle type as the records
// hold it, most players), and the words of the limits and the toys in the game's own text
struct BattleCatalog {
    bool have = false;
    std::vector<std::vector<std::pair<int, int>>> maps; // by map index: {record type, most players}
    std::vector<std::string> limits, toys;
    std::vector<int> seconds, points;           // by limit: how long, 0 no time limit; by battle type: the score POINTS stands for
    std::vector<std::vector<int>> toy_sets;     // by toys choice: the toys the crates make, each pile's from normal crates, then
                                                // from mega ones (TBTOYS)
    struct MapToys { int set = -1; std::vector<int> own; };
    std::vector<MapToys> map_toys;              // by map index: a choice of toy_sets, or a custom level's own toys
    struct Toy { int kind; std::string name; }; // kind: 0 power-up, 1 vehicle, 2 weapon, 3 buddy
    std::vector<Toy> toy_names;                 // by toy (TBNAMES)
    // What is worth knowing of a toy where one is chosen (TBFACTS). level: from 1, the least of its kind, to 5, the most, 0 not told; of a weapon
    // the damage, how often it shoots, how far; of a vehicle life, speed, the damage of its shots; of a Buddy life, speed, strength.
    // count: a weapon's shots, -1 they never end; a vehicle's seats
    enum Sign { BURNS = 1, FREEZES = 2, EXPLODES = 4, SEEKS = 8, UNSEEN = 16, HEALS = 32, OWN_LASER = 64, STAYS = 128, SHOOTS_BY_ITSELF = 256, NO_VEHICLES = 512 };
    struct Facts { int signs = 0, level[3] = {}, count = 0, better = -1; };   // better: the toy that is its super version, -1 none
    std::vector<Facts> toy_facts;               // by toy; empty: the game tells none
    struct Custom { int map; std::string name, id; };
    std::vector<Custom> custom; // the custom levels' maps (TBPACKS): index, name (UTF-8), id
    std::vector<int> armed;                     // the custom levels with weapons of their own (TBARMED): no player's set there
    // the set of the room or the session, as the game has it (TBSET): what a guest knows of the host's. Its 12 toys, or 24 with those of the 3 x 3 pads; those
    // the set names itself by kSetToy + their number; -1 the map's
    std::string set_name;
    std::vector<int> set_toys;
    std::map<int, std::string> set_names;
    std::vector<std::pair<int, int>> buddies;   // the maps that say the most buddies a team can have (TBBUDDIES): index, number
};
const int kSetToy = 2000;
const BattleCatalog& room_battles();
void room_battles_reset();                // none known
void room_battles_feed(const char* line); // a line as the game sends them, from its file battles.txt too: TBMAPS / TBTEXT / TBPACKS / TBBUDDIES / TBTOYS / TBNAMES / TBFACTS
int room_link_open();                 // a local port for the game; 0: none
std::vector<std::string> room_link_args(int port); // the game's command line for it: unseen, the port, whose child it is
bool room_link_poll(RoomView& v);     // the newest state line, if any came (true)
void room_link_send(const char* cmd); // "start", "leave", "kick ID", "emote N"
void room_link_close();
std::string room_bye();               // why the game's session ended, as it said ("": it did not)
// the room's chat as the game passes it on (TBCHAT): who (0..5), kind (0 typed, 1 quick chat), the text (shared/chat_text.h)
struct RoomChat { int player = 0, kind = 0; std::string text; };
const std::vector<RoomChat>& room_chat(); // oldest first, the last 50 (cleared when a game is started)
void room_chat_feed(int player, int kind, const char* text); // test harness: a line as if the game sent it; player -1: none any more
bool room_chat_new();                     // a line came since the last call
