// netplay.cpp - online play for 2-6 players: delay-based lockstep over UDP, peer to peer (every machine sends
// its input to every other one).
//
// The emulation is deterministic (same disc + same inputs = same RAM, see the status log's "ram"
// fingerprint), so every machine runs the whole game and only exchanges pad input. Every frame each
// one schedules its local pad state `delay` frames ahead, sends the recent ones (redundantly, so a
// lost packet costs nothing), and does not run frame N until it has every other player's input for N.
//
// Session: TeamBuddies.exe --host [port]   or   --join <address>[:port]   (optional --delay N)
//   1. client -> HELLO (protocol, build, disc fingerprint, its LAN address); the host checks it, gives it the
//      next free player number (2-6) and answers WELCOME with the settings that count for everyone (CPU speed,
//      widescreen hack, the battles' options). The client measures the ping.
//   2. lobby: the host keeps sending every client the player list with addresses (as the host sees them, and
//      each one's LAN address); the clients punch holes to each other (PUNCH both ways at once). A client
//      sends READY with its pings and which players it reaches both ways.
//   3. the host presses Start (2-6 players): START with the input delay, the number of players, the multitap
//      (3-4 players: all pads in port 1, as the game wants for 4 humans; 5-6: g_six, six.cpp) and the pairs of clients that could not
//      reach each other: their input goes through the host, which forwards it. Everyone boots at frame 0.
//   In a battle nobody waits: each step is played at once on a guess of the others' pads, and put right when they come
//   (online_battle.h, direct_fixed_point). The input delay is for the loads and the menus between battles.
//   Every 120 frames each machine adds a RAM fingerprint to its input. In a battle a player whose fingerprint differs gets the
//   battle from another one (Realign); a mismatch elsewhere, or the host leaving or going silent, ends the session for everyone,
//   and every game continues offline.
//   Every machine asks its router for a UDP port forward for its own port (UPnP, PCP or NAT-PMP, port_forward.cpp)
//   in the background, and renews it while it lasts.
// Matchmaking: --quick (Quick Match), --room [port] (host with a room code), --listed [port] (one the room list
// shows), --code CODE (join one) first ask the
// server in match_server (server/tbmatch, protocol in server/tbmatch_proto.h; --server overrides it) for a room. Its
// member 0 then hosts as above and the others join it; the server passes on the packets of players who cannot
// reach each other directly (see "matchmaking server" below).
// The waiting room: steps 1 and 2 run on a thread of their own while the game keeps running (it shows s_lobby, see
// waiting_screen.cpp); that thread owns the socket until it ends. When the host starts,
// every machine restarts the emulated console in place (soft reset, main.cpp) and netplay_machine_reset() puts the
// session's settings and first inputs in, so every game begins at power-on. Leaving restarts it the same
// way with this machine's own settings.
// Windows: Winsock; elsewhere POSIX sockets. The F9 dialog and message boxes:
// netplay_ui.cpp (Windows), netplay_ui_sdl.cpp (the SDL build).
// Test harness: TB_NET_ROLLBACK=0 (the battles wait for the others' pads), TB_NET_START=n (host starts once n players are ready; hidden runs: 2), TB_NET_BLOCK=2-3[,2-4] (those clients
// never reach each other directly: relayed), TB_NET_LOSS=percent, TB_NET_DESYNC=frame (after_test_desync), TB_NET_RELAY=1 (matchmaking:
// this client reaches the host only through the server's relay).
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int SOCKET;
const SOCKET INVALID_SOCKET = -1;
#define closesocket close
#endif
#include <array>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <filesystem>
#include <cstddef>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <deque>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include "game/data/battle_maps.h"
#include "game/data/custom_levels.h"
#include "game/data/made_maps.h"
#include "game/console/psx.h"
#include "game/battle/camera/wide_picture.h"
#include "game/battle/maths/random_numbers.h"
#include "game/data/disc_files.h"
#include "shared/tbmap.h"
#include "game/battle/weapons/weapon_set.h"
#include "game/battle/buddies/buddy_rules.h"
#include "buddy_share.h"
#include "game/data/the_disc.h"
#include "game/recompiled/region.h"
#include "game/battle/teams/teams.h"
#include "game/hud/hud_hd.h"
#include "game/platform/platform_common.h"
#include "shared/files.h"
#include "match_pieces.h"
#include "match_vote.h"
#include "game/battle/match/loading_progress.h"
#include "game/battle/match/match_turn.h"
#include "game/battle/match/battle_start.h"
#include "shared/battle_places.h"
#include "chat.h"
#include "online_battle.h"
#include "referee_advice.h"
#include "pack_bytes.h"
#include "snapshot.h"
#include "game/menus/waiting_screen.h"
#include "server/tbmatch_proto.h"

extern u64 g_dbg_frames;           // next_frame.cpp
void np_message(const char* text, bool warning); // a message box (any thread)
std::string port_forward(int port, bool add, const std::string& local_ip, int* renew_s, int owner,
                         const std::function<bool()>& wanted); // port_forward.cpp

namespace {

const u32 MAGIC = 0x504E4254; // "TBNP"
// 16: the match server as input referee (ref_sync)
// 17: Battle Hill's map variant redrawn, and with 3 or 4 players too (six.cpp: variant)
// 18: computer teams online: the host's SQUARE in TEAM SELECT, and a player who left (online_menu.cpp: Flow::cpu)
// 19: European disc: a session's games skip the language screen with English (rt_language; region_pal.inc: LNG), and
//     every battle, toy and option is open there too (online_menu.cpp: flow_open's words on that build)
// 20: the battle picked in the launcher comes with START (Start.battle) and BATTLE SELECT and TEAM SELECT go by
//     themselves (online_menu.cpp: the flow with netplay_battle)
// 21: every player's nickname: HELLO brings it to the host, LOBBY to everyone (the player list, netplay_players)
// 22: the host's rules for the match come with START (Start.rules: the radar, the others' health and buddies in the
//     player list; netplay_rules)
// 23: the disc's levels and the custom levels (.tbmap) are in the disc check (the online fingerprint), and the host
//     sends its custom level to the players that lack it (Lobby.pack, Ready.pack, P_PACKNEED / P_PACK)
// 24: the drive reads plain data sectors 8 times as fast, so loads end on other frames (cdrom.cpp)
// 25: the waiting room's Lobby carries the host's battle so far (Lobby.battle), for the other players' launchers
// 26: typed chat (P_CHAT) in the waiting room and the session, passed on by the host like the quick chat
// 27: no START reaches the game in a battle: its pause stopped everyone (online_pause.cpp)
// 28: a custom level's own crate zone settings ("zones", cdrom.cpp zones_levels) change when and how many crates fall
// 29: a pick in the build boxes travels in a player's input as all four directions and a command (build_hud.cpp)
// 30: the main menu without MULTI and ONLINE: its code and its boxes differ in every machine's memory (online_menu.cpp)
// 31: a custom level's own timed power-ups ("powerups", cdrom.cpp levels_with_powerups) change what drops and when;
//     its "starts": "fixed" keeps the teams' bases in order instead of drawing them (six.cpp: bases_online);
//     a placed tank of a custom level can be the one the battle's toys build (placed_tank.cpp)
// 32: the mouse's aim travels in a player's right stick and turns the buddy and what he shoots at (battle_mouse.cpp);
//     a custom level's own crate zones drop as often as they are set to (crate_zones.cpp);
//     a battle has as many teams as its map has bases, and none is added: a custom level's records say its own
//     (cdrom.cpp maps_table), one made from a map for two teams has first units for its teams 3 and 4, Battle Hill stays
//     for two (six.cpp). Computer teams make up to six teams with any number of players (six_online_teams), and the
//     launcher's battle says how many (Lobby.battle, Start.battle; between battles the buttons of the host's frame);
//     Lobby.slots: the room's size;
//     a custom level's own toys in its hidden crates ("hidden", hidden_toys.cpp) and any vehicle placed on it (placed_tank.cpp);
//     the launcher's battle can ask for the map's own toys (BattleSetup.toys = TOYS_MAP), and any other choice replaces a
//     custom level's own (cdrom.cpp map_toys);
//     a custom level's placed turrets beside team 1's base are team 1's, and one can name its base
//     (recomp/region_*.inc: ENG 800A6354); those that fire by themselves spare the allies (GAME 800FC968);
//     HELLO and REJECT end with what the machine runs (tbm::About), for the words of a refusal
// 33: a custom level with toys of its own keeps the map's own two when a rule of its battle drops a crate with one (hidden_toys.cpp)
//     a turret built from crates comes packed in a crate and fights for who opens it (turret_kit.cpp);
//     a custom level's pads can be 3 x 3 crates, with toys of their own for the bigger piles (big_pad.cpp)
// 34: a custom level's map can be another size than 64 x 64 tiles, up to 120 x 120 (map_size.cpp, recomp/map_size.inc)
// 35: a custom level with many things has room for them all: past 290 models, or 480 things that others may watch, the game wrote
//     over its own memory (model_places.cpp); a map's vehicles past the 18th are left out, not set up at address 0;
//     an empty car on skis has no turning sound any more (recomp/region_pal.inc: GAME 800F4B8C): the sounds that play are
//     in every machine's memory
// 36: a battle can have up to 5 or 6 buddies a team (six.cpp: g_team_max): the launcher's battle says so (BattleSetup.buddies, in
//     Lobby.battle and Start.battle; between battles the right stick of the host's frame), else a custom level's "buddies";
//     a click on a buddy's pod steers him: its command in a player's input, which every machine carries out (buddy_pick.cpp)
// 37: the computer's buddies find their way round what they are stuck at (ai_detour.cpp, recomp/region_pal.inc): other walks
// 37: with up to 5 or 6 buddies a team the computers go on building past the fourth (six_routines.h: team_known): other decisions
// 38: the language of a story's save no longer replaces the session's English (recomp/region_pal.inc: SYS 8003C4C8), which it
//     did for a host who had played the story in Italian or Spanish
// 39: no team has strength stars (online_menu.cpp: NO_STARS): with five each, all damage to buddies was divided by six
// 40: the host gives the teams strength stars in the launcher (BattleSetup.stars, in Lobby, Start and, between battles, in a
//     frame of the host's input), and teams 5 and 6 have theirs (six_routines.h: team_stars)
// 41: a custom level may bring its own weapon set (weapons.json, weapon_set.cpp): other numbers for weapons and shots,
//     another weapon's sounds, a sound that lasts, shots that are thrown, another shot's effects
// 42: the host's weapon set is the session's on every machine (Lobby / Ready / Start .wset, sent as the custom level is)
// 43: a weapon set changes toys too (the weapon a toy is, its picture, its name) and the folder a weapon looks like
// 44: a weapon set gives a weapon's HD drawing its colours and a drawing of its own ("hd_colors", "hd_models"), and is
//     played with the HD graphics alone: no START while a player has them off (Ready.no_hd, Lobby.custom and .no_hd)
// 45: a custom level has more places for animals, figures, links and minds (battle_lists.cpp), and leaves out an animal
//     that finds none; a group of more than six placed units keeps its list whole; the figures move with more than 16
//     buddies too
// 46: the host picks the limits of the battle in the launcher (BattleSetup.more, in Lobby, Start and, between battles, in the
//     frame of the host's input): with the extended ones the lists of 45 are the long ones on every map
// 47: a weapon set has new weapons, shots and toys of its own, kept at places of the game's tables no battle uses,
//     and a level's crates give them
// 48: a custom level's battle holds up to 32 kinds of vehicles and 64 toys, where it left out what was past 8 and 18
//     (battle_toys.cpp)
// 49: with a match server that keeps seats (tbmatch_proto.h: REF_KEEP) a player whose connection fails for less than two
//     minutes is not out: every machine waits that long for the server, and plays on while a seat is only empty
// 50: with the extended limits the map has room for 200 crates instead of 45, and the CPU is faster while the battle runs
// 51: the players' Buddy packs go round in the waiting room (Ready .look, .look_bytes and .looks, Lobby .look and .look_bytes): each
//     player's team shows in that player's looks. They change nothing that is computed: START waits for them LOOK_WAIT at most
// 52: a shot of a weapon set is drawn as another shot's model ("model_like"), and the battle loads the folder of a
//     weapon of the game's that has it; a set's weapons.json is up to 1 MB, a drawing of it 192 KB
// 53: with the extended limits a battle has room for 64 vehicles, 128 guns on them, 256 shots, 192 things on the ground, 512
//     effects and 200 small ones (battle_lists.cpp)
// 54: a weapon set gives a weapon a model with a picture on it ("hd_textured"), which a machine before that refuses
// 55: a toy of a weapon set can have a picture of its own ("icon_png"): a set with one is refused by the builds before
// 56: with the extended limits the CPU is twice as fast as it was while the battle runs (sched.cpp)
// 57: a weapon set has power-ups made of effects, and toys that give them ("powerups", powerup_set.cpp)
// 58: several weapon sets on at once become one (weapon_set_init), and the new weapons of a set that is not a level's come
//     from the battle's piles of two crates and of four in a square (weapon_set_battle_toys)
// 59: animations of the host's Buddy pack that count in the rules are everybody's (buddy_rules.h; Lobby .moves and .moves_bytes,
//     Ready .moves, Start .moves): START waits until every player has them
// 60: a weapon set has new vehicles (vehicle_set.cpp) and toys that are vehicles, which an older version left out
// 61: a new vehicle of a weapon set has colours, models and an engine's sound of its own, which the builds before refuse
// 62: a player who is out of step gets the match from another one (REF_SYNC, a snapshot of it), which one before this
//     neither sends nor takes
// 63: what a body touches is listed up to 32 things (TOUCHES_MOST), which a pile of crates went past, into the caller's memory
// 64: more than four teams can win (with six level at the end of a Death Match the match never ended), and a level can have more
//     than four start actions (recomp/mode_limits.inc)
// 65: a player whose game was closed comes back (--rejoin): the match from another player says which battle it is of
// 66: a weapon set's shots have "seek_slowdown" and "seek_turn", names an older version refuses the set for
// 67: a zone keeps more than 12 units it counted, and a place can lie in more than two zones (recomp/mode_limits.inc)
// 68: on a map bigger than 64 x 64 a shot takes how far its target is right along x too (recomp/map_size.inc)
// 69: the match a player gets again holds the Buddy each player asked to go on to (buddy_pick_snap)
// 70: the same as 68 where a computer asks whether it could hit its enemy, a ride its target, a line what it meets first
// 71: lists of a level's rules, sensors and endings can be longer than the game has room for (tbmap.h, split_script)
// 72: on a map bigger than 64 x 64 a computer finds a place for the turrets it builds (turret_kit.cpp)
// 73: a level's rules can send units in every type of battle, of any type and number (sent_units.cpp)
// 74: a level's rules can give points to any team and wait for a team's points (rule_operations.cpp)
// 75: the same as 68 where a computer walks to a friend, or asks whether it looks at a place, along z (recomp/map_size.inc)
// 76: the place a computer walks to along the end of the ground has a height, 0 (recomp/region_pal.inc)
// 77: the same as 68 where a computer drives or turns a vehicle, along z (recomp/map_size.inc)
// 78: what flies out of a weapon runs through the port's own code (ours.cpp, OURS_FOR_ALL), which leaves nothing on the game's stack
// 79: the blocks of the map in view are kept in one place for every size of map; on one bigger than 64 x 64 the random pick
// among them goes in the game's own order, and a place off the map is in view when the game says so (view_blocks.cpp)
// 80: how a unit on foot moves, the weapon in its hands and the crates run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 81: the host's set can say what the crates build ("crates" of weapons.json, TOYS_SET; weapon_set.cpp)
// 82: on a map of another size than 64 x 64 a thing far beyond the north edge is in no sector (recomp/map_size.inc)
// 83: and what the piles of the pads of 3 x 3 squares build: "crates" has 6 pairs or 12 (weapon_set.cpp)
// 84: a team's members, its score and the end of a battle run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 85: a battle the launcher picked without a time limit has none, and keeps the toys of the host's set (online_menu.cpp)
// 86: on a map of another size the springs between a vehicle's wheels take the difference of two speeds as the game does
// (recomp/map_size.inc held it within 16 bits, as if it were one of two places, along y and z only)
// 87: the same as 68 where a computer asks whether its plane points at its enemy, along z (recomp/map_size.inc)
// 88: the lists of the battle, who watches whom and the table of toys run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 89: a computer's buddy that asks for a square of a pad below the first gets the one the game gives it (crates_read.cpp)
// 90: a battle is loaded, made ready and carried on step by step by the port's own code too (ours.cpp, OURS_FOR_ALL)
// 91: the splinters of a thing of the scenery without a picture have its model's colour, not the screen's (scenery_colours.cpp)
// 92: the computer's Buddies think and act through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 93: what a view takes in, its camera and its player's pad run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 94: a level's areas and zones, its timed power-ups and the rules of its type of battle run through the port's own code too
// (ours.cpp, OURS_FOR_ALL)
// 95: the puffs, flashes, sparks and steam run through the port's own code too (ours.cpp, OURS_FOR_ALL): they draw from
// the battle's chance
// 96: bodies, what touches what and the sectors of the map run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 97: vehicles and turrets run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 98: a computer's buddy breaks the right pile on a pad of 3 x 3 squares again (ai_build.cpp)
// 99: the types of vehicles, weapons and shots of a battle are made by the port's own code (rec.h, OURS_FOR_ALL)
// 100: how long a sound lasts and when the music after the end comes are counted in steps of the battle (ours.cpp, OURS_TURN),
// and every routine finds its place on the stack empty (recomp.cpp)
// 101: the records of the teams are in memory of the port's own, in another shape (team_table.h): the memory the peers compare
// 102: what lies on the ground to be taken runs through the port's own code too (battle_items.cpp)
// 103: houses, trees, the bases and the marks round a thing run through the port's own code too (ours.cpp, OURS_FOR_ALL)
// 104: START says whether the battles wait for the others' pads (StartRef), and so does a match that is given again
// 105: the settings and the script of a battle's map are read by the port's own code too (level_layout.cpp, mode_load.cpp)
// 106: how things move, are hurt, warm up and go through tunnels runs through the port's own code too (rec.h,
// OURS_FOR_ALL): it draws from the battle's chance
// 107: all the units of the teams are in one row of places, with room for twelve teams of twelve, and a team is no longer cut to its share of them
// 108: a battle has a place for every group of units a level is let through with (team_table.h: a level with more than four
// broke what comes after the teams), and a team the menus did not set up calls without shuffling the battle's clock;
// and a level's unit that waits to come back is no longer forgotten at the next step (unit_places.h)
// 109: the models, the moves of the units and the animations of the ground are read by the port's own code too (rec.h, OURS_MODELS)
// 110: Buddies of special types, the ghost and the animals run through the port's own code too (rec.h, OURS_FOR_ALL)
// 111: at the end of a battle a house between a buddy and its camera is taken away when it stands in the way they see
//     each other, as in the game, and no more by how high the house itself stands (physics_line.cpp)
// 112: a Buddy that is taken to another tunnel by its power-up loses the effects of a set's own power-up too (bodies_tunnels.cpp)
// 113: a new unit of a type is made by the port's own code too (species_new.cpp)
// 114: the models, the figures and the bones of a battle run through the port's own code too (lists_models.cpp, lists_figures.cpp)
// 115: the ground's rules run through the port's own code too (rec.h, OURS_GROUND), and so do the loop that plays a battle until
//     it is left, its pause and its end (match_turn.cpp)
// 116: online battles no longer wait for the others' pads, and the fingerprint two players compare is over all the memory the battle
//     took (machine_memory.h); a team can have up to twelve Buddies, which brings the extended limits
// 117: what a shot answers when it is asked what it is runs through the port's own code too (shots_life.cpp)
// 118: a session's battles begin without the game's menus (session_battle.cpp), each at another frame than before
// 119: the fingerprint of a battle leaves out whether a part of a model was last drawn seen through, which each picture settles anew
//     (machine_memory.cpp); what a level's rules send into a battle is ready for it, a hangar works in every level, and the ROCKET,
//     black crates, points and units taken away no longer go wrong
// 120: the teams' counts, stacking pads and first units and the level's groups are in tables of the port's own, with room for twelve teams
// 121: the disc's files are the player's own copies of them, there at once, and a custom level's are files too (disc_files.cpp): a load
//     takes fewer frames, and the game's index of the disc no longer changes; a battle reads the look of every vehicle it has a type of,
//     so what a level with vehicles of its rules or an hangar loads and places changes (battle_models.cpp)
// 122: a battle can have up to twelve teams, and its messages carry the stars of each; more than 36 Buddies in all bring the extended
//     limits; a unit that is near to every point of its round begins it with the first, and an aim that goes ahead is as long as a
//     direction: the game had set no number there and took whatever a register held (unit_route.cpp, unit_aim.cpp)
// 123: the units have fewer colour tables, each where one is free: they and the pictures loaded after them have other numbers;
//     the memory for what is loaded is given by the port (battle_storage.cpp), which keeps its lists of blocks elsewhere and not
//     the names and flags that nothing read
// 124: in Bomb Ball a base from the fifth team on has its team's colour, and a group of units of a level goes to its own goal: both
//     were read past the four teams of the game (scenery_load.cpp, ai_place.cpp)
// 125: the zones of a level's rules are looked for on the whole of a map larger than 64x64, and know all the types they list
// 126: a shot of a weapon set behaves, and leaves what it leaves behind, as the game's shot it stands for, wherever the game picks by the
//     shot's number (weapon_set_shot_known_as); a session with a match server runs at the game's own 49.75 frames a second, not at
//     59.94: START says how long a frame lasts
// 127: a session waits for its next battle, and a battle for the screen, with the port's own wait (pictures.cpp), which leaves the
//     library's count of vblanks alone; the way to the first battle has no logos, no films and no menus, so a session's frames begin
//     earlier and its first battle has one random number less behind it; the disc's table of battles is no longer read (battle_list.cpp
//     has it), nor its picture for a loading battle, and the game's bar is not drawn over that: a load takes fewer frames
// 128: the teams from the ninth on have colours of their own (shared/team_colours.h), and what their palettes need of the memory;
//     the frame round a pad's next crate has its team's own colour
// 129: the port's routines call the game's in one way (game_call.h), which leaves other bytes under the stack pointer
// 130: a battle's sounds and music are files of ours, played by the port (game/audio/): the sound chip and the CD are asked for
//     nothing, the list of loaded sounds says which file each is and how long it lasts, and an engine's pitch is kept with its sound;
//     which frames are a load's is said by the load itself (loading_progress.h), no more by how long ago a file was read; the HUD's
//     panels in a view's record no longer move, and the game's packets for the HUD are not built; battles are always in the HD look:
//     Ready and Lobby no longer say who has it off, nor that the battle has custom weapons
// 131: a battle that a rule of the level ends on points is left after a draw too; the computer's Buddies call the lists directly:
//     what is left under the stack differs
// 132: the crates' and items' routines are functions, and the computer's Buddies walk and drive without the game's stack: some words
//     under the stack pointer, which the memory's hash covers, are others
// 133: the units', the shots', the weapons' and the vehicles' routines call one another directly, which leaves other bytes under the
//     stack pointer, and a battle no longer sets words of the console's sound and CD libraries as it loads
// 134: collisions and bodies call each other directly: what is left under the stack differs
// 135: the numbers of the computer's Buddies, the crates, the round of a battle and the models' files come from files made from the
//     disc (game data 3)
// 136: the game's own drawing of a view does not run (view_drawing.cpp): its packets, and what only they need, are not in the memory;
//     the ground, the levels and the scenery call each other directly: what is left under the stack differs
// 137: the teams that win a battle are no longer noted in the memory the games compare, from the fifth on (team_end.cpp); the
//     splinters of a shaking house without a shape begin at the height that the game has; the numbers of the walker, the boss, the
//     aeroplane and the mission's turret come from a file made from the disc (game data 4); the effects' routines are functions,
//     called directly by crates and items: some words under the stack pointer are others
// 138: a battle's pads are read by the port as the players hold them at that moment (battle_pads.h), one or two pictures sooner
//     than the game's drivers had them
// 139: the port starts the battles itself: a session's first frames are fewer, and the memory outside a battle is not what the disc's
//     main program left
// 140: a battle's sounds no longer call the console's sound libraries: what is left under the stack differs; the numbers of the
//     sounds, the boss's weapon, new and bursting units and the things of a map come from files made from the disc (game data 5)
// 141: the share of life of a thing without one is what the console answers, where the game stopped (bodies_life.cpp); the models
//     and the cameras call their matrices directly: the dead part of the stack is not what it was
// 142: weapons, shots and vehicles call the other parts directly: other leftovers stay in the dead part of the stack; every vehicle's
//     record has room for the boss's, so what the memory has after the vehicles lies further on
// 143: the rules of a battle call the other parts, the teams and the effects directly, which leaves other bytes under the stack
// 144: the units' routines take their room on the stack in one way and call one another directly, which leaves other bytes under
//     the stack pointer
// 145: the views no longer keep the console's panels, and the unit and the sensor they show count in the fingerprint; a battle no
//     longer asks whether it is a mission of the story, and the files made from the disc are fewer (game data 6); the AI's goals, the
//     shots, the weapons and the vehicles find what they do through types of ours; the two pictures of a battle are laid out by the
//     port, and the loading is 3 or 4 vblanks shorter
// 146: the game's own pause and what it kept in the memory are gone
// 147: every part of a model has the number of its picture in the memory
// 148: how the ground takes a unit and what a question mark can be come from a file made from the disc (game data 7); the teams
//     call the units' routines directly (team_start.cpp, team_views.cpp)
// 149: the last two records of a level's script are read by our functions
// 150: units and animals of our own types leave other values below the stack, and a level's impossible units are not placed
//     a packed turret that two piles give has another number in its crate's flags
// 151: a sound past the end of a full list of loaded sounds is not played: it took a place of the list
//     a battle's load no longer notes where the console's pictures are (battle_load.cpp)
//     on a level whose third recipe gives no Buddy the teams begin with plain Buddies
// 152: the camera makes no marks for the console where the ground is in its way (view_ground.cpp)
// 153: a part of the screen no longer keeps the addresses of the game's routines that move and draw it
// 154: the first stop of a unit's round is our own function
//     scenery, rules and minds as types of ours
// 155: a battle's records have the port's numbers of a picture and its colours, not the console's page and palette
//     the minds call the other parts by their functions, which leaves other remains on the console's stack
//     the battles' options go in the WELCOME and no memory card is sent
// 156: a weapon whose look is not on the disc (folder 0) no longer breaks the battle's memory
//     the orders of the bases, the courses of puffs and flashes and the light of a map come from files made from the disc (game data 8)
// 157: the crates and effects leave other values below the stack: they call the ground, the bodies and the teams by their functions
//     the WELCOME no longer says the speed of the console's processor, and the computer's teams are no longer kept at four by it
// 158: how the game's maps are laid out comes from our texts, and the data's fingerprint has them in it
//     the snapshot no longer has the sound chip, the CD drive and the film decoder, which the battles did not use
// 159: the endings of a battle have a place for each of the twelve teams
//     the texts and their row of addresses are no longer in the battle's memory, so what is loaded after them stands elsewhere
//     a frame is the port's own: a session's snapshot no longer has the console's clock, pads' driver and kernel
// 160: the rules of the battles and when crates fall come from our texts, which count in the data's fingerprint
//     the console's rooms for drawing commands are no longer taken from a battle's memory, and a snapshot has no picture memory
// 161: of the disc's models and pictures a battle has the measures alone (game data 11), so what is loaded after them lies further
//     back; the splinters of what breaks have colours of the port's
// 162: the battles' two programs are no longer recompiled: every routine of theirs is a function of the port's
//     the numbers of weapons, vehicles and units come from values/, and count in the data's fingerprint
// 163: the effects are our own sounds (sounds/), of which some last longer or shorter; they count in the data's fingerprint
// 164: the fingerprint of a battle is over all of its memory, with no place of the console's left out, and a snapshot has no register of its processor
//     where a place is seen is worked out with a plain division, and a snapshot holds no register of the geometry unit
// 165: the pictures of the disc's menus and story are no longer among the game's files, whose fingerprint the players compare
//     a square of the ground has its picture's place among the map's own, no longer among the disc's (game data 14)
// 166: nothing of the disc's code is recompiled any more: two games are the same build when they have the same PROTO
// 167: the data has none of the disc's effects and banks of sounds (game data 15), so it has another fingerprint
//     units, weapons and walking vehicles move by texts of ours: no poses in the battle's memory, and a move that goes past its last pose stays in it
// 168: the measures of the models and pictures, which bodies, hands and muzzles go by, come from models/ (game data 16)
//     the disc's letters are no longer in the battle's memory, so what is loaded after them stands elsewhere (game data 17)
// 169: the third weapon of a vehicle is in its record, which is four bytes longer, and a full battle refuses other vehicles than before
// 170: nothing that the rules read comes from the disc any more (game data 18): the fingerprint is of our texts and sounds alone, whatever disc
//     the player has. How the computer decides, who begins where, the maps' settings and the memory a battle begins with are of values/
//     what the Buddies say no longer depends on the disc: how long and how often is a number of ours (values/voices.txt), any of them may
//     be said in every battle, and which recording is heard, if any, is each machine's own; no sound is left out for want of room
//     a crate pad has rows of colours of our own
// 171: a turret that shoots by itself never shoots through its own team's base
// 172: at a battle's end a unit nobody sees, on its way through a tunnel, comes out of it before it goes on along its path: a game of before stayed there for ever when a pad was throwing a Superbuddy
// 173: the computer's teams, and a player's team that builds by itself, choose what to build by how full the team is and how many of it are unarmed; a player's Buddy that is hit near its leader fights; Superbuddies leave weapons where they lie
// 174: every battle has the larger limits; the battle's bytes lose the choice, and its lists lie elsewhere
// 175: only games of the same version play together, betas too: the version is in the fingerprint of the game that the server and the
//      host compare, so that no release has to raise this number for it
//     the host's Lobby says the bases of the map it picked; no match starts with more players than those, and a Bomb Ball map always has
//     all its teams; between battles it says what it picks
// 176: the three layouts of the pad's buttons are gone, and with them their place in the match's options: everybody has the first
//     a sound that repeats ends when its weapon no longer shoots, and a sound's loudness is before the player's setting
//     a line of the room's chat has a number, so that it can be sent more than once, and accented letters
// 177: every view is taken to see as much as from the farthest a player may choose to see the battle from: the effects that are made
//      are those in there, and each takes numbers by chance. What a player chose is that PC's alone, and is not sent
// 178: the host says whether orders can be given with the pointer (Start.rules, MatchRules.orders): such an order is a frame of its
//     player's pad that every machine takes off it, or drops; a driver goes to the crate it is told to fetch (values/minds.txt)
// 179: the Buddies that a set's crates give have their own life, speed and strength (battle_load.cpp): only those of the battle's own
//     crates had them
//     a set without new toys can give the pistol, the longbow, the paint gun and the snowball: it was refused whole (weapon_set.cpp)
// 180: one red crate of a set can build anything, not only a weapon: Buddies that begin with its weapon then have the one of the
//     battle without the set (weapon_set_first_weapon)
//     crates that give a Buddy no team can have, the Frozen Scientist, give a plain one (species_new.cpp): the battle stopped
// 181: a player says how far the match server is from it (Ready.rtt_server), for the host's advice on the referee
//     the battles do not wait for the others' pads without the match server's referee either (Start.how, direct_fixed_point); an
//     input packet begins at what the others lack of it (InputPkt.have). A player whose battle differs gets another one's (Realign)
//     a new weapon, land mines, 600 more places in the list of the shots, and the computer's ways of using them
const u16 PROTO = 181; // 4: the frames of a load take no input (netplay_sync);
                      // 5: views 3 and 4 take no time (online_view.cpp);
                      // 6: up to six players (six.cpp); 7: the teams' bases drawn for every battle (six.cpp: bases_online)
                      // 8: 5 or 6 players: more land on Chocks Wahay! (six.cpp: six_more_land)
                      // 9: 5 or 6 players: the emulated CPU gets more time per vblank
                      // 10: 5 or 6 players: Death Match maps 1-6 as their map variants (six.cpp: variant)
                      // 11: the host's analog_stick for every player (Welcome: analog; sio.cpp)
                      // 12: 3 or 4 players: Battle Hill's Death Match, with bases for teams 3 and 4 (six.cpp: s_hill)
                      // 13: Four Fords' tunnels (level_gen.cpp: tunnels, PLD block 10 of the generated level)
                      // 14: Four Fords' new layout (fourfords.inc: a whole map, level_gen.cpp: read_design "map:")
                      // 15: a 48th map, Death Match with 2-6 players (cdrom.cpp: map48.inc, BATTLE SELECT file 47;
                      //     six.cpp MAPS: its bases 5 and 6)
                      // 22 (21 is the launcher's waiting room): main RAM 16 MB, the heap above 2 MB (rec.h, bios.cpp);
                      //     custom levels (cdrom.cpp: maps/*.tbmap); the disc's levels in its fingerprint (disc_id);
                      //     the host's custom level goes to every player before the start (Lobby / Ready / Start .pack,
                      //     P_PACKNEED, P_PACK), the session sees that one alone (cd_session_pack)
                      // 23: the game's loads read 8 times as fast (cdrom.cpp: FAST_READ): their frames are fewer
const int DEFAULT_PORT = 7845;
const int MAX_PLAYERS = 6;   // 5 and 6: g_six, a second multitap in port 2 (six.cpp, battle_pads.cpp)
const int CHUNK = 1024;       // bytes of a file (a level, a weapon set, a Buddy pack) that go in one packet
const int RING = 4096;          // input history per player (frames): half of it is of what was played, 41 s (realign_put_in)
const int HASH_EVERY = 120;     // frames between RAM fingerprints
const u32 PEER_TIMEOUT = 10000;
const u32 DROP_STALL = 60000;   // a player is out: how long the others may take to agree on its last frame
const int MAX_DELAY = 15;
const int LOAD_REACH = 2 * MAX_DELAY;   // frames a machine may be ahead of another player in a load, its input delay with them
// The inputs a packet can carry: more than a player can ever lack of another's. In a battle by steps each may be
// ROLLBACK_MOST_STEPS past what it knows of the others, so two can be twice that apart, and the input delay on top
const int IN_MAX = 96;
const u32 DIRECT_WAIT = 3000;   // after Start: how long the host waits for clients to reach each other
const u32 DEAF_WAIT = 500;      // the host: how long it gathers the players' word on whom they do not hear (deaf_decide;
                                // up to twice that on a tie; a session through the server does not wait: nobody is out)
const u32 RELAY_AFTER = 2500;   // matchmaking: how long a player tries the host directly before also trying the relay
const u32 FIND_WAIT = 8000;     // matchmaking: how long the server may take to put this machine in a room
const u32 LOOK_ASK_EVERY = 100; // ms between the host's requests for the chunks of a player's Buddy pack
const u32 LOOK_WAIT = 15000;    // the host pressed Start: how long the players' Buddy packs may still take to go round
const u32 CHOICE_AGAIN = 500;   // ms: the host's choice between two battles goes out again, as a packet may be lost
const u16 NO_RTT = 0xFFFF;

enum : u8 { P_HELLO = 1, P_WELCOME, P_REJECT, P_READY, P_START, P_INPUT, P_BYE, P_LOBBY, P_PUNCH,
            P_EMOTE, P_PING, P_PACKNEED, P_PACK, P_CHAT, P_CHOICE, P_REALIGN, P_REALIGN_DONE, P_PIECE, P_MISSING };

#pragma pack(push, 1)
struct NetInput { u16 buttons; u8 lx, ly, rx, ry; };
struct NetAddr { u32 ip; u16 port; };   // network byte order
struct Hdr { u32 magic; u8 type; };
// name: the player's nickname (settings_nickname, zero-filled; empty = none chosen)
const int NAME_BYTES = NICKNAME_MAX + 1;
// about (both): what that machine runs, to say what does not match; an older game's is zero-filled (proto 0)
struct Hello { Hdr h; u16 proto; u64 build, disc; u32 t; u32 id; NetAddr lan; char name[NAME_BYTES]; tbm::About about; };
struct Welcome { Hdr h; u16 proto; u8 widescreen; u32 t_echo; u8 slot; u8 analog; BattleOptions battle; };
// same: tbm::SameFlags, with about when the game or the disc differs (else about is 0)
struct Reject { Hdr h; char reason[120]; u8 same; tbm::About about; };
// rtt_server: this client's round trip to the match server in ms, NO_RTT = not known
// delay: the client's --delay (0 = automatic); direct: bit j = player j answered its punches;
// rtt: best round trips in ms to the host and to each player (NO_RTT = none). rev in all three: the room's revision
// (up by one whenever a player comes, goes or moves up): the host counts a READY, and a client takes START, only
// for the room as it is now
// pack: the host's custom level (Lobby) that this client has, 0 none
// wset: the host's weapon set (Lobby) that this client has, 0 none
// moves: the host's animations that count in the rules (Lobby) that this client has, 0 none
struct Ready { Hdr h; u8 delay, direct; u16 rtt_host; u16 rtt[MAX_PLAYERS]; u16 rev; u64 pack; u64 wset;
             u64 look; u32 look_bytes; u64 looks; u64 moves; u16 rtt_server; }; // look: this player's Buddy pack (buddy_share.h), 0 none; looks: looks_hash() of the Lobby's that it is done with
struct LobbyEntry { u32 id; NetAddr pub, lan; };
// p[0] is the host; name[k]: player k's nickname, as in its HELLO
// pack: the custom level the host starts with (its .tbmap's hash, cdrom.cpp), 0 none; pack_bytes: its file's size
// a BattleSetup: on, type, map, limit, toys, computer teams, buddies, then each team's stars
constexpr size_t STARS_IN_BYTES = 7;
using BattleBytes = std::array<u8, STARS_IN_BYTES + tbmap::MOST_TEAMS>;
// what the host has picked so far (RoomChoice), for the others' launchers. bases: those of the battle's map, 0 none picked;
// rules: radar | stats << 2 | referee << 3 | orders << 4 (rules_as_byte); pack: the custom level the battle is on, 0 none, and its name (UTF-8, zero-filled)
struct HostChoice { BattleBytes battle; u8 bases, rules; u64 pack; char level[64]; };
struct Lobby { Hdr h; u8 you, count; LobbyEntry p[MAX_PLAYERS]; u16 rev; char name[MAX_PLAYERS][NAME_BYTES]; u64 pack; u32 pack_bytes;
             HostChoice choice; u8 slots;
             u64 wset; u32 wset_bytes;      // wset: the host's weapon set (its numbers' hash, weapon_set.cpp), 0 none
             u64 look[MAX_PLAYERS]; u32 look_bytes[MAX_PLAYERS];     // the players' Buddy packs that the host has by now: hash (0 none) and size
             u64 moves; u32 moves_bytes; };                          // the host's animations that count in the rules (buddy_rules_file), 0 none
// a client asks for the chunks of the host's custom level, or of its weapon set, it lacks: first, and bit i = chunk first + i
struct PackNeed { Hdr h; u64 pack; u32 first; u8 bits[32]; };
struct PackChunk { Hdr h; u64 pack; u32 index; u16 len; u8 data[CHUNK]; };
// relay[a]: bit b = players a and b reach each other only through the host
// how: StartHow, bits. With the referee the match server decides the inputs (ref_sync) and the delay is not used; ref_frame_us: how
// long each of its frames lasts. By steps: the battles do not wait for the others' pads (online_battle.h)
// battle: the battle the host picked in the launcher (BattleSetup)
// rules: the host's MatchRules, without the referee (rules_as_byte)
// pack: the custom level the battle is on (every machine has it by then), 0 none
enum StartHow : u8 { START_REFEREE = 1, START_BY_STEPS = 2 };
struct Start { Hdr h; u8 delay, players, multitap, you; u8 relay[MAX_PLAYERS]; u16 rev; u8 how; u32 ref_frame_us; BattleBytes battle; u8 rules; u64 pack; u64 wset; u64 moves; };   // wset, moves: the weapon set and the animations the session is played with, 0 none
// t: sender's clock (0 in an answer), t_echo: the t this answers; heard: the sender gets the receiver's punches
struct Punch { Hdr h; u32 id; u8 slot, heard; u32 t, t_echo; };
// kind: why the sender is gone (the waiting room's byes are a bare Hdr: read as BYE_LEFT)
enum : u8 { BYE_LEFT = 0, BYE_LOST, BYE_FATAL }; // it left / its connection is gone / the session cannot go on for anyone
// the session's end when player 1 left in a battle (with a referee) and the battle was played on to its end
const char* const HOST_PLAYED_OUT = "the host left: the battle was played to the end";
struct Bye { Hdr h; char reason[96]; u8 kind; };
// quick chat: player (0 = the host) says EMOTES[what - 1]; clients send theirs to the host, which passes it on
struct Emote { Hdr h; u8 player, what; };
// typed chat (the launcher's waiting room, the battle): player says text (UTF-8, zero-filled); passed on as an Emote. number:
// the line's own, the same each time it is sent
struct Chat { Hdr h; u8 player; u32 number; char text[chat_text::BYTES + 1]; };
// between the battles of a session: what the host picks for the next one, to every client when it changes and again now and
// then. It is only shown: the battle itself comes with the host's pad (launcher_link_input)
struct Choice { Hdr h; HostChoice choice; };
// Without the referee: player `to` gets the battle from player `from`; the host says so to everyone, twice a second while it lasts and
// once with on = 0. Done: `to` tells the host that it has it (ok), and up to which frame it had played its own.
// P_PIECE and P_MISSING: a Hdr and then what PieceSender and PieceReceiver give (match_pieces.h)
struct Realign { Hdr h; u32 id; u8 from, to, on; };
struct RealignDone { Hdr h; u32 id, frame; u8 ok; };
// the ping chip's echo, about once a second (display only; a build that does not know it skips it). from: who
// asks or answers, to: for whom (the host passes it on for a pair that only reaches each other through it);
// t: the asker's clock (0 in an answer), t_echo: the t this answers
struct Ping { Hdr h; u8 from, to; u32 t, t_echo; };
// A player that leaves or loses its connection is dropped and the others play on; the host decides. Bits are players.
//   the host:  drop = out of the session, left = of those: said goodbye (the rest lost the connection),
//              gone = of those: last frame settled, from[k] = the first frame player k has no input of its own
//              (neutral pads from there)
//   a client:  drop = the drops it knows of, from[k] = how far it has dropped player k's inputs,
//              deaf = players it reaches directly and has not heard for PEER_TIMEOUT
// slot is whose inputs these are: the sender's own, or a dropped player's passed on (client -> host until the last
// frame is settled, then host -> clients that lack some)
struct InputPkt {
    Hdr h;
    u8 slot, count;
    u32 first;              // frame of in[0]
    u32 hash_frame;         // latest RAM fingerprint (0 = none yet)
    u64 hash;
    u8 drop, gone, left, deaf;
    u32 from[MAX_PLAYERS];
    s16 hand[MAX_PLAYERS];  // frames of each player's input the sender has in hand (see s_hand)
    u32 have[MAX_PLAYERS];  // the first frame it still lacks of each player's input
    NetInput in[IN_MAX];    // `count` of them travel
};
#pragma pack(pop)

SOCKET s_sock = INVALID_SOCKET;
#ifdef _WIN32
WSAEVENT s_evt = WSA_INVALID_EVENT;   // signalled when a datagram arrives
#endif
bool s_active = false;
int s_slot = 0, s_players = 2, s_delay = 3;
u8 s_relay[MAX_PLAYERS];             // row a, bit b: players a and b are relayed through the host
sockaddr_in s_to[MAX_PLAYERS];      // where each player's packets go (the host's for player 1)
bool s_has_to[MAX_PLAYERS];
sockaddr_in s_alt[MAX_PLAYERS][2];  // a client: another client's public and LAN address (it may send from either)
u32 s_frame = 0;
NetInput s_in[MAX_PLAYERS][RING];
u32 s_in_frame[MAX_PLAYERS][RING];
u32 s_local_upto = 0;          // highest frame with local input scheduled
u32 s_rx_upto[MAX_PLAYERS];    // the same of player j, as its newest packet said (whoever passed it on)
u32 s_sent_at = 0;             // when this machine's inputs last went out
const u32 LOAD_HOLD_MS = 500;  // referee: a load of a machine that is behind holds the clock only after this
const u32 LOAD_SEND_MS = 16;   // a load's frames go by unpaced: its packets at about the pace of normal play
u64 s_my_hash[64]; u32 s_my_hash_frame[64];
u32 s_peer_hash_frame[MAX_PLAYERS]; u64 s_peer_hash[MAX_PLAYERS];
u32 s_last_hash_frame = 0;
struct PrintsKept {             // a player's last fingerprints, for the host to compare everyone's of one frame
    static const int COUNT = 8;
    u32 frame[COUNT] = {};
    u64 print[COUNT] = {};
    void note(u32 f, u64 value) { const u32 at = f / HASH_EVERY % COUNT; frame[at] = f; print[at] = value; }
    const u64* of(u32 f) const { const u32 at = f / HASH_EVERY % COUNT; return frame[at] == f ? &print[at] : nullptr; }
};
PrintsKept s_prints[MAX_PLAYERS];
u32 s_print_alike[MAX_PLAYERS], s_prints_alike = 0;    // each player's newest that was as this machine's, and how many were: for the log
u32 s_last_rx[MAX_PLAYERS];
// the ping chip (display only, never the game's state): the last round trips to each player, when this machine
// last waited long for a player's input (the chip's stall mark), and what the chip reads (any thread)
const u32 PING_EVERY = 1000, STALL_SHOWN = 1500;
const u64 STALL_WAIT_US = 100000;
const int PING_KEPT = 5;
const u32 PING_SILENT = 5; // asked this often without one answer: a build without the ping, off the chip
u16 s_ping_hist[MAX_PLAYERS][PING_KEPT];
u32 s_ping_n[MAX_PLAYERS], s_ping_at = 0, s_stall_at[MAX_PLAYERS], s_ping_asked[MAX_PLAYERS];
std::mutex s_ping_mtx;
PingInfo s_ping_info;
// the player list (display only): the nicknames as the waiting room had them when the session began, and the
// players out of it (as ping_publish last saw them). Guarded by s_ping_mtx
char s_names[MAX_PLAYERS][NAME_BYTES];
bool s_regs[MAX_PLAYERS];      // the matchmaking server knows that player as registered (tbm::Names); else a guest
u8 s_devices[MAX_PLAYERS];     // tbm::Device: what that player plays on, as the matchmaking server says
u8 s_out_info = 0;
// log_level 2, since the last speed line: the time this machine waited for each player's input, the longest wait,
// and how many frames of each player's input were already here when a frame began (0 = this machine is ahead)
u64 s_stat_wait_us[MAX_PLAYERS], s_stat_wait_max_us;
u32 s_stat_ahead[MAX_PLAYERS], s_stat_frames;
// Keeping the machines level. The one that reaches a frame first has nothing in hand when a packet comes late, and
// waits; the one behind it never does. Each tells the others how many frames of their input it has in hand at the
// start of a frame (InputPkt::hand, eighths of a frame, below 0 in a battle by steps, which does not wait for it). A
// machine that has over a frame less of a player's input than that player has of its own is ahead of that player: it
// holds its frames back a little until they are level. Only the machine ahead moves, so two never slow each other.
const int LEVEL_GAP = 8;        // eighths of a frame it may be ahead by
const int LEVEL_STEP_US = 250;  // a frame held back is this much longer (1.5 %)
const s16 HAND_NOT_TOLD = INT16_MIN;
int s_hand[MAX_PLAYERS];        // frames of player j's input in hand: eighths x 256, smoothed over about half a second
s16 s_peer_hand[MAX_PLAYERS];   // frames of this machine's input player j has in hand, as in the packet
bool s_hand_set = false;
u32 s_has_mine[MAX_PLAYERS];    // the first frame player j still lacks of this machine's input, as in the packet
u64 s_stat_held_us;
// log_level 2, the link line (log_link), since the last speed line: the packets that brought new frames of player j's
// input, as they were read here (last: when the newest came; gaps: the packets after one, the time from that one)
struct Arrivals { u64 last_us; u32 gaps, frames; u64 gap_sum, gap_sq, gap_max; };
Arrivals s_arr[MAX_PLAYERS];
u64 s_stat_t0_us;   // when the window began (0: not yet in this session)
u64 s_in_at[MAX_PLAYERS][RING];   // when each frame of each player's input was stored here (now_us)
// the spare: how long before a frame began here each player's input for it was here (us; below 0: it was waited for)
long long s_spare_sum[MAX_PLAYERS], s_spare_min[MAX_PLAYERS];
u32 s_spare_n[MAX_PLAYERS];
// dropped players (see InputPkt): bits as in the packet
u8 s_drop = 0, s_gone = 0, s_left = 0;
u8 s_deaf = 0;                 // a client: what it tells the host this frame
u8 s_deaf_told = 0;            // ... what its packets said so far (the log notes each change)
u8 s_gone_now = 0;             // players whose pads were neutral in the frame just stepped (the same on every machine)
u32 s_from[MAX_PLAYERS];
// the host: [c] bit k = client c knows player k is dropped; s_report[c][k] = how far c has k's inputs
u8 s_ack[MAX_PLAYERS];
u32 s_report[MAX_PLAYERS][MAX_PLAYERS];
u8 s_deaf_rep[MAX_PLAYERS];     // the host: what each client said about the players it does not hear (all of it since
u32 s_deaf_at = 0;              // ... the first of it came, at this time; 0: nothing to decide)
bool s_deaf_held = false;       // ... a tie keeps it gathering (logged once)
u32 s_drop_at[MAX_PLAYERS], s_bye_at[MAX_PLAYERS]; // when it was dropped; when it was last told so
std::atomic<bool> s_upnp_done{false};
std::mutex s_upnp_mx;          // s_upnp_info, s_upnp_gen and s_upnp_port: the UPnP thread writes, the main thread reads
std::condition_variable& s_upnp_cv = *new std::condition_variable; // wakes a waiting renewal (never destroyed: the
                               // thread may still wait in it when the game exits)
std::string s_upnp_info;
int s_upnp_gen = 0;            // one per upnp_start
int s_upnp_port = 0;           // the port this machine asked its router to forward (0 = none)

// the waiting room (see the top): the lobby thread writes s_lobby and s_title, the game thread reads copies
std::mutex s_lobby_mtx;
LobbyInfo s_lobby;             // guarded by s_lobby_mtx
std::string s_title;           // guarded: the window title the lobby wants (the game thread sets it)
std::string s_title_shown;     // game thread
std::thread s_worker;
std::atomic<bool> s_cancel{false}, s_start_req{false}, s_worker_done{false};
std::atomic<u32> s_kick_req{0};  // the player (Hello.id) that the host puts out of the room, not asked for yet
std::atomic<int> s_emote_req{0}; // quick chat this machine's player asked for (1..EMOTE_COUNT), not sent yet
std::mutex s_chat_mtx;
std::deque<std::string> s_chat_req;  // typed chat this machine's player asked for, not sent yet (s_chat_mtx)
bool s_worker_ok = false;      // written by the lobby thread before s_worker_done
thread_local bool t_lobby = false; // this is the lobby thread
u64 s_disc = 0;                // what battles are made from, fingerprinted (data_id)
bool s_listed = false;         // --listed: the room is one the server's room list shows (FIND mode PUBLIC)
// The settings that are the same on every machine of a session: the host's
struct SessionSettings { bool widescreen = false, multitap = false, analog = true; BattleOptions battle; };
SessionSettings s_session;     // the session's: put in by the soft reset
SessionSettings s_offered;     // the host: what its players get, as it was when the lobby began
SessionSettings s_own;         // this machine's own, while the session's are in their place (s_settings_applied)
bool s_pending_start = false;   // the lobby is done: the next soft reset begins the session
// the session's first frames, power-on to its first battle: every machine runs them by itself as fast as it can, unseen
// (the window keeps the waiting room's picture), with pads made up the same way everywhere; the lockstep begins there
bool s_warp = false;
bool s_pending_offline = false; // the player left: the next soft reset gives this machine its own settings
bool s_party_over = false;      // the session ended between battles: leave at the next netplay_sync
// --exit-after-session (the launcher's ONLINE page starts the game so): leaving the waiting room or the session closes
// the game instead of restarting it offline, and the launcher shows again
static bool s_exit_after = false;
static bool s_returned = false;  // --rejoin: the session that begins is the one this game was in when it was closed
static BattleSetup s_battle_pick; // the host's choice from the launcher, for START (s_pick_mtx: game and lobby thread)
static HostChoice s_room_choice;  // a client: the host's, as it said last (s_pick_mtx)
static std::mutex s_pick_mtx;
static BattleSetup s_battle;      // the session's
static MatchRules s_rules_pick;   // the host's rules (the launcher's waiting room), for START
static bool s_rules_picked;       // the launcher sent them (else the referee is the ini's online_referee)
static MatchRules s_rules;        // the session's
static u64 s_session_pack;        // the session's custom level (Start.pack), 0 none
static std::vector<u8> s_rx_pack; // a client: that level's file as it came from the host (empty: it had it)
static std::vector<u8> s_session_moves;  // the session's animations that count in the rules (the host's, Start.moves), empty: none
static int s_session_look[MAX_PLAYERS];   // each player's Buddy pack in the session (buddy_pack_session)
static std::string s_room_set;       // what the launcher shows of the room's set (s_pick_mtx)
static std::vector<u8> s_session_wset;   // the session's weapon set (the host's numbers, Start.wset), empty: none
static u32 s_exit_at = 0; // a session that ended mid-game: the game closes at this now_ms() (0: not due)
int s_ghosts = 0;               // a session that ended in mid-match: the pads of players 2 to this stay plugged in (keep_ghosts)
bool s_settings_applied = false;

template <class F> void publish(F f) { std::lock_guard<std::mutex> lk(s_lobby_mtx); f(s_lobby); }
void room_set(const std::vector<u8>& numbers) {
    const std::string words = weapon_set_words(numbers);
    std::lock_guard<std::mutex> lk(s_pick_mtx);
    s_room_set = words;
}

// a nickname from a packet (anything a player sends is cleaned again here) or the settings, zero-filled
void name_put(char (&to)[NAME_BYTES], const char* from, size_t most) {
    const std::string n = settings_nickname(std::string(from, strnlen(from, most)));
    memset(to, 0, sizeof to);
    memcpy(to, n.data(), (std::min)(n.size(), sizeof to - 1)); // (std::min): windows.h defines a min macro
}
void name_put(char (&to)[NAME_BYTES], const std::string& from) { name_put(to, from.c_str(), from.size()); }
bool mm_named(u32 id, char (&name)[NAME_BYTES]);
u8 mm_device(u32 id);
// the player list's nicknames: players 0..count-1 (the rest cleared; names = nullptr: all cleared). ids: the players' own,
// by which the matchmaking server says who is registered: what it says of a player replaces what the host said
void names_publish(const char (*names)[NAME_BYTES], int count, const u32* ids = nullptr) {
    std::lock_guard<std::mutex> lock(s_ping_mtx);
    memset(s_names, 0, sizeof s_names);
    memset(s_regs, 0, sizeof s_regs);
    memset(s_devices, 0, sizeof s_devices);
    for (int k = 0; names && k < count && k < MAX_PLAYERS; k++) {
        memcpy(s_names[k], names[k], NAME_BYTES);
        s_regs[k] = ids && mm_named(ids[k], s_names[k]);
        s_devices[k] = ids ? mm_device(ids[k]) : (u8)tbm::DEVICE_NOT_KNOWN;
    }
    publish([&](LobbyInfo& L) { for (int k = 0; k < MAX_PLAYERS; k++) { L.name[k] = s_names[k]; L.reg[k] = s_regs[k]; L.device[k] = s_devices[k]; } });
}

// microseconds from a fixed moment (the link line's gaps)
u64 now_us() { return (u64)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// milliseconds, wrapping (differences of two readings are what count)
u32 now_ms() {
#ifdef _WIN32
    return (u32)(now_us() / 1000); // QueryPerformanceCounter (steady_clock): GetTickCount moves in 10-16 ms steps
#else
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u32)((u64)t.tv_sec * 1000 + (u64)t.tv_nsec / 1000000);
#endif
}

u64 fnv(const void* p, size_t n, u64 h = 1469598103934665603ull) {
    const u8* b = (const u8*)p;
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}
std::string s_version; // --version: the launcher's, "0.20.0-beta3" ("" = started without it)
// Two games play together when they are of the same version and have the same rules, which PROTO says: this number, which the server
// and the host compare, is of both
u64 build_id() { return fnv(s_version.data(), s_version.size(), fnv(&PROTO, sizeof PROTO)); }
// a battle's setup as the packets have it
BattleSetup battle_from(const BattleBytes& b) {
    BattleSetup battle{(u8)(b[0] != 0), b[1], b[2], b[3], b[4], b[5], b[6], {}};
    for (size_t i = 0; i < battle.stars.size(); i++) battle.stars[i] = std::min<u8>(b[STARS_IN_BYTES + i], tbmap::MOST_STARS);
    return battle;
}
BattleBytes battle_bytes(const BattleSetup& b) {
    BattleBytes bytes{b.on, b.type, b.map, b.limit, b.toys, b.cpus, b.buddies};
    std::copy(b.stars.begin(), b.stars.end(), bytes.begin() + STARS_IN_BYTES);
    return bytes;
}

// The host's rules as they travel, in a byte, and back
u8 rules_as_byte(const MatchRules& r) { return (u8)(r.radar | r.stats << 2 | r.referee << 3 | r.orders << 4); }
MatchRules rules_from_byte(u8 b) { return MatchRules{(u8)(std::min)(b & 3, 2), (u8)(b >> 2 & 1), (u8)(b >> 3 & 1), (u8)(b >> 4 & 1)}; }

// this machine's choice, of the battle and the rules of a room it hosts
HostChoice own_choice() {
    HostChoice choice = {};
    MatchRules rules;
    BattleSetup battle;
    {
        std::lock_guard<std::mutex> lk(s_pick_mtx);
        battle = s_battle_pick;
        rules = s_rules_pick;
    }
    choice.battle = battle_bytes(battle);
    choice.rules = rules_as_byte(rules);
    if (!battle.on) return choice;
    choice.bases = (u8)most_teams_of(battle.map, battle.type);
    if (const tbmap::Map* const level = battle_maps::custom_level(battle.map)) {
        choice.pack = level->hash;
        size_t letters = std::min(level->name.size(), sizeof choice.level - 1);
        while (letters < level->name.size() && letters && (level->name[letters] & 0xC0) == 0x80) letters--;   // no half of a UTF-8 letter
        memcpy(choice.level, level->name.data(), letters);
    }
    return choice;
}

u64 ram_hash() {
    u64 h = 1469598103934665603ull;
    for (u32 i = 0; i < RAM_BYTES; i += 8) { u64 w; memcpy(&w, g_ram + i, 8); h = (h ^ w) * 1099511628211ull; }
    return h;
}

bool relayed(int a, int b) { return (s_relay[a] >> b) & 1; }

// TB_NET_BLOCK="2-3,2-4": these pairs of players (1-based) never reach each other directly (test harness)
bool blocked(int a, int b) {
    static u8 mask[MAX_PLAYERS];
    static bool read = false;
    if (!read) {
        read = true;
        const char hi = (char)('0' + MAX_PLAYERS);
        if (const char* e = getenv("TB_NET_BLOCK"))
            for (const char* p = e; *p; p++)
                if (p[0] >= '1' && p[0] <= hi && p[1] == '-' && p[2] >= '1' && p[2] <= hi) {
                    int x = p[0] - '1', y = p[2] - '1';
                    mask[x] |= (u8)(1 << y);
                    mask[y] |= (u8)(1 << x);
                    p += 2;
                }
    }
    return (mask[a] >> b) & 1;
}

template <class T> void init_hdr(T& p, u8 type) { p = T{}; p.h.magic = MAGIC; p.h.type = type; }

// Quick chat: a few fixed messages, a chip on every machine of the room or the session. It is not part of the
// inputs and the game never sees it, so it cannot put anyone out of step; a copy without it ignores P_EMOTE.
const u32 EMOTE_GAP = 1000;     // ms: one of a player's a second, more are dropped
u32 s_emote_at[MAX_PLAYERS];    // when each player's last one was shown (the lobby's thread, then the game's)

// player said it: it goes into the conversation, which a battle shows (chat_box.cpp). The waiting room in the game's own window
// has only the notices
void chat_heard(int player, bool mine, chat::Kind kind, const std::string& text) {
    chat::Line line;
    line.player = player;
    line.mine = mine;
    line.kind = kind;
    line.text = text;
    { std::lock_guard<std::mutex> lk(s_ping_mtx); line.who = name_shown(s_names[player], s_regs[player]); }
    plog("netplay: chat: player %d (%s): %s\n", player + 1, line.who.c_str(), text.c_str());
    if (!s_active) {
        const std::string who = kind == chat::QUICK || line.who.empty() ? "PLAYER " + std::to_string(player + 1) : latin1(line.who.c_str());
        notice_show((who + ": " + latin1(text.c_str())).c_str());
    }
    chat::hear(std::move(line));
}

// shows player's message, of this machine's own if mine; false: not one of ours, or that player's last one was too recent
bool emote_show(int player, int what, bool mine = false) {
    if (player < 0 || player >= MAX_PLAYERS || what < 1 || what > chat::PHRASES) return false;
    const u32 now = now_ms();
    if (s_emote_at[player] && now - s_emote_at[player] < EMOTE_GAP) return false;
    s_emote_at[player] = now ? now : 1;
    chat_heard(player, mine, chat::QUICK, chat::PHRASE[what - 1]);
    return true;
}

// Typed chat. Like the quick chat it is not part of the inputs. This machine lets its player say a few lines at once and then one
// every CHAT_EACH (more wait their turn); the host passes on a player's with a little more room, so that only a game that was
// tampered with loses any. A datagram may get lost and nobody asks for it again: every line is sent CHAT_COPIES times, and
// counts once (Chat.number).
const int CHAT_AT_ONCE = 4, CHAT_COPIES = 4;
const size_t CHAT_LINES_WAITING = 4;
const u32 CHAT_EACH = 1500, CHAT_COPY_GAP = 120;
struct ChatOut { Chat line; int except, copies; u32 at; }; // except: the player it comes from
std::vector<ChatOut> s_chat_out;                           // the lobby's thread, then the game's, as the two below
chat::Seen s_chat_seen;
chat::Pace s_chat_own(CHAT_AT_ONCE, CHAT_EACH);
std::vector<chat::Pace> s_chat_others(MAX_PLAYERS, chat::Pace(CHAT_AT_ONCE + 2, CHAT_EACH * 3 / 4));

void chat_out(const Chat& line, int except) { s_chat_out.push_back({line, except, CHAT_COPIES, now_ms()}); }

// this machine's next typed line, once player me may speak again; the rest wait in s_chat_req
void chat_say_next(int me) {
    std::string text;
    {
        std::lock_guard<std::mutex> lk(s_chat_mtx);
        if (me < 0 || me >= MAX_PLAYERS || s_chat_req.empty() || !s_chat_own.allows(now_ms())) return;
        text = s_chat_req.front();
        s_chat_req.pop_front();
    }
    Chat line;
    init_hdr(line, P_CHAT);
    line.player = (u8)me;
    line.number = chat::new_number();
    memcpy(line.text, text.data(), (std::min)(text.size(), sizeof line.text - 1));
    chat_heard(me, true, chat::TYPED, text);
    chat_out(line, me);
}

// a line came. player: whose it is, as the host knows by its address, or as the host says. pass_on: this machine is the host
void chat_came(Chat line, int player, bool pass_on) {
    const std::string text = chat_text::clean(line.text, sizeof line.text);
    if (player < 0 || player >= MAX_PLAYERS || text.empty() || !s_chat_seen.is_new(line.number)) return;
    if (pass_on && !s_chat_others[player].allows(now_ms())) return;
    line.player = (u8)player;
    chat_heard(player, false, chat::TYPED, text);
    if (pass_on) chat_out(line, player);
}

// the copies that are due: send(line, the player it does not go to)
template <class Send> void chat_send_due(Send send) {
    const u32 now = now_ms();
    for (ChatOut& out : s_chat_out)
        if ((s32)(now - out.at) >= 0) {
            send(out.line, out.except);
            out.copies--;
            out.at = now + CHAT_COPY_GAP;
        }
    s_chat_out.erase(std::remove_if(s_chat_out.begin(), s_chat_out.end(), [](const ChatOut& out) { return out.copies <= 0; }), s_chat_out.end());
}
Emote emote_pkt(int player, int what) {
    Emote e;
    init_hdr(e, P_EMOTE);
    e.player = (u8)player;
    e.what = (u8)what;
    return e;
}
// TB_NET_LOSS=percent drops outgoing datagrams (test harness: packet loss)
int loss_percent() { static int v = getenv("TB_NET_LOSS") ? atoi(getenv("TB_NET_LOSS")) : 0; return v; }
bool packet_lost() { // TB_NET_LOSS: this one is not sent
    static u32 random = 12345;
    if (!loss_percent()) return false;
    random = random * 1103515245u + 12345u;
    return (int)(random >> 16) % 100 < loss_percent();
}
bool same_addr(const sockaddr_in& a, const sockaddr_in& b) { return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port; }
NetAddr to_net(const sockaddr_in& a) { return {a.sin_addr.s_addr, a.sin_port}; }
sockaddr_in from_net(const NetAddr& a) {
    sockaddr_in s = {};
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = a.ip;
    s.sin_port = a.port;
    return s;
}
sockaddr_in from_addr4(const tbm::Addr4& a) { return from_net({a.ip, a.port}); }

// ---------------------------------------------------------------- matchmaking server
// The server (tbmatch) only brings the players together; the session is the same as with --host / --join, over
// the same socket (the server sees this socket's public address, which is what the others must reach). A player
// whose packets do not get through directly is reached through the server's relay instead: it gets a stand-in
// address (0.0.0.1-6, port 0: its member slot in the room), send_raw wraps what goes there in RELAY_DATA and
// recv_one unwraps what comes back from it, so the rest of this file does not see a difference.
struct Match {
    bool on;               // this session goes through the server
    sockaddr_in server;
    u64 ticket, cookie;
    tbm::Addr4 lan;        // this machine's LAN address (players behind the same router)
    bool joined;           // in a room
    u32 room;
    u8 slot;               // member slot in the room (0 = its host); not the player number
    u8 key[16];            // this member's key for the server's MACs
    char code[tbm::CODE_LEN + 1];
    bool have_info;
    tbm::Room info;        // the room as the server described it last
    u8 error;              // the server's last ErrorCode (0 = none)
    u32 seq;               // RELAY_DATA sent (never reset)
    bool bound;            // the relay knows this socket
    bool relayed;          // in the game: someone is reached through the relay (keep the binding alive)
    bool start;            // the host asks the server to close the room
    bool quick;            // Quick Match (else a room with a code)
    u32 start_at, last_start, last_beat, last_bind;
    tbm::Seats seats;      // the host's SEATS, as they are now
    bool seats_new;        // they changed since the last one went out
    u32 last_seats;
    u32 last_about;        // the host's ABOUT: when, and how many so far
    int abouts;
    u32 id;                // this game's id between the players (Hello.id), for IDENT
    u32 last_ident;
    u32 last_ping;         // PING, in the waiting room
    u16 rtt = NO_RTT;      // the least round trip to the server so far, ms (NO_RTT: none yet)
    u32 last_battle;       // BATTLE
    int pass_n;            // which pass the last IDENT carried (s_pass_n)
    tbm::Names names;      // who plays, as the server knows it (h.type 0: it did not say)
    u8 host_can;           // tbm::HostCan: what this server does for a room's host
    u32 kicked;            // the player (Hello.id) that the last KICKED says is out
    tbm::RoomAbout other;  // what the room that refused this game runs (h.type 0: the server did not say)
};
Match s_mm;
std::mutex s_pass_mtx;
u8 s_pass[tbm::PASS_BYTES];  // the registered player's, from the launcher (netplay_pass); all 0: a guest
std::atomic<int> s_pass_n{1}; // changes with it
static_assert(PROTO < 1 << tbm::PROTO_BITS, "the room's About has no more room for it");
tbm::About my_about() { return tbm::about_make(s_version.c_str(), PROTO, the_disc::CODE); }
std::string s_host_note; // --room without the server: why there is no code

sockaddr_in virt(int slot) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl((u32)(1 + slot));
    return a;
}
int virt_slot(const sockaddr_in& a) { // -1: a real address
    const u32 ip = ntohl(a.sin_addr.s_addr);
    if (a.sin_port == 0 && ip == 1u + tbm::REF_MEMBER) return tbm::REF_MEMBER; // the input referee
    return a.sin_port == 0 && ip >= 1 && ip <= (u32)tbm::ROOM_SLOTS ? (int)ip - 1 : -1;
}
bool member_present(int slot) {
    return s_mm.have_info && slot >= 0 && slot < tbm::ROOM_SLOTS && (s_mm.info.m[slot].flags & tbm::MEMBER_PRESENT);
}

std::string addr_str(const sockaddr_in& a) {
    if (virt_slot(a) >= 0) return "the server's relay";
    char b[32];
    inet_ntop(AF_INET, &a.sin_addr, b, sizeof b);
    return std::string(b) + ":" + std::to_string(ntohs(a.sin_port));
}

template <class T> void mm_hdr(T& p, u8 type) {
    memset(&p, 0, sizeof p);
    p.h.magic = tbm::MAGIC;
    p.h.version = tbm::VERSION;
    p.h.type = type;
}
template <class T> void mm_sign(T& p) {
    const u64 m = tbm::packet_mac(s_mm.key, &p, sizeof p, offsetof(T, mac));
    memcpy((u8*)&p + offsetof(T, mac), &m, 8);
}
void mm_raw(const void* p, int n) { sendto(s_sock, (const char*)p, n, 0, (const sockaddr*)&s_mm.server, sizeof s_mm.server); }

void mm_member(u8 type) { // START, LEAVE, RELAY_BIND
    tbm::MemberReq q;
    mm_hdr(q, type);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
void mm_heartbeat() {
    tbm::Heartbeat hb;
    mm_hdr(hb, tbm::T_HEARTBEAT);
    hb.ticket = s_mm.ticket;
    hb.cookie = s_mm.cookie;
    hb.room = s_mm.room;
    hb.slot = s_mm.slot;
    hb.lan = s_mm.lan;
    mm_sign(hb);
    mm_raw(&hb, sizeof hb);
}
void mm_about() { // the host, for the room list and for who can't come in
    tbm::AboutReq q;
    mm_hdr(q, tbm::T_ABOUT);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.about = my_about();
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
void mm_kick(u32 id) { // the host: that player out of the room, for good
    tbm::KickReq q;
    mm_hdr(q, tbm::T_KICK);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.id = id;
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
void mm_seats() { // the host, for the room list and for who looks for a match: who has the bases of its map
    tbm::SeatsReq q;
    mm_hdr(q, tbm::T_SEATS);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.seats = s_mm.seats;
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
void mm_leave() {
    if (s_mm.on && s_mm.joined)
        for (int i = 0; i < 3; i++) mm_member(tbm::T_LEAVE);
    s_mm.joined = false;
}

// to a player reached through the relay; type T_SYNC_DATA: a piece of the match for that player, which has a limit of
// its own on the server
void mm_relay(int to, const void* p, int n, u8 type = tbm::T_RELAY_DATA) {
    if (!s_mm.joined || n > tbm::MAX_RELAY_PAYLOAD) return;
    u8 b[sizeof(tbm::RelayData) + tbm::MAX_RELAY_PAYLOAD];
    tbm::RelayData d;
    mm_hdr(d, type);
    d.room = s_mm.room;
    d.from = s_mm.slot;
    d.to = (u8)to;
    d.seq = s_mm.seq++;
    memcpy(b, &d, sizeof d);
    memcpy(b + sizeof d, p, (size_t)n);
    const size_t off = offsetof(tbm::RelayData, mac), len = sizeof d + (size_t)n;
    const u64 m = tbm::packet_mac(s_mm.key, b, len, off);
    memcpy(b + off, &m, 8);
    mm_raw(b, (int)len);
}

// a message from the server (every reply carries the ticket right after the header)
void mm_ident() { // who plays here, for the server alone
    tbm::Ident q;
    mm_hdr(q, tbm::T_IDENT);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.id = s_mm.id;
    static_assert(sizeof q.name == NAME_BYTES, "a nickname");
    name_put(q.name, g_settings.nickname);
    {
        std::lock_guard<std::mutex> lk(s_pass_mtx);
        memcpy(q.pass, s_pass, sizeof q.pass);
        s_mm.pass_n = s_pass_n;
    }
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
// what the others may know of who plays here
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
const u8 PLAYED_ON = tbm::TELLS_PHONE;
#else
const u8 PLAYED_ON = tbm::TELLS_PC;
#endif
void mm_tell() {
    tbm::Tell q;
    mm_hdr(q, tbm::T_TELL);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.tells = (u8)(PLAYED_ON | (g_settings.show_country ? tbm::TELLS_COUNTRY : 0));
    mm_sign(q);
    mm_raw(&q, sizeof q);
}
u8 mm_device(u32 id) { // tbm::Device of the player with this id
    if (s_mm.on && s_mm.names.h.type == tbm::T_NAMES && id)
        for (const tbm::NamedMember& m : s_mm.names.m)
            if (m.id == id) return tbm::device_of(m.flags);
    return tbm::DEVICE_NOT_KNOWN;
}
// what the server says of the player with this id: its name, and true when it is registered
bool mm_named(u32 id, char (&name)[NAME_BYTES]) {
    if (!s_mm.on || s_mm.names.h.type != tbm::T_NAMES || !id) return false;
    for (const tbm::NamedMember& m : s_mm.names.m)
        if (m.id == id && (m.flags & tbm::NAME_KNOWN)) {
            name_put(name, m.name, sizeof m.name);
            return (m.flags & tbm::NAME_REGISTERED) && name[0];
        }
    return false;
}
// How far the server is, for the advice on the referee (referee_advice.h). The token is the time, made unlike others' by the ticket
void mm_ping() {
    tbm::Ping p;
    mm_hdr(p, tbm::T_PING);
    p.token = s_mm.ticket ^ now_ms();
    mm_raw(&p, sizeof p);
}
void mm_pong(const u8* buf) {
    tbm::Ping p;
    memcpy(&p, buf, sizeof p);
    const u64 rtt = (u32)(now_ms() - (u32)(p.token ^ s_mm.ticket));
    if ((p.token ^ s_mm.ticket) >> 32 == 0 && rtt < s_mm.rtt) s_mm.rtt = (u16)rtt;
}

void mm_packet(const u8* buf, int n) {
    tbm::Header h;
    memcpy(&h, buf, sizeof h);
    if (h.type == tbm::T_PONG && n == (int)sizeof(tbm::Ping)) { mm_pong(buf); return; }
    u64 ticket = 0;
    if (n >= (int)(sizeof h + 8)) memcpy(&ticket, buf + sizeof h, 8);
    if (h.version != tbm::VERSION || ticket != s_mm.ticket) return;
    if (h.type == tbm::T_COOKIE && n == (int)sizeof(tbm::Cookie)) {
        tbm::Cookie c;
        memcpy(&c, buf, sizeof c);
        s_mm.cookie = c.cookie;
        s_mm.last_beat = s_mm.last_bind = s_mm.last_start = s_mm.last_ident = s_mm.last_battle = now_ms() - 60000; // resend what is due now
    } else if (h.type == tbm::T_JOINED && n == (int)sizeof(tbm::Joined)) {
        tbm::Joined j;
        memcpy(&j, buf, sizeof j);
        if (s_mm.joined && j.room != s_mm.room) return;
        s_mm.cookie = j.cookie;
        s_mm.room = j.room;
        s_mm.slot = j.slot;
        memcpy(s_mm.key, j.key, sizeof s_mm.key);
        memcpy(s_mm.code, j.code, tbm::CODE_LEN);
        s_mm.code[tbm::CODE_LEN] = 0;
        for (int i = 0; i < tbm::CODE_LEN; i++) if (!strchr(tbm::CODE_ALPHABET, s_mm.code[i])) s_mm.code[i] = '?';
        s_mm.joined = true;
    } else if (h.type == tbm::T_ROOM && n == (int)sizeof(tbm::Room)) {
        tbm::Room r;
        memcpy(&r, buf, sizeof r);
        if (!s_mm.joined || r.room != s_mm.room) return;
        if (s_mm.have_info && (s16)(u16)(r.rev - s_mm.info.rev) < 0) return; // older than what we know
        s_mm.cookie = r.cookie;
        s_mm.info = r;
        s_mm.have_info = true;
    } else if (h.type == tbm::T_RELAY_OK && n == (int)sizeof(tbm::RelayOk)) {
        tbm::RelayOk ok;
        memcpy(&ok, buf, sizeof ok);
        if (!s_mm.joined || ok.room != s_mm.room) return;
        s_mm.cookie = ok.cookie;
        s_mm.bound = true;
    } else if (h.type == tbm::T_NAMES && n == (int)sizeof(tbm::Names)) {
        tbm::Names w;
        memcpy(&w, buf, sizeof w);
        if (s_mm.joined && w.room == s_mm.room) s_mm.names = w;
    } else if (h.type == tbm::T_HOST_CAN && n == (int)sizeof(tbm::HostCanDo)) {
        tbm::HostCanDo can;
        memcpy(&can, buf, sizeof can);
        if (s_mm.joined && can.room == s_mm.room) s_mm.host_can = can.what;
    } else if (h.type == tbm::T_KICKED && n == (int)sizeof(tbm::Kicked)) {
        tbm::Kicked k;
        memcpy(&k, buf, sizeof k);
        if (s_mm.joined && k.room == s_mm.room) s_mm.kicked = k.id;
    } else if (h.type == tbm::T_ROOM_ABOUT && n == (int)sizeof(tbm::RoomAbout)) { // the error follows
        memcpy(&s_mm.other, buf, sizeof s_mm.other);
        s_mm.other.about = tbm::about_clean(s_mm.other.about);
    } else if (h.type == tbm::T_ERROR && n == (int)sizeof(tbm::Error)) {
        tbm::Error e;
        memcpy(&e, buf, sizeof e);
        if (s_mm.error != tbm::ERR_LOBBY_EXPIRED) s_mm.error = e.code ? e.code : 0xFF; // ROOM_CLOSED follows
        plog("netplay: matchmaking server error %d\n", e.code);
    }
}

// ---------------------------------------------------------------- the server as input referee
// A room made through the match server: the server decides every frame's inputs (tbmatch_proto.h, "input referee").
// This machine sends its pad once per frame it runs and runs a frame only with the decided inputs for it, so a
// player whose packets are late no longer stops the others: the server repeats that player's last input instead.
// The frames of a load take no decided frame (their pads are neutral anyway); the server holds its clock for them.
const u32 REF_HOLD = 64;            // decided frames kept ahead of the one to run
const u32 SEAT_KEPT_MS = 120000;    // how long an absent player's seat is kept (REF_KEEP): the frames the server holds
const u32 SEAT_KEPT_LONG_MS = 600000; // ... while two or more others play on: who comes back gets the match from one of them
const u32 SEAT_AWAY_MS = 10000;     // the server calls a seat empty after this long without a word from its player
const u32 SERVER_WAIT_TOLD_MS = 2000; // without a word from the server for this long, the player is told
const u32 WAIT_CHIP_MS = 100;       // the words of a wait are drawn this often
const u32 REF_RTTS = 300;           // ping readings in one half of its window (5 s)
struct RefSession {
    bool on = false;                // this session's inputs come from the referee
    bool out = false, free_clock = false, was_load = false, rush = false, carrying = false;
    bool vote = false;              // the server drops the players outside a strict majority on a desync
    bool host_out = false;          // player 1 is out: the battle goes on to its end, the wait for the next one ends the session
    bool host_bye = false;          // player 1's goodbye came in a battle (logged once)
    // with a server that keeps seats (REF_KEEP):
    bool keep = false;              // it does (REF_SEATS comes)
    bool own_seat_lost = false;     // this machine can no longer catch up: it misses more than the server holds, or it differs
    u8 seat[MAX_PLAYERS] = {};      // every player's tbm::SeatState, as last heard
    u32 seats_frame = 0;            // the server's frame in the newest REF_SEATS
    u32 away_at[MAX_PLAYERS] = {};  // when a player's seat was called empty (ms; 0: it is not)
    u8 seat_expired = 0;            // players (bits) who stayed away for longer than SEAT_KEPT_MS
    bool chip_up = false;           // the words of a wait or a catch-up are on the screen
    u32 chip_from = 0, chip_at = 0; // when they came up, and when they were last drawn
    u32 desync_at = 0;              // a fingerprint mismatch seen at (ms): the server's vote is awaited
    u8 out_why = 0;                 // tbm::RefOutWhy the server gave with REF_OUT
    u32 need = 0;                   // the next decided frame to run
    u32 seq = 0;                    // this machine's input counter (the first input is 1)
    u32 held_at = 0, sent_at = 0, heard_at = 0, title_at = 0;
    u32 server_next = 0;            // the server's next frame to decide, as last heard
    u32 load_at = 0;                // when the load this machine is in began (ms)
    u32 hash_seen[MAX_PLAYERS] = {};
    u32 rtt = 0xFFFF;               // round trip to the server, ms: the least of the last 5 to 10 s
    u32 rtt_new = 0xFFFF, rtt_old = 0xFFFF;
    u32 rtt_n = 0;
    u16 rtts[MAX_PLAYERS] = {};     // every player's, as the server passes them on
    u8 queue = 0;                   // inputs of this machine the server still holds
    NetInput hist[tbm::REF_IN_MAX] = {}, carry = {};
    // in a battle that does not wait for the others' pads:
    NetInput timed[tbm::REF_IN_MAX] = {};   // this machine's inputs, by the frame they are for
    u32 timed_next = 0, timed_n = 0;        // the frame after the newest one, and how many there are
    tbm::RefDecided ring[REF_HOLD] = {};
    u32 ring_frame[REF_HOLD] = {};
    u64 wait_us = 0, wait_max_us = 0;
    u32 held_n = 0, rushed = 0, rushed_hand = 0, rushed_due = 0; // rushed_*: which count started a catch-up frame
};
RefSession s_ref;
OnlineBattle s_steps;            // the battle, while it does not wait for the others' pads
// the match from another player (below, REF_SYNC): what comes for it
void sync_reset();
void realign_reset();
bool realign_awaited(int player, u32 frame);
void realign_look();
void realign_packet(int from, u8 type, const u8* packet, int size);
bool returning(); // this game was closed and comes back: it has no match yet
void return_begin();
void forget_saved_session();
void sync_told(const u8* packet);
void sync_packet(int from_member, const u8* packet, size_t size);
enum RefAnswer { REF_NONE, REF_PLAIN, REF_KEEPS }; // no referee, one that drops the absent, one that keeps their seats
std::atomic<int> s_ref_ok{REF_NONE}; // REF_OK came (the host's question before the start)
bool s_ref_want = false;            // the start said: this session has a referee
bool s_by_steps = false;            // ... its battles do not wait for the others' pads (online_battle.h), with a referee or without
u32 s_ref_frame_us = GAME_FRAME_US; // ... and this is how long its frames last
std::atomic<bool> s_ref_takes_timed{false};   // REF_OK said that the server can do that (REF_TIMED_INPUTS)
std::atomic<u32> s_ref_tick_us{GAME_FRAME_US}; // REF_OK said how long the server's frames last
static_assert(sizeof(NetInput) == tbm::REF_INPUT, "an input is REF_INPUT bytes");

void steps_forget();
void ref_reset(bool on) {
    steps_forget();
    s_ref = RefSession();
    s_ref.on = on;
    memset(s_ref.ring_frame, 0xFF, sizeof s_ref.ring_frame);
    for (u16& r : s_ref.rtts) r = 0xFFFF;
    s_ref.heard_at = now_ms();
}

bool gone(int j);
// How long the seat of a player who is away is worth waiting for: with two or more others the match goes on meanwhile.
u32 seat_kept_ms() {
    int others = 0;
    for (int j = 0; j < s_players; j++) others += j != s_slot && !gone(j);
    return others >= 2 ? SEAT_KEPT_LONG_MS : SEAT_KEPT_MS;
}

// Another player's seat changed from `before` to `now_is` (tbm::SeatState): what the player here is told about it.
void seat_changed(int player, u8 before, u8 now_is) {
    // Somebody can go away again before having caught up. That is said once, but the wait for them starts again.
    const bool was_told = s_ref.away_at[player] != 0;
    char text[96];
    if (now_is == tbm::SEAT_AWAY && before != now_is) s_ref.away_at[player] = std::max<u32>(now_ms(), 1); // 0 means "not away"
    if (now_is == tbm::SEAT_AWAY && !was_told) {
        plog("netplay: player %d is away: its seat is kept\n", player + 1);
        const bool others_play_on = seat_kept_ms() > SEAT_KEPT_MS;
        snprintf(text, sizeof text, "Player %d lost the connection\nThe place is kept for %u minutes", player + 1,
                 (others_play_on ? SEAT_KEPT_LONG_MS : SEAT_KEPT_MS) / 60000);
        notice_show(text);
    } else if (now_is == tbm::SEAT_HERE && was_told) {
        s_ref.away_at[player] = 0;
        s_ref.seat_expired &= (u8)~(1 << player);
        plog("netplay: player %d plays again\n", player + 1);
        snprintf(text, sizeof text, "Player %d is back", player + 1);
        notice_show(text);
    } else if (now_is == tbm::SEAT_LOST && before != now_is) {
        s_peer_hash_frame[player] = 0;  // its fingerprints so far are of a match it is about to give up
        s_ref.desync_at = 0;
        if (was_told) return;
        // Its game differed, or it was closed and is back before the server missed it: the seat does not say which
        s_ref.away_at[player] = std::max<u32>(now_ms(), 1);
        plog("netplay: player %d gets the match again\n", player + 1);
        snprintf(text, sizeof text, "Player %d gets the match again", player + 1);
        notice_show(text);
    }
}

// REF_SEATS: who has a seat but does not play. It only decides what is shown and how long this machine waits: it reaches
// every machine at another moment, so nothing in the game itself may depend on it (the pads come from the decided frames).
void ref_seats(const u8* packet) {
    tbm::RefSeats seats;
    memcpy(&seats, packet, sizeof seats);
    const bool out_of_order = seats.next - s_ref.seats_frame >= 0x80000000u;
    if (seats.players != s_players || out_of_order) return;
    s_ref.keep = true;
    s_ref.seats_frame = seats.next;
    s_ref.heard_at = now_ms();
    if (seats.next - s_ref.server_next < 0x80000000u) s_ref.server_next = seats.next;
    s_ref.own_seat_lost = seats.seat[s_slot] == tbm::SEAT_LOST || returning();
    for (int j = 0; j < s_players; j++) {
        const u8 before = s_ref.seat[j];
        s_ref.seat[j] = seats.seat[j];
        if (j != s_slot) seat_changed(j, before, seats.seat[j]);
    }
}

// a message from the referee (its MAC was checked)
void ref_packet(const u8* p, int n) {
    if (n == (int)sizeof(tbm::RefOkEx) && p[0] == tbm::REF_OK) {
        tbm::RefOkEx granted;
        memcpy(&granted, p, sizeof granted);
        if (granted.tick_us < tbm::REF_TICK_LEAST_US || granted.tick_us > tbm::REF_TICK_MOST_US) return;
        s_ref_takes_timed = (granted.flags & tbm::REF_TIMED_INPUTS) != 0;
        s_ref_tick_us = granted.tick_us;
        s_ref_ok = granted.flags & tbm::REF_KEEP ? REF_KEEPS : REF_PLAIN;
        return;
    }
    if (s_ref.on && s_active && n == (int)sizeof(tbm::RefSeats) && p[0] == tbm::REF_SEATS) { ref_seats(p); return; }
    if (s_ref.on && s_active && n == (int)sizeof(tbm::RefSync) && p[0] == tbm::REF_SYNC) { sync_told(p); return; }
    if (!s_ref.on || !s_active || n < (int)sizeof(tbm::RefFrame) || p[0] != tbm::REF_FRAME) return;
    tbm::RefFrame f;
    memcpy(&f, p, sizeof f);
    if (f.count > tbm::REF_FRAMES_MAX || n != (int)(sizeof f + f.count * sizeof(tbm::RefDecided)) ||
        f.players != s_players)
        return;
    const u32 now = now_ms();
    s_ref.heard_at = now;
    s_ref.queue = f.queue;
    s_ref.free_clock = (f.flags & tbm::REF_FREE) != 0;
    s_ref.vote = (f.flags & tbm::REF_VOTE) != 0;
    if (f.flags & tbm::REF_OUT) {
        s_ref.out = true;
        s_ref.out_why = f.why;
    }
    if (f.next - s_ref.server_next < 0x80000000u) s_ref.server_next = f.next;
    if (f.echo && f.hold != 0xFFFF) { // the round trip: without the time the server held the echo
        const u32 gross = now - f.echo, held = f.hold / 10u;
        const u32 rt = gross > held ? gross - held : 0;
        // Packets are read once a frame, so most readings are up to a frame too long, and by how much drifts
        // through a whole frame in about 10 s (this machine's frames against the server's ticks). The least
        // reading of the last 5 to 10 s is the nearest: two halves, the older one dropped in turn.
        if (rt < 5000) {
            if (s_ref.rtt_n++ % REF_RTTS == 0) {
                s_ref.rtt_old = s_ref.rtt_new;
                s_ref.rtt_new = 0xFFFF;
            }
            s_ref.rtt_new = std::min<u32>(s_ref.rtt_new, rt);
            s_ref.rtt = std::min<u32>(s_ref.rtt_new, s_ref.rtt_old);
        }
    }
    for (int j = 0; j < s_players; j++) {
        s_ref.rtts[j] = f.rtt[j];
        const u32 hf = f.hash_frame[j];
        if (j != s_slot && hf && f.hash[j] && hf != s_ref.hash_seen[j]) {
            s_ref.hash_seen[j] = hf;
            s_peer_hash_frame[j] = hf;
            s_peer_hash[j] = f.hash[j];
        }
    }
    for (u32 k = 0; k < f.count; k++) {
        const u32 fr = f.first + k;
        if (fr - s_ref.need >= REF_HOLD) continue; // run already, or too far ahead to keep
        memcpy(&s_ref.ring[fr % REF_HOLD], p + sizeof f + k * sizeof(tbm::RefDecided), sizeof(tbm::RefDecided));
        s_ref.ring_frame[fr % REF_HOLD] = fr;
    }
}

// this machine leaves: the referee marks it out at once (no 10 s of silence first)
void ref_bye() {
    const u8 b[2] = {tbm::REF_BYE, (u8)s_slot};
    for (int i = 0; i < 3; i++) mm_relay(tbm::REF_MEMBER, b, sizeof b);
}

// a datagram from the server: a relayed game packet is unwrapped into buf (from = the sender's stand-in address);
// returns its size, 0 for everything else (handled here)
int mm_unwrap(u8* buf, int n, sockaddr_in& from) {
    tbm::Header h;
    if (n < (int)sizeof h) return 0;
    memcpy(&h, buf, sizeof h);
    if (h.magic != tbm::MAGIC) return 0;
    const bool sync_data = h.type == tbm::T_SYNC_DATA;
    if (h.type != tbm::T_RELAY_DATA && !sync_data) { mm_packet(buf, n); return 0; }
    if (h.version != tbm::VERSION || !s_mm.joined || n < (int)(sizeof(tbm::RelayData) + sizeof(Hdr))) return 0;
    tbm::RelayData d;
    memcpy(&d, buf, sizeof d);
    if (d.from == tbm::REF_MEMBER) { // the input referee: handled here
        const u64 rmac = d.mac;
        if (d.room == s_mm.room && d.to == s_mm.slot &&
            tbm::mac_equal(rmac, tbm::packet_mac(s_mm.key, buf, (size_t)n, offsetof(tbm::RelayData, mac))))
            ref_packet(buf + sizeof d, n - (int)sizeof d);
        return 0;
    }
    if (d.room != s_mm.room || d.to != s_mm.slot || d.from >= tbm::ROOM_SLOTS || d.from == s_mm.slot) return 0;
    const u64 mac = d.mac; // packed field: copy before the buffer's field is cleared
    if (!tbm::mac_equal(mac, tbm::packet_mac(s_mm.key, buf, (size_t)n, offsetof(tbm::RelayData, mac)))) return 0;
    n -= (int)sizeof d;
    if (sync_data) {
        sync_packet(d.from, buf + sizeof d, (size_t)n);
        return 0;
    }
    memmove(buf, buf + sizeof d, (size_t)n);
    from = virt(d.from);
    return n;
}

// TB_NET_CUT="3-4@3000" (test harness): from that session frame on these two players (1-based) send each other
// nothing: a direct link that breaks mid-match (TB_NET_BLOCK only keeps one from forming). "3>4@3000": only 3 sends 4
// nothing (a link that fails one way). A list cuts several, "3-2@3000,3-4@3000": player 3 cut from players 2 and 4
// while the host still reaches everyone.
bool cut_to(const sockaddr_in& to) {
    struct Cut { int a, b; u32 at; bool one_way; };
    static Cut cuts[16];
    static int n = 0;
    static bool read = false;
    if (!read) {
        read = true;
        const char hi = (char)('0' + MAX_PLAYERS);
        for (const char* e = getenv("TB_NET_CUT"); e && n < 16;) {
            if (!(e[0] >= '1' && e[0] <= hi && (e[1] == '-' || e[1] == '>') && e[2] >= '1' && e[2] <= hi && e[0] != e[2] &&
                  e[3] == '@')) break;
            char* end = nullptr;
            cuts[n++] = {e[0] - '1', e[2] - '1', (u32)strtoul(e + 4, &end, 10), e[1] == '>'};
            e = *end == ',' ? end + 1 : nullptr;
        }
    }
    if (!s_active) return false;
    for (int i = 0; i < n; i++) {
        const Cut& c = cuts[i];
        if (s_frame < c.at || (s_slot != c.a && (c.one_way || s_slot != c.b))) continue;
        const int peer = s_slot == c.a ? c.b : c.a;
        if (same_addr(to, s_to[peer]) || same_addr(to, s_alt[peer][0]) || same_addr(to, s_alt[peer][1])) return true;
    }
    return false;
}

void send_now(const void* p, int n, const sockaddr_in& to) {
    const int vs = virt_slot(to);
    if (vs >= 0) { mm_relay(vs, p, n); return; }
    sendto(s_sock, (const char*)p, n, 0, (const sockaddr*)&to, sizeof to);
}
// TB_NET_LAG=ms (hidden test runs only): a session's packets leave this machine that much later
struct Lagged { u32 due; sockaddr_in to; std::vector<u8> data; };
std::deque<Lagged> s_lagged;
u32 lag_ms() {
    static const u32 v = hidden_run() && getenv("TB_NET_LAG") ? (u32)atoi(getenv("TB_NET_LAG")) : 0;
    return v;
}
void lag_flush() {
    const u32 now = now_ms();
    while (!s_lagged.empty() && (int)(now - s_lagged.front().due) >= 0) {
        const Lagged& l = s_lagged.front();
        send_now(l.data.data(), (int)l.data.size(), l.to);
        s_lagged.pop_front();
    }
}
void send_raw(const void* p, int n, const sockaddr_in& to) {
    if (packet_lost()) return;
    if (cut_to(to)) return;
    if (lag_ms() && s_active) {
        lag_flush();
        s_lagged.push_back({now_ms() + lag_ms(), to, std::vector<u8>((const u8*)p, (const u8*)p + n)});
        return;
    }
    send_now(p, n, to);
}
template <class T> void send_to(const T& p, const sockaddr_in& to) { send_raw(&p, sizeof p, to); }

// one game datagram, non-blocking; returns its size (0 = none). The server's own messages are handled on the way.
int recv_one(u8* buf, int cap, sockaddr_in& from) {
    for (int tries = 0; tries < 256; tries++) { // bounded: a flood of foreign datagrams cannot stall a frame
        socklen_t fl = sizeof from;
        int n = (int)recvfrom(s_sock, (char*)buf, cap, 0, (sockaddr*)&from, &fl);
        if (n < 0) return 0;
        if (s_mm.on && same_addr(from, s_mm.server) && !(n = mm_unwrap(buf, n, from))) continue;
        if (n < (int)sizeof(Hdr)) continue;
        Hdr h;
        memcpy(&h, buf, sizeof h);
        if (h.magic == MAGIC) return n;
    }
    return 0;
}
// a packet of type T from buf (shorter packets are zero-filled: older/newer versions stay readable)
template <class T> T read_pkt(const u8* buf, int n) {
    T p{};
    memcpy(&p, buf, n < (int)sizeof p ? n : sizeof p);
    return p;
}

// keeps the room on the server: heartbeats in the lobby, the relay binding, the host's START
void mm_tick(bool lobby) {
    if (!s_mm.on || !s_mm.joined) return;
    const u32 now = now_ms();
    if (lobby && now - s_mm.last_beat >= 1000) { mm_heartbeat(); s_mm.last_beat = now; }
    // no answer comes (an older server drops it): a few at once in case one is lost, then now and then
    if (lobby && s_mm.slot == 0 && (!s_mm.abouts || now - s_mm.last_about >= (s_mm.abouts < 4 ? 500u : 10000u))) {
        mm_about();
        s_mm.last_about = now;
        s_mm.abouts++;
    }
    if (lobby && s_mm.slot == 0 && s_mm.seats.players && (s_mm.seats_new ? now - s_mm.last_seats >= 200 : now - s_mm.last_seats >= 3000)) { // again: one may be lost
        mm_seats();
        s_mm.last_seats = now;
        s_mm.seats_new = false;
    }
    if (lobby && s_mm.id && (now - s_mm.last_ident >= 2000 || s_mm.pass_n != s_pass_n)) { // an older server drops it
        mm_ident();
        mm_tell();
        s_mm.last_ident = now;
    }
    if (lobby && now - s_mm.last_ping >= 1000) { mm_ping(); s_mm.last_ping = now; }
    // everyone binds at once, so any pair can fall back to the relay; then every 15 s as a keep-alive
    if ((lobby || s_mm.relayed) && now - s_mm.last_bind >= (s_mm.bound ? 15000u : 500u)) {
        mm_member(tbm::T_RELAY_BIND);
        s_mm.last_bind = now;
    }
    const bool closed = s_mm.have_info && s_mm.info.state == tbm::ROOM_STARTED;
    if (s_mm.start && !closed && now - s_mm.start_at < 10000 && now - s_mm.last_start >= 500) {
        mm_member(tbm::T_START);
        s_mm.last_start = now;
    }
}

// errors that end a session still in the lobby (nullptr: none, or one that does not matter)
const char* mm_fatal() {
    switch (s_mm.error) {
    case 0: return nullptr;
    case tbm::ERR_BAD_VERSION: return "The matchmaking server runs another version: update the game.";
    case tbm::ERR_NO_SUCH_ROOM: return "There is no room with that code (wrong, or it expired).";
    case tbm::ERR_ROOM_FULL: return "That room is full.";
    case tbm::ERR_ROOM_STARTED: return "The game in that room has already started.";
    case tbm::ERR_INCOMPATIBLE: {
        static std::string why;
        if (!s_mm.other.h.type) return "That room plays another version of the game, or has other game data than yours.";
        why = tbm::about_mismatch(my_about(), s_mm.other.about, s_mm.other.same);
        return why.c_str();
    }
    case tbm::ERR_BUSY: return "The matchmaking server is busy. Try again later.";
    case tbm::ERR_LIMIT: return "Too many tries from your connection. Wait a minute and try again.";
    case tbm::ERR_ROOM_CLOSED: return "The room was closed (the host left).";
    case tbm::ERR_LOBBY_EXPIRED: return "The room was closed: its match didn't start in time. Make a new room.";
    case tbm::ERR_KICKED: return tbm::KICKED_WORDS;
    case tbm::ERR_NOT_MEMBER: return "The matchmaking server lost track of you (connection problem). Try again.";
    case tbm::ERR_NEED_PLAYERS: s_mm.start = false; break; // only players who joined by address: nothing to close
    default: break;
    }
    s_mm.error = 0;
    return nullptr;
}

bool open_socket(int bind_port) {
#ifdef _WIN32
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return false;
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock == INVALID_SOCKET) return false;
    s_evt = WSACreateEvent();
    WSAEventSelect(s_sock, s_evt, FD_READ); // also makes the socket non-blocking
    // ignore ICMP "port unreachable" resets while a peer is not up yet
    BOOL off = FALSE;
    DWORD ret;
    WSAIoctl(s_sock, SIO_UDP_CONNRESET, &off, sizeof off, nullptr, 0, &ret, nullptr, nullptr);
#else
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock == INVALID_SOCKET) return false;
    fcntl(s_sock, F_SETFL, fcntl(s_sock, F_GETFL, 0) | O_NONBLOCK);
    fcntl(s_sock, F_SETFD, FD_CLOEXEC); // not inherited by the copy F9 starts
#endif
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)bind_port);
    a.sin_addr.s_addr = INADDR_ANY;
    return bind(s_sock, (sockaddr*)&a, sizeof a) == 0;
}
void close_socket() {
    if (s_sock != INVALID_SOCKET) closesocket(s_sock);
    s_sock = INVALID_SOCKET;
#ifdef _WIN32
    if (s_evt != WSA_INVALID_EVENT) WSACloseEvent(s_evt);
    s_evt = WSA_INVALID_EVENT;
#endif
}
int bound_port() {
    sockaddr_in a = {};
    socklen_t l = sizeof a;
    getsockname(s_sock, (sockaddr*)&a, &l);
    return ntohs(a.sin_port);
}

// the game thread, waiting for input: sleeps until a datagram or a window message arrives (or ms pass); false = the
// user closed the window
bool idle(u32 ms) {
    platform_watchdog_alive(); // frames stand still on purpose here: not a hang
    if (!platform_pump_messages()) return false;
#ifdef _WIN32
    MsgWaitForMultipleObjects(1, &s_evt, FALSE, ms, QS_ALLINPUT);
    WSAResetEvent(s_evt); // recv_one drains the socket; FD_READ re-signals while data is left
#else
    pollfd p = {s_sock, POLLIN, 0};
    poll(&p, 1, (int)ms);
#endif
    return platform_pump_messages();
}
// the lobby thread: sleeps until a datagram arrives (or ms pass); false = the player left the waiting room. The
// window is the game thread's: never touched from here.
bool lobby_wait(u32 ms) {
    if (s_cancel) return false;
#ifdef _WIN32
    WaitForSingleObject(s_evt, ms);
    WSAResetEvent(s_evt);
#else
    pollfd p = {s_sock, POLLIN, 0};
    poll(&p, 1, (int)ms);
#endif
    return !s_cancel;
}

std::string local_ip() {
    // the interface the OS would route to the internet (connect() on UDP sends nothing)
    SOCKET t = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(53);
    inet_pton(AF_INET, "8.8.8.8", &a.sin_addr);
    std::string ip = "0.0.0.0";
    if (connect(t, (sockaddr*)&a, sizeof a) == 0) {
        sockaddr_in me = {};
        socklen_t l = sizeof me;
        getsockname(t, (sockaddr*)&me, &l);
        char b[32];
        inet_ntop(AF_INET, &me.sin_addr, b, sizeof b);
        ip = b;
    }
    closesocket(t);
    return ip;
}

// router port forward through UPnP (best effort, background thread)
// the thread's answer; one that a later upnp_start has overtaken is dropped
void upnp_result(int gen, const std::string& info) {
    {
        std::lock_guard<std::mutex> l(s_upnp_mx);
        if (gen != s_upnp_gen) return;
        s_upnp_info = info;
        s_upnp_done = true;
    }
    plog("netplay: %s\n", info.c_str());
}
// the forward, then its renewals while this run uses that port (a later upnp_start, end_net or upnp_stop ends them)
void upnp_thread(int port, int gen) {
    std::string last;
    for (;;) {
        int renew = 0;
        // still wanted once its turn comes (an upnp_stop / end_net removal may have gone first)
        const std::string info = port_forward(port, true, local_ip(), &renew, gen, [&] {
            std::lock_guard<std::mutex> l(s_upnp_mx);
            return gen == s_upnp_gen && s_upnp_port == port;
        });
        if (info.empty()) return;
        if (info != last) upnp_result(gen, info); // a renewal logs only a change
        last = info;
        std::unique_lock<std::mutex> l(s_upnp_mx);
        if (renew <= 0 || s_upnp_cv.wait_for(l, std::chrono::seconds(renew), [&] { return gen != s_upnp_gen || s_upnp_port != port; }))
            return;
    }
}
// every machine forwards its own port; never in test runs (they must not touch the router), unless the test
// points it at a stand-in gateway (TB_UPNP_LOCATION, linux-port/netplay_linux.sh -u; TB_GATEWAY, port_forward.cpp)
void upnp_start(int port) {
    const bool stand_in = getenv("TB_UPNP_LOCATION") != nullptr || getenv("TB_GATEWAY") != nullptr;
    int gen;
    {
        std::lock_guard<std::mutex> l(s_upnp_mx);
        gen = ++s_upnp_gen;
        s_upnp_done = false; // a second host in one run asks again
        if (hidden_run() && !stand_in) { s_upnp_info = "not asked (test run)"; s_upnp_done = true; return; }
        s_upnp_port = port;
    }
    s_upnp_cv.notify_all(); // an older renewal ends
    std::thread([port, gen] { upnp_thread(port, gen); }).detach();
}
void upnp_stop() {
    int port, gen;
    {
        std::lock_guard<std::mutex> l(s_upnp_mx);
        port = s_upnp_port;
        gen = s_upnp_gen;
        s_upnp_port = 0;
    }
    s_upnp_cv.notify_all();
    if (port) port_forward(port, false, std::string(), nullptr, gen, nullptr);
}
// main thread only: its own copy, so the text stays valid while the UPnP thread writes a new one
const char* router() {
    static std::string shown;
    if (!s_upnp_done) return "checking";
    std::lock_guard<std::mutex> l(s_upnp_mx);
    shown = s_upnp_info;
    return shown.c_str();
}

void set_title(const char* fmt, ...) {
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (!t_lobby) { platform_set_title(b); return; }
    std::lock_guard<std::mutex> lk(s_lobby_mtx); // the game thread sets it (lobby_poll)
    s_title = b;
}

// the lobby failed: the waiting room shows why
void fail(const char* msg) {
    plog("netplay: %s\n", msg);
    publish([&](LobbyInfo& L) { L.error = msg; });
}

constexpr double FRAME_MS = GAME_FRAME_US / 1000.0;

int delay_for_rtt(u32 rtt) {
    int d = (int)((rtt / 2.0) / FRAME_MS + 0.999) + 1; // one-way latency in frames + one frame of jitter margin
    return d < 2 ? 2 : d > 12 ? 12 : d;
}

SessionSettings settings_in_use() {
    return {g_settings.widescreen, g_settings.multitap, g_settings.analog_stick, g_settings.battle};
}
void use_settings(const SessionSettings& settings) {
    g_settings.widescreen = settings.widescreen;
    wide_picture::is_on = settings.widescreen;
    g_settings.multitap = settings.multitap; // 2 players: one per port; 3-4: all in a multitap in port 1
    g_settings.analog_stick = settings.analog; // every machine emulates the same pad (digital or analog)
    g_settings.battle = settings.battle;
}
// the session's settings in place of this machine's (kept once, however many sessions follow)
void apply_session_settings(const SessionSettings& session) {
    if (!s_settings_applied) s_own = settings_in_use();
    s_settings_applied = true;
    use_settings(session);
}
void restore_settings() {
    if (!s_settings_applied) return;
    use_settings(s_own);
    s_settings_applied = false;
}

// ---------------------------------------------------------------- host
struct Client {
    bool used;
    u32 id;
    sockaddr_in addr;   // as the host sees it
    NetAddr lan;        // its own idea of its address
    bool ready;
    Ready r;
    u32 last_rx;
    char name[NAME_BYTES]; // its nickname, from its HELLO
};

// How two clients reach each other in a match without the referee, as their READYs say: the round trip in ms
struct Way { bool direct; u32 rtt; };
u32 rtt_to_host(const Client& c) { return c.r.rtt_host == NO_RTT ? 200 : c.r.rtt_host; }
Way way_between(const Client* cl, int a, int b) {
    const u32 through_host = rtt_to_host(cl[a]) + rtt_to_host(cl[b]);
    if (!((cl[a].r.direct >> b) & 1) || !((cl[b].r.direct >> a) & 1))
        return {false, through_host + (u32)(2 * FRAME_MS)}; // plus up to two frames until the host forwards
    const u32 x = cl[a].r.rtt[b], y = cl[b].r.rtt[a];
    const u32 rtt = x == NO_RTT ? y : y == NO_RTT ? x : std::max(x, y);
    return {true, rtt == NO_RTT ? through_host : rtt};
}
u32 slowest_way(const Client* cl, int players) { // the host's own to each client too
    u32 worst = 0;
    for (int a = 1; a < players; a++) {
        worst = std::max(worst, rtt_to_host(cl[a]));
        for (int b = a + 1; b < players; b++) worst = std::max(worst, way_between(cl, a, b).rtt);
    }
    return worst;
}
// Nothing until everyone has measured everyone in the room as it is now. since: when it became so (ms)
RefereeAdvice advice_on_referee(const Client* cl, int players, u16 rev, u32 since) {
    if (!s_mm.on || players < 2 || s_mm.rtt == NO_RTT) return {};
    u32 to_server = s_mm.rtt;
    bool all_direct = true;
    for (int a = 1; a < players; a++) {
        const Ready& r = cl[a].r;
        if (!cl[a].ready || r.rev != rev || r.rtt_host == NO_RTT || r.rtt_server == NO_RTT) return {};
        to_server = std::max<u32>(to_server, r.rtt_server);
        for (int b = a + 1; b < players; b++) all_direct = all_direct && way_between(cl, a, b).direct;
    }
    if (!all_direct && now_ms() - since < DIRECT_WAIT) return {}; // they may still find each other
    return referee_advice::advise(to_server, slowest_way(cl, players));
}

void welcome(const sockaddr_in& to, u32 t_echo, int slot) {
    Welcome w;
    init_hdr(w, P_WELCOME);
    w.proto = PROTO;
    w.widescreen = s_offered.widescreen;
    w.analog = s_offered.analog;
    w.battle = s_offered.battle;
    w.t_echo = t_echo;
    w.slot = (u8)slot;
    send_to(w, to);
}
void reject(const sockaddr_in& to, const char* why, bool mismatch = false, u8 same = 0) {
    Reject r;
    init_hdr(r, P_REJECT);
    if (mismatch) { r.same = same; r.about = my_about(); }
    snprintf(r.reason, sizeof r.reason, "The host refused: %s.", why);
    send_to(r, to);
    plog("netplay: refused a player from %s: %s\n", addr_str(to).c_str(), why);
}
// to a player the host put out, in case the server's word did not reach it
void say_kicked(const sockaddr_in& to) {
    Reject r;
    init_hdr(r, P_REJECT);
    snprintf(r.reason, sizeof r.reason, "%s", tbm::KICKED_WORDS);
    send_to(r, to);
}
// The players the host puts out of its room (netplay_kick). The server does it, so that they stay out; the room here follows
// when it says so, or without its word when none comes: it does not know a player who joined by address.
class KickedPlayers {
public:
    void add(u32 id) {
        if (id && !has(id)) all.push_back({id, now_ms()});
    }
    bool has(u32 id) const {
        return std::any_of(all.begin(), all.end(), [&](const One& one) { return one.id == id; });
    }
    bool is_out(u32 id) const {
        return std::any_of(all.begin(), all.end(), [&](const One& one) { return one.id == id && one.out; });
    }
    bool waits() const {
        return std::any_of(all.begin(), all.end(), [](const One& one) { return !one.out; });
    }
    void tick(u32 now) {
        constexpr u32 ASK_AGAIN_MS = 300, GIVE_UP_MS = 4000; // the server knows a new player's id within 2 s (mm_ident)
        for (One& one : all) {
            if (one.out) continue;
            one.out = s_mm.kicked == one.id || now - one.since > GIVE_UP_MS;
            if (one.out || (one.asked && now - one.asked < ASK_AGAIN_MS)) continue;
            mm_kick(one.id);
            one.asked = now;
        }
    }

private:
    struct One {
        u32 id, since, asked = 0; // since, asked: ms; asked 0: not yet
        bool out = false;
        One(u32 id, u32 since) : id(id), since(since) {}
    };
    std::vector<One> all;
};
// the chunks of a file that were asked for
void send_chunks(const std::vector<u8>& file, const PackNeed& pn, const sockaddr_in& to) {
    int sent = 0;
    for (u32 i = 0; i < 256 && sent < 64; i++) {
        if (!(pn.bits[i / 8] & (1 << (i % 8)))) continue;
        const size_t at = (size_t)(pn.first + i) * CHUNK;
        if (at >= file.size()) break;
        PackChunk c;
        init_hdr(c, P_PACK);
        c.pack = pn.pack;
        c.index = pn.first + i;
        c.len = (u16)std::min<size_t>(CHUNK, file.size() - at);
        memcpy(c.data, file.data() + at, c.len);
        send_to(c, to);
        sent++;
    }
}

static_assert(BUDDY_SHARE_CHUNK == CHUNK && sizeof(BuddyAsk::bits) == sizeof(PackNeed::bits), "a Buddy pack's chunks go as a level's");
// asks whoever has it for the chunks of a player's Buddy pack that are missing, every so many ms
void ask_look(BuddyShare& share, u64 look, u32 every, const sockaddr_in& to) {
    BuddyAsk request;
    if (!look || !share.ask(look, now_ms(), every, request)) return;
    PackNeed packet;
    init_hdr(packet, P_PACKNEED);
    packet.pack = request.hash;
    packet.first = request.first;
    memcpy(packet.bits, request.bits, sizeof packet.bits);
    send_to(packet, to);
}
// a client answers with this once it is through with all the packs the host announced
u64 looks_hash(const u64 (&look)[MAX_PLAYERS]) { return fnv(look, sizeof look); }

Start s_start_pkt; // the host's START, sent again to a client that still says READY

bool host_session(int port, int forced_delay, u64 disc) {
    // matchmaking: the socket the server knows is open already
    if (s_sock == INVALID_SOCKET && !open_socket(port)) { fail("Cannot open the UDP port for hosting (already in use?)."); return false; }
    port = bound_port();
    upnp_start(port);
    const std::string lan = local_ip();
    // TB_NET_START=n: start by itself once n players are ready (test runs, which cannot press Start: 2 by default)
    static int auto_start = getenv("TB_NET_START") ? atoi(getenv("TB_NET_START")) : hidden_run() ? 2 : 0;
    Client cl[MAX_PLAYERS] = {}; // [0] unused: the host
    const int cap = (std::min)(battle_maps::most_teams(), MAX_PLAYERS); // more than four only when a custom level here has the bases for them
    u32 host_id = (u32)std::random_device{}() | 1, last_lobby = 0, start_at = 0, last_punch = 0;
    s_mm.id = host_id;
    BattleSetup picked;   // as the room was last counted with: what it starts with
    u16 rev = 1; // the room's revision (Ready, Lobby, Start): a change goes out in a LOBBY at once
    u8 buf[2048];
    sockaddr_in from;
    auto bye_all = [&] {
        Hdr bye = {MAGIC, P_BYE};
        for (int k = 1; k < MAX_PLAYERS; k++) if (cl[k].used) for (int i = 0; i < 3; i++) send_to(bye, cl[k].addr);
    };
    s_start_req = false;
    s_kick_req = 0;
    KickedPlayers kicked;
    names_publish(nullptr, 0);
    char my_name[NAME_BYTES];
    name_put(my_name, g_settings.nickname);
    // the custom level the host's battle is on (from the launcher's battle line): announced in every LOBBY, sent to
    // the players that lack it (P_PACKNEED / P_PACK); Start waits until every player has it
    u64 pack = 0;
    std::vector<u8> pack_file;
    // the host's weapon set, the same way: every machine plays the session with its numbers
    HostSet set;
    const std::vector<u8>& wset_file = set.numbers;
    u64 wset = 0;
    // the players' Buddy packs: each sends its own here, and gets the others' from here
    BuddyShare looks(g_renderer->hd());
    u64 look[MAX_PLAYERS] = {};       // those that are here, for the Lobby
    u32 look_bytes[MAX_PLAYERS] = {};
    u32 room_since = 0;               // when the room became as it is now (ms)
    u16 seen_rev = 0;                 // ... and its revision then
    // the host's animations that count in the rules
    const std::vector<u8>& moves_file = buddy_rules_file();
    const u64 moves = moves_file.empty() ? 0 : buddy_pack_hash_of(moves_file);
    for (;;) {
        if (weapon_set_host(set)) {   // the launcher can pick another one while the room waits
            wset = wset_file.empty() ? 0 : fnv(wset_file.data(), wset_file.size());
            room_set(wset_file);
            if (wset) plog("netplay: this machine's weapon set is the session's: %zu bytes for the other players\n", wset_file.size());
        }
        const u32 now = now_ms();
        int count = 1, ready = 1;
        bool can_start = false;
        int bases = 0, computers = 0;   // of the map picked, and its computer teams; 0: none picked
        const tbmap::Map* const level = s_battle_pick.on ? battle_maps::custom_level(s_battle_pick.map) : nullptr;
        if (const u64 want = level ? level->hash : 0; want != pack) {
            pack = want;
            if (pack) pack_file = custom_levels::package((u32)custom_levels::with_hash(pack));
            if (pack && pack_file.empty()) {
                plog("netplay: the battle's custom level is gone or changed since the game started: not sent\n");
                pack = 0;
            }
            if (!pack) pack_file.clear();
            else plog("netplay: the battle is on a custom level: %zu bytes for the players that lack it\n", pack_file.size());
        }
        auto tally = [&] {
            count = 1;
            ready = 1;
            for (int k = 1; k < MAX_PLAYERS; k++) if (cl[k].used) { count++; ready += cl[k].ready; }
            can_start = count >= 2 && ready == count && !kicked.waits();
            // a base for every player, or no start: the launchers say why. The computer's teams make room by themselves
            picked = netplay_battle_pick();
            const BattleSetup b = picked.on ? picked : battle_that_fits(count);
            bases = picked.on ? most_teams_of(picked.map, picked.type) : 0;
            computers = picked.on ? std::max(0, computers_beside(count, b)) : 0;
            can_start = can_start && computers_beside(count, b) != battle_places::TOO_MANY;
        };
        tally();
        if (rev != seen_rev) { seen_rev = rev; room_since = now; }
        publish([&](LobbyInfo& L) { // the players are 1..count (the loop's end keeps them so)
            L.stage = start_at ? LOBBY_STARTING : LOBBY_WAITING;
            L.host = true;
            L.slots = cap;
            L.quick = s_mm.on && s_mm.quick;
            L.code = s_mm.on && !s_mm.quick ? s_mm.code : "";
            L.address = L.quick ? "" : lan + ":" + std::to_string(port);
            L.note = s_host_note;
            L.count = count;
            L.me = 0;
            L.can_start = can_start;
            L.can_kick = s_mm.on && (s_mm.host_can & tbm::HOST_CAN_KICK);
            for (int k = 0; k < MAX_PLAYERS; k++) {
                L.id[k] = k && k < count ? cl[k].id : 0;
                L.slot[k] = k == 0 ? LOBBY_SLOT_READY : k >= count ? LOBBY_SLOT_EMPTY : cl[k].ready ? LOBBY_SLOT_READY : LOBBY_SLOT_JOINING;
                L.ping[k] = k > 0 && k < count && cl[k].ready && cl[k].r.rtt_host != NO_RTT ? cl[k].r.rtt_host : -1;
            }
            L.referee = advice_on_referee(cl, count, rev, room_since);
        });
        char where[160];
        if (s_mm.on && s_mm.quick) snprintf(where, sizeof where, "Quick Match");
        else if (s_mm.on) snprintf(where, sizeof where, "Room code %s (or join %s:%d)", s_mm.code, lan.c_str(), port);
        else snprintf(where, sizeof where, "Hosting on %s:%d (router: %s)%s%s", lan.c_str(), port, router(),
                      s_host_note.empty() ? "" : " - no room code: ", s_host_note.c_str());
        const int slots = cap;
        if (start_at)
            set_title("Team Buddies - Starting with %d players...", count);
        else if (count < 2)
            set_title("Team Buddies - %s. Waiting for players (1/%d)...", where, slots);
        else
            set_title("Team Buddies - %s. Players: %d/%d%s", where, count, slots,
                      can_start ? ". Start when everyone is in." : ", joining...");
        const tbm::Seats seats = {(u8)cap, (u8)bases, (u8)computers};
        s_mm.seats_new |= memcmp(&seats, &s_mm.seats, sizeof seats) != 0;
        s_mm.seats = seats;
        // matchmaking: the server's room members get packets from here, so that this router lets their HELLO in
        mm_tick(true);
        if (const char* why = mm_fatal()) { fail(why); bye_all(); return false; }
        if (s_mm.on && !start_at && now - last_punch > 300) {
            last_punch = now;
            const Hdr punch = {MAGIC, P_PUNCH}; // it opens the way; a player also learns where it comes from
            for (int m = 1; m < tbm::ROOM_SLOTS; m++) {
                if (!member_present(m)) continue;
                const sockaddr_in pub = from_addr4(s_mm.info.m[m].pub), mlan = from_addr4(s_mm.info.m[m].lan);
                sockaddr_in own = pub; // its own port at its public address: open when its router forwards it
                own.sin_port = mlan.sin_port;
                send_to(punch, pub);
                if (mlan.sin_addr.s_addr && !same_addr(mlan, pub)) send_to(punch, mlan);
                if (own.sin_port && !same_addr(own, pub) && !same_addr(own, mlan)) send_to(punch, own);
            }
        }
        while (int n = recv_one(buf, sizeof buf, from)) {
            int k = 0;
            for (int j = 1; j < MAX_PLAYERS && !k; j++) if (cl[j].used && same_addr(cl[j].addr, from)) k = j;
            const u8 type = buf[4];
            if (type == P_HELLO && n >= (int)offsetof(Hello, build)) {
                Hello hi = read_pkt<Hello>(buf, n);
                if (kicked.is_out(hi.id)) { say_kicked(from); continue; }
                // matchmaking: a player tries all of this host's addresses (LAN, public, relay) and keeps the one
                // that answers first; the address its HELLOs come from last is the one it uses
                if (!k && s_mm.on)
                    for (int j = 1; j < MAX_PLAYERS && !k; j++) if (cl[j].used && cl[j].id == hi.id) { k = j; cl[k].addr = from; }
                if (k && cl[k].id == hi.id) { // our WELCOME was lost / ping
                    welcome(from, hi.t, k);
                    cl[k].last_rx = now;
                    name_put(cl[k].name, hi.name, sizeof hi.name);
                    continue;
                }
                // a game that does not match says why in its own words (Reject.about); an older one shows these
                const u8 same = (u8)((hi.build == build_id() ? tbm::SAME_BUILD : 0) | (hi.disc == disc ? tbm::SAME_DISC : 0));
                const bool mismatch = hi.proto != PROTO || same != (tbm::SAME_BUILD | tbm::SAME_DISC);
                char other[96] = "";
                if (mismatch) {
                    const std::string v = tbm::about_version(my_about());
                    snprintf(other, sizeof other, "it has %s%s and the %s, both PCs need the same",
                             v.empty() ? "another version" : "version ", v.c_str(), tbm::about_disc(my_about()).c_str());
                }
                const char* why = mismatch ? other
                                : start_at ? "the game is starting" : nullptr;
                if (!why && !k) {
                    for (int j = 1; j < cap && !k; j++) if (!cl[j].used) k = j;
                    if (!k) why = "the game is full";
                }
                if (why) { reject(from, why, mismatch, same); continue; }
                cl[k] = {};
                cl[k].used = true;
                cl[k].id = hi.id;
                cl[k].addr = from;
                cl[k].lan = hi.lan;
                cl[k].last_rx = now;
                name_put(cl[k].name, hi.name, sizeof hi.name);
                welcome(from, hi.t, k);
                plog("netplay: player %d joined from %s\n", k + 1, addr_str(from).c_str());
                rev++; last_lobby = 0;
                continue;
            }
            if (!k) continue;
            cl[k].last_rx = now;
            if (type == P_PACKNEED && n >= (int)sizeof(PackNeed)) {
                const PackNeed pn = read_pkt<PackNeed>(buf, n);
                const std::vector<u8>* file = pack && pn.pack == pack ? &pack_file : wset && pn.pack == wset ? &wset_file : nullptr;
                if (moves && pn.pack == moves) file = &moves_file;
                if (!file) file = looks.file(pn.pack);
                if (file) send_chunks(*file, pn, from);
            } else if (type == P_PACK && n >= (int)sizeof(PackChunk)) { // of that player's Buddy pack
                const PackChunk c = read_pkt<PackChunk>(buf, n);
                if (c.pack == cl[k].r.look) looks.chunk(c.pack, c.index, c.data, c.len);
            } else if (type == P_READY) {
                const Ready r = read_pkt<Ready>(buf, n);
                if (r.rev != rev) continue; // about the room as it was: the client gets the new LOBBY in a moment
                cl[k].r = r;
                if (!cl[k].ready) plog("netplay: player %d is ready (ping %u ms)\n", k + 1, cl[k].r.rtt_host);
                cl[k].ready = true;
            } else if (type == P_EMOTE) {
                const Emote e = read_pkt<Emote>(buf, n);
                if (emote_show(k, e.what))
                    for (int j = 1; j < MAX_PLAYERS; j++)
                        if (j != k && cl[j].used) send_to(emote_pkt(k, e.what), cl[j].addr);
            } else if (type == P_CHAT) {
                chat_came(read_pkt<Chat>(buf, n), k, true);
            } else if (type == P_BYE) {
                plog("netplay: player %d left\n", k + 1);
                cl[k].used = false;
                rev++; last_lobby = 0;
            }
        }
        if (const int w = s_emote_req.exchange(0)) // this machine's quick chat, to everyone in
            if (emote_show(0, w, true))
                for (int k = 1; k < MAX_PLAYERS; k++) if (cl[k].used) send_to(emote_pkt(0, w), cl[k].addr);
        chat_say_next(0); // its typed chat
        chat_send_due([&](const Chat& line, int except) {
            for (int k = 1; k < MAX_PLAYERS; k++) if (k != except && cl[k].used) send_to(line, cl[k].addr);
        });
        if (const u32 id = s_kick_req.exchange(0)) kicked.add(id);
        kicked.tick(now);
        for (int k = 1; k < MAX_PLAYERS; k++)
            if (cl[k].used && kicked.is_out(cl[k].id)) {
                plog("netplay: player %d is put out of the room by its host\n", k + 1);
                say_kicked(cl[k].addr);
                cl[k].used = false;
                rev++; last_lobby = 0;
            }
        // a client that went silent has gone; the others move up so the players stay 1..n
        for (int k = 1; k < MAX_PLAYERS; k++)
            if (cl[k].used && now - cl[k].last_rx > PEER_TIMEOUT) {
                plog("netplay: player %d stopped responding\n", k + 1);
                cl[k].used = false;
                rev++; last_lobby = 0;
            }
        for (int k = 1; k < MAX_PLAYERS - 1; k++)
            if (!cl[k].used && cl[k + 1].used) {
                cl[k] = cl[k + 1];
                cl[k].ready = false; // its punch report is about the old numbers
                cl[k + 1].used = false;
                k = 0;
                start_at = 0;
            }
        tally(); // players who joined, got ready or left just now (Start must not leave a newcomer out)
        { // the players' Buddy packs: get those that are new, and announce those that are here
            u64 wanted[MAX_PLAYERS] = {buddy_pack_hash()};
            u32 sizes[MAX_PLAYERS] = {(u32)buddy_pack_file().size()};
            for (int k = 1; k < count; k++) {
                if (!cl[k].ready) continue;
                wanted[k] = cl[k].r.look;
                sizes[k] = cl[k].r.look_bytes;
            }
            looks.room(wanted, sizes, MAX_PLAYERS);
            for (int k = 0; k < MAX_PLAYERS; k++) {
                if (k && k < count) ask_look(looks, wanted[k], LOOK_ASK_EVERY, cl[k].addr);
                const std::vector<u8>* file = looks.file(wanted[k]);
                look[k] = file ? wanted[k] : 0;
                look_bytes[k] = file ? (u32)file->size() : 0;
            }
        }
        // the lobby: every client learns who is in and where to reach them
        if (now - last_lobby > 200) {
            last_lobby = now;
            Lobby lb;
            init_hdr(lb, P_LOBBY);
            lb.count = (u8)count;
            lb.rev = rev;
            lb.p[0].id = host_id;
            memcpy(lb.name[0], my_name, NAME_BYTES);
            lb.pack = pack;
            lb.slots = (u8)cap;
            lb.pack_bytes = (u32)pack_file.size();
            lb.wset = wset;
            lb.wset_bytes = (u32)wset_file.size();
            memcpy(lb.look, look, sizeof look);
            memcpy(lb.look_bytes, look_bytes, sizeof look_bytes);
            lb.moves = moves;
            lb.moves_bytes = (u32)moves_file.size();
            for (int k = 1; k < count; k++) {
                lb.p[k].id = cl[k].id;
                lb.p[k].pub = to_net(cl[k].addr);
                lb.p[k].lan = cl[k].lan;
                memcpy(lb.name[k], cl[k].name, NAME_BYTES);
            }
            lb.choice = own_choice();
            for (int k = 1; k < count; k++) { lb.you = (u8)k; send_to(lb, cl[k].addr); }
            u32 ids[MAX_PLAYERS] = {};
            for (int k = 0; k < count && k < MAX_PLAYERS; k++) ids[k] = lb.p[k].id;
            names_publish(lb.name, count, ids);
        }
        // Start (the waiting room, F9, or TB_NET_START): then a few seconds for the clients to reach each other
        const bool pressed = s_start_req.exchange(false) || (auto_start && count >= auto_start);
        if (pressed && can_start && !start_at) { start_at = now; plog("netplay: starting with %d players\n", count); }
        if (start_at && !can_start) start_at = 0;
        if (start_at) {
            bool all_direct = true, current = true; // current: every READY is about the room as it is now
            for (int a = 1; a < count; a++) {
                if (cl[a].r.rev != rev || cl[a].r.pack != pack || cl[a].r.wset != wset || cl[a].r.moves != moves) current = false;   // ... and has the custom level, the weapon set and the moves
                for (int b = a + 1; b < count; b++)
                    if (!((cl[a].r.direct >> b) & 1) || !((cl[b].r.direct >> a) & 1)) all_direct = false;
            }
            if (now - start_at <= LOOK_WAIT) { // the Buddy packs too, but nobody waits for long for a look
                for (int k = 0; k < count; k++) if (!looks.settled(look[k])) current = false;
                for (int k = 1; k < count; k++) {
                    const Ready& r = cl[k].r;
                    const bool on_its_way = r.look && r.look_bytes && r.look_bytes <= BUDDY_SHARE_MAX && !look[k];
                    if (on_its_way || r.looks != looks_hash(look)) current = false;
                }
            }
            if (current && (all_direct || now - start_at > DIRECT_WAIT)) {
                s_players = count;
                break;
            }
        }
        if (!lobby_wait(10)) { bye_all(); return false; }
    }
    // a room made through the server: if the host chose it (MatchRules.referee, online_referee in the ini; on by
    // default) the server is asked to be the input referee: for 1.2 s at the game's own pace, then for 0.6 s at the server's,
    // for an older one; one without a referee does not answer: the lockstep as before. It is asked often: on a line that loses
    // packets a server that can do it all would else be taken for an older one.
    // TB_NET_REF=1 / 0 (tests): always / never asked
    const char* ref_env = getenv("TB_NET_REF");
    bool ref_on;
    { std::lock_guard<std::mutex> lk(s_pick_mtx); ref_on = s_rules_picked ? s_rules_pick.referee != 0 : g_settings.online_referee; }
    if (ref_env) ref_on = atoi(ref_env) != 0;
    // The battles do not wait for the others' pads, unless the referee's server is too old for that. TB_NET_ROLLBACK=0: they do
    // (test harness)
    const char* rollback_env = getenv("TB_NET_ROLLBACK");
    const bool wants_steps = !rollback_env || atoi(rollback_env) != 0;
    s_ref_want = false;
    s_by_steps = wants_steps;
    if (s_mm.on && s_mm.joined && s_mm.bound && ref_on) {
        s_ref_ok = REF_NONE;
        s_ref_takes_timed = false;
        const u8 asked = (u8)(tbm::REF_KEEP | (wants_steps ? tbm::REF_TIMED_INPUTS : 0));
        const tbm::RefOpenEx at_its_pace = {tbm::REF_OPEN, (u8)s_players, asked};
        const tbm::RefOpenTick at_our_pace = {{tbm::REF_OPEN, (u8)s_players, (u8)(asked | tbm::REF_OWN_TICK)}, GAME_FRAME_US};
        constexpr int A_LOOK_MS = 10, ASK_AGAIN_MS = 100, ASK_OUR_PACE_MS = 1200, GIVE_UP_MS = 1800;
        for (int waited = 0; waited < GIVE_UP_MS && !s_ref_ok; waited += A_LOOK_MS) {
            if (waited % ASK_AGAIN_MS == 0) {
                if (waited < ASK_OUR_PACE_MS) mm_relay(tbm::REF_MEMBER, &at_our_pace, sizeof at_our_pace);
                else mm_relay(tbm::REF_MEMBER, &at_its_pace, sizeof at_its_pace);
            }
            u8 rb[2048];
            sockaddr_in rf;
            while (recv_one(rb, sizeof rb, rf)) {} // the answer is taken on the way in (ref_packet)
            std::this_thread::sleep_for(std::chrono::milliseconds(A_LOOK_MS));
        }
        s_ref_want = s_ref_ok != REF_NONE;
        s_by_steps = wants_steps && (!s_ref_want || s_ref_takes_timed);
        s_ref_frame_us = s_ref_tick_us;
        plog("netplay: input referee: %s\n", s_ref_ok == REF_KEEPS ? "the match server, seats kept" :
             s_ref_want ? "the match server" : "none (no answer)");
        if (s_ref_want) plog("netplay: the input referee's pace: %.2f frames a second%s\n", 1e6 / s_ref_frame_us,
                             s_ref_frame_us == GAME_FRAME_US ? "" : " (an older server: not the game's own)");
    } else if (s_mm.on) plog("netplay: input referee: off (the host's choice)\n");
    plog("netplay: battles %s for the others' pads\n", s_by_steps ? "do not wait" : "wait");
    // matchmaking: the server closes the room (nobody else can join) and keeps relaying
    s_mm.start = s_mm.on;
    s_mm.start_at = now_ms();
    s_mm.last_start = s_mm.start_at - 1000;
    for (int k = 1; k < s_players; k++) if (virt_slot(cl[k].addr) >= 0) s_mm.relayed = true;
    // pairs that cannot reach each other go through the host; the delay covers the slowest pair
    memset(s_relay, 0, sizeof s_relay);
    const u32 worst = slowest_way(cl, s_players);
    int client_delay = 0;
    for (int a = 1; a < s_players; a++) {
        if (cl[a].r.delay > client_delay) client_delay = cl[a].r.delay;
        for (int b = a + 1; b < s_players; b++) {
            const Way way = way_between(cl, a, b);
            if (way.direct) plog("netplay: players %d and %d: direct (ping %u ms)\n", a + 1, b + 1, way.rtt);
            else {
                s_relay[a] |= (u8)(1 << b);
                s_relay[b] |= (u8)(1 << a);
                plog("netplay: players %d and %d: relayed through the host (ping about %u ms)\n", a + 1, b + 1, way.rtt);
            }
        }
    }
    s_delay = std::min<int>(forced_delay > 0 ? forced_delay : client_delay > 0 ? client_delay : delay_for_rtt(worst), MAX_DELAY);
    if (s_delay < std::min<int>(delay_for_rtt(worst), MAX_DELAY))
        plog("netplay: input delay %d (set by hand) is below the %d this ping needs: expect waits\n", s_delay,
             std::min<int>(delay_for_rtt(worst), MAX_DELAY));
    s_slot = 0;
    s_session = s_offered;
    s_session.multitap = s_players >= 3;
    init_hdr(s_start_pkt, P_START);
    s_start_pkt.delay = (u8)s_delay;
    s_start_pkt.players = (u8)s_players;
    s_start_pkt.multitap = s_players >= 3;
    s_start_pkt.rev = rev;
    s_start_pkt.how = (u8)((s_ref_want ? START_REFEREE : 0) | (s_by_steps ? START_BY_STEPS : 0));
    s_start_pkt.ref_frame_us = s_ref_frame_us;
    s_battle = picked;
    if (!s_battle.on) { // no launcher
        s_battle = battle_that_fits(s_players);
        plog("netplay: no battle picked for %d players: map %d\n", s_players, s_battle.map);
    }
    s_battle.cpus = (u8)std::max(0, computers_beside(s_players, s_battle));
    s_session_pack = pack;
    s_start_pkt.pack = pack;
    s_start_pkt.wset = wset;
    s_session_wset = wset_file;
    s_start_pkt.moves = moves;
    s_session_moves = moves_file;
    for (int k = 0; k < MAX_PLAYERS; k++) s_session_look[k] = looks.pack(look[k]);
    if (pack) s_battle.map = (u8)battle_maps::first_custom_row(); // the session's BATTLE SELECT has that level alone, there
    s_start_pkt.battle = battle_bytes(s_battle);
    if (s_battle.on) plog("netplay: the battle from the launcher: type %d, map %d, limit %d, toys %d\n", s_battle.type, s_battle.map, s_battle.limit, s_battle.toys);
    { std::lock_guard<std::mutex> lk(s_pick_mtx); s_rules = s_rules_pick; }
    s_rules.referee = 0; // not a rule of the match: Start.how says it
    s_start_pkt.rules = rules_as_byte(s_rules);
    plog("netplay: the match's rules: radar %d, others' stats %d, orders with the pointer %d\n", s_rules.radar, s_rules.stats, s_rules.orders);
    memcpy(s_start_pkt.relay, s_relay, sizeof s_relay);
    for (int k = 1; k < s_players; k++) {
        s_to[k] = cl[k].addr;
        s_has_to[k] = true;
        s_start_pkt.you = (u8)k;
        send_to(s_start_pkt, cl[k].addr); // repeated when READY comes again, until its first input arrives
    }
    return true;
}

// ---------------------------------------------------------------- client
struct Remote {     // another client, as this one sees it in the lobby
    u32 id;
    sockaddr_in pub, lan;
    bool heard;     // its punches arrive
    bool direct;    // ... and it says ours arrive too
    bool has_addr;
    sockaddr_in addr; // where its punches came from
    u16 rtt;
};

bool join_session(const std::string& target, int forced_delay, u64 disc) {
    std::string hostname = target;
    int port = DEFAULT_PORT;
    sockaddr_in host = {};
    // matchmaking: the host is not known yet, only its addresses in the server's room: LAN, public, its own port at
    // the public address (open when its router forwards it), the address its punches come from (its NAT may give
    // each destination a port of its own), and after RELAY_AFTER its relay. HELLO goes to all of them; the first
    // that answers is the host.
    bool have_host = !s_mm.on;
    sockaddr_in seen = {}; // where the host's punches come from (0: none yet)
    static const bool relay_only = getenv("TB_NET_RELAY") && atoi(getenv("TB_NET_RELAY")) != 0;
    u32 info_at = 0;
    if (s_mm.on) {
        hostname = s_mm.quick ? "the Quick Match host" : std::string("room ") + s_mm.code;
    } else {
        size_t c = target.rfind(':');
        if (c != std::string::npos) { hostname = target.substr(0, c); port = atoi(target.c_str() + c + 1); }
        if (!open_socket(0)) { fail("Cannot open a UDP socket."); return false; }
        addrinfo hints = {}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(hostname.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) {
            fail(("Cannot find host \"" + hostname + "\".").c_str());
            return false;
        }
        memcpy(&host, res->ai_addr, sizeof host);
        freeaddrinfo(res);
    }
    auto candidates = [&](sockaddr_in* out) {
        int n = 0;
        if (!member_present(0)) return 0;
        const u32 now = now_ms();
        if (!info_at) info_at = now;
        const sockaddr_in pub = from_addr4(s_mm.info.m[0].pub), lan = from_addr4(s_mm.info.m[0].lan);
        if (!relay_only) {
            if (lan.sin_addr.s_addr && !same_addr(lan, pub)) out[n++] = lan;
            out[n++] = pub;
            sockaddr_in own = pub;
            own.sin_port = lan.sin_port;
            if (lan.sin_port && !same_addr(own, pub) && !same_addr(own, lan)) out[n++] = own;
            if (seen.sin_addr.s_addr) {
                bool known = false;
                for (int i = 0; i < n; i++) known = known || same_addr(seen, out[i]);
                if (!known) out[n++] = seen;
            }
        }
        if (relay_only || now - info_at >= RELAY_AFTER) out[n++] = virt(0);
        return n;
    };
    const int my_port = bound_port();
    upnp_start(my_port);
    NetAddr my_lan = {0, htons((u_short)my_port)};
    inet_pton(AF_INET, local_ip().c_str(), &my_lan.ip);
    const u32 my_id = (u32)std::random_device{}() | 1;
    s_mm.id = my_id;
    Remote rm[MAX_PLAYERS] = {};
    int slots = MAX_PLAYERS; // the room's size, as the host's Lobby says
    names_publish(nullptr, 0);
    char my_name[NAME_BYTES];
    name_put(my_name, g_settings.nickname);
    int me = 0, count = 0;  // my player index and the lobby's size (0 = no lobby yet)
    u16 lobby_rev = 0;      // the room's revision that LOBBY came with (0: none yet)
    u8 buf[2048];
    sockaddr_in from;
    // hello until 5 welcomes (the ping), then in the room: ready until start
    bool in_room = false;
    int welcomes = 0;
    u32 best = 0xFFFFFFFF, t0 = now_ms(), last_send = 0, last_punch = 0, last_rx = now_ms(), last_hello = 0;
    SessionSettings offered; // by the host, in its WELCOME
    bool started = false;
    // the host's custom level (Lobby.pack): had here already, or coming in chunks
    u64 pack = 0, pack_have = 0;
    std::vector<u8> pack_buf;
    std::vector<bool> pack_got;
    size_t pack_missing = 0;
    u32 pack_last = 0;
    s_rx_pack.clear();
    // the host's weapon set (Lobby.wset), in chunks the same way
    u64 wset = 0, wset_have = 0;
    std::vector<u8> wset_buf;
    std::vector<bool> wset_got;
    size_t wset_missing = 0;
    u32 wset_last = 0;
    s_session_wset.clear();
    // the host's animations that count in the rules (Lobby.moves), needed also without the HD graphics
    BuddyShare moves_share(false);
    u64 moves = 0;
    s_session_moves.clear();
    // the players' Buddy packs (Lobby.look), only when they can be seen here
    const bool see = g_renderer->hd();
    BuddyShare looks(see);
    u64 look[MAX_PLAYERS] = {};
    Start st = {};
    auto send_punch = [&](int j, const sockaddr_in& to, u32 t, u32 t_echo) {
        Punch p;
        init_hdr(p, P_PUNCH);
        p.id = my_id;
        p.slot = (u8)me;
        p.heard = rm[j].heard;
        p.t = t;
        p.t_echo = t_echo;
        send_to(p, to);
    };
    while (!started) {
        const u32 now = now_ms();
        if (!in_room && s_mm.on) set_title("Team Buddies - Connecting to %s...", hostname.c_str());
        else if (!in_room) set_title("Team Buddies - Connecting to %s:%d...", hostname.c_str(), port);
        else set_title("Team Buddies - You are player %d. Waiting for the host to start (%d/%d players)...", me + 1, count ? count : 2,
                       slots);
        publish([&](LobbyInfo& L) { // what this client knows: its own ping to the host, who else is in
            const bool getting = in_room && pack && pack_have != pack && !pack_buf.empty();
            L.stage = !in_room ? LOBBY_CONNECTING : getting ? LOBBY_MAP : LOBBY_WAITING;
            L.host = false;
            L.slots = slots;
            L.quick = s_mm.on && s_mm.quick;
            L.code = s_mm.on && !s_mm.quick ? s_mm.code : "";
            L.address = s_mm.on ? "" : hostname + ":" + std::to_string(port);
            L.count = !in_room ? 0 : count ? count : 2;
            L.me = !in_room ? -1 : me;
            L.percent = getting ? (int)((pack_got.size() - pack_missing) * 100 / pack_got.size()) : 0;
            L.can_start = false;
            for (int k = 0; k < MAX_PLAYERS; k++) {
                L.slot[k] = k >= L.count ? LOBBY_SLOT_EMPTY : k == 0 ? LOBBY_SLOT_READY : k != me ? LOBBY_SLOT_IN
                          : in_room ? LOBBY_SLOT_READY : LOBBY_SLOT_JOINING;
                L.ping[k] = k == me && L.count && best < NO_RTT ? (int)best : -1;
            }
        });
        mm_tick(true);
        if (const char* why = mm_fatal()) {
            fail(why);
            if (have_host) { Hdr bye = {MAGIC, P_BYE}; for (int i = 0; i < 3; i++) send_to(bye, host); }
            return false;
        }
        // a file's chunks are asked for again once the last answer had time to come: 1.5x the ping
        const u32 need_every = best < NO_RTT ? std::clamp<u32>(best * 3 / 2, 60, 1000) : 60;
        // to the host: what it asks for (also the keep-alive). Matchmaking: a HELLO every second after that
        // too, so the host keeps the address this player really uses (it may have seen it at several).
        if ((!in_room && now - last_send > 150) || (s_mm.on && have_host && now - last_hello > 1000)) {
            Hello hi;
            init_hdr(hi, P_HELLO);
            hi.proto = PROTO;
            hi.build = build_id();
            hi.disc = disc;
            hi.t = now;
            hi.id = my_id;
            hi.lan = my_lan;
            memcpy(hi.name, my_name, NAME_BYTES);
            hi.about = my_about();
            sockaddr_in to[5];
            const int n = have_host ? (to[0] = host, 1) : candidates(to);
            for (int i = 0; i < n; i++) send_to(hi, to[i]);
            if (!in_room) last_send = now;
            last_hello = now;
        } else if (in_room && pack && pack_have != pack && pack_missing && now - pack_last > need_every) {
            // the custom level's chunks still missing, from the first of them on
            PackNeed pn;
            init_hdr(pn, P_PACKNEED);
            pn.pack = pack;
            pn.first = 0;
            while (pn.first < pack_got.size() && pack_got[pn.first]) pn.first++;
            for (u32 i = 0; i < 256 && pn.first + i < pack_got.size(); i++)
                if (!pack_got[pn.first + i]) pn.bits[i / 8] |= (u8)(1 << (i % 8));
            send_to(pn, host);
            pack_last = now;
        } else if (in_room && wset && wset_have != wset && wset_missing && now - wset_last > need_every) {
            PackNeed pn;
            init_hdr(pn, P_PACKNEED);
            pn.pack = wset;
            pn.first = 0;
            while (pn.first < wset_got.size() && wset_got[pn.first]) pn.first++;
            for (u32 i = 0; i < 256 && pn.first + i < wset_got.size(); i++)
                if (!wset_got[pn.first + i]) pn.bits[i / 8] |= (u8)(1 << (i % 8));
            send_to(pn, host);
            wset_last = now;
        } else if (in_room && now - last_send > 100) {
            for (u64 hash : look) ask_look(looks, hash, need_every, host);
            ask_look(moves_share, moves, need_every, host);
            Ready r;
            init_hdr(r, P_READY);
            r.pack = pack_have;
            r.wset = wset_have;
            r.moves = s_session_moves.empty() ? 0 : moves;
            r.look = buddy_pack_hash();
            r.look_bytes = (u32)buddy_pack_file().size();
            bool all_settled = true;
            if (see) for (u64 hash : look) all_settled = looks.settled(hash) && all_settled;
            r.looks = all_settled ? looks_hash(look) : 0;
            r.delay = (u8)(forced_delay > 0 ? forced_delay : 0);
            r.rev = lobby_rev;
            r.rtt_host = (u16)(best < NO_RTT ? best : NO_RTT - 1);
            r.rtt_server = s_mm.on ? s_mm.rtt : NO_RTT;
            for (int j = 0; j < MAX_PLAYERS; j++) {
                r.rtt[j] = NO_RTT;
                if (j >= 1 && j < count && j != me && rm[j].direct) { r.direct |= (u8)(1 << j); r.rtt[j] = rm[j].rtt; }
            }
            send_to(r, host);
            last_send = now;
        }
        if (const int w = s_emote_req.exchange(0)) // this machine's quick chat: the host passes it on
            if (have_host && me > 0 && emote_show(me, w, true)) send_to(emote_pkt(me, w), host);
        if (have_host && me > 0) {
            chat_say_next(me);
            chat_send_due([&](const Chat& line, int) { send_to(line, host); });
        }
        // to the other clients: punches to both their addresses, so both NATs open
        if (count && now - last_punch > 100) {
            last_punch = now;
            for (int j = 1; j < count; j++) {
                if (j == me || blocked(me, j)) continue;
                send_punch(j, rm[j].has_addr ? rm[j].addr : rm[j].pub, now, 0);
                if (!rm[j].has_addr && rm[j].lan.sin_addr.s_addr && !same_addr(rm[j].lan, rm[j].pub)) send_punch(j, rm[j].lan, now, 0);
                sockaddr_in own = rm[j].pub; // its own port at its public address: open when its router forwards it
                own.sin_port = rm[j].lan.sin_port;
                if (!rm[j].has_addr && own.sin_port && !same_addr(own, rm[j].pub) && !same_addr(own, rm[j].lan)) send_punch(j, own, now, 0);
            }
        }
        while (int n = recv_one(buf, sizeof buf, from)) {
            const u8 type = buf[4];
            if (type == P_PUNCH && n < (int)sizeof(Punch)) { // the host's (no slot): it opens the way, and says from where
                if (!have_host && !relay_only && member_present(0) && virt_slot(from) < 0 && !same_addr(from, seen)) {
                    const sockaddr_in pub = from_addr4(s_mm.info.m[0].pub), lan = from_addr4(s_mm.info.m[0].lan);
                    if (from.sin_addr.s_addr == pub.sin_addr.s_addr || from.sin_addr.s_addr == lan.sin_addr.s_addr) {
                        seen = from;
                        plog("netplay: the host's punches come from %s\n", addr_str(from).c_str());
                    }
                }
                continue;
            }
            if (type == P_PUNCH) {
                Punch p = read_pkt<Punch>(buf, n);
                int j = p.slot;
                if (j < 1 || j >= count || j == me || rm[j].id != p.id || blocked(me, j)) continue;
                if (!rm[j].has_addr) plog("netplay: player %d answers at %s\n", j + 1, addr_str(from).c_str());
                rm[j].heard = rm[j].has_addr = true;
                rm[j].addr = from;
                if (p.heard && !rm[j].direct) { rm[j].direct = true; plog("netplay: player %d reached directly\n", j + 1); }
                if (p.t) send_punch(j, from, 0, p.t); // answer at once: the ping
                if (p.t_echo) {
                    u32 rtt = now_ms() - p.t_echo;
                    if (rtt < rm[j].rtt) rm[j].rtt = (u16)rtt;
                }
                continue;
            }
            if (!have_host && (type == P_WELCOME || type == P_REJECT)) {
                sockaddr_in to[5];
                const int nc = candidates(to);
                // a direct answer may come from another port of an address that was tried (the host's NAT gives each
                // destination a port of its own): that port is the one to use
                for (int i = 0; i < nc && !have_host; i++)
                    if (same_addr(from, to[i]) || (virt_slot(to[i]) < 0 && virt_slot(from) < 0 && from.sin_addr.s_addr == to[i].sin_addr.s_addr)) {
                        host = from;
                        have_host = true;
                        plog("netplay: the host answers at %s\n", addr_str(from).c_str());
                    }
            }
            if (!have_host || !same_addr(from, host)) continue;
            last_rx = now;
            if (type == P_EMOTE) {
                const Emote e = read_pkt<Emote>(buf, n);
                if (e.player != me) emote_show(e.player, e.what);
                continue;
            }
            if (type == P_CHAT) {
                const Chat c = read_pkt<Chat>(buf, n);
                if (c.player != me) chat_came(c, c.player, false);
                continue;
            }
            if (type == P_REJECT) {
                Reject r = read_pkt<Reject>(buf, n);
                r.reason[sizeof r.reason - 1] = 0;
                fail(r.about.proto ? tbm::about_mismatch(my_about(), tbm::about_clean(r.about), r.same).c_str() : r.reason);
                return false;
            }
            if (type == P_BYE) { fail("The host closed the game."); return false; }
            if (type == P_WELCOME && n >= (int)sizeof(Welcome)) {
                Welcome w = read_pkt<Welcome>(buf, n);
                u32 rtt = now_ms() - w.t_echo;
                if (rtt < best) best = rtt;
                offered = {w.widescreen != 0, false, w.analog != 0, battle_options_kept(w.battle)};
                if (!welcomes) { me = w.slot; plog("netplay: joined as player %d\n", me + 1); }
                if (!in_room && ++welcomes >= 5) {
                    in_room = true;
                    last_send = 0;
                    plog("netplay: connected, ping %u ms\n", best);
                }
                if (!in_room) last_send = 0; // next ping right away
            } else if (type == P_PACKNEED && n >= (int)sizeof(PackNeed)) { // the host asks for this machine's Buddy pack
                const PackNeed pn = read_pkt<PackNeed>(buf, n);
                if (buddy_pack_hash() && pn.pack == buddy_pack_hash()) send_chunks(buddy_pack_file(), pn, host);
            } else if (type == P_PACK && n >= (int)sizeof(PackChunk)) {
                const PackChunk c = read_pkt<PackChunk>(buf, n);
                if (moves && c.pack == moves) { // of the host's animations that count in the rules
                    moves_share.chunk(c.pack, c.index, c.data, c.len);
                    const std::vector<u8>* file = moves_share.file(moves);
                    std::string err;
                    if (!file || !s_session_moves.empty()) continue;
                    if (!buddy_rules_ok(*file, err)) { // checked here: a session without them would drift apart
                        plog("netplay: the host's animations are refused: %s\n", err.c_str());
                        fail("The host's animations are damaged or not ones this version reads.");
                        return false;
                    }
                    s_session_moves = *file;
                    continue;
                }
                if (std::find(std::begin(look), std::end(look), c.pack) != std::end(look)) { // of a player's Buddy pack
                    looks.chunk(c.pack, c.index, c.data, c.len);
                    continue;
                }
                if (wset && c.pack == wset) { // a chunk of the host's weapon set
                    if (wset_have == wset || c.index >= wset_got.size() || wset_got[c.index]) continue;
                    const size_t at = (size_t)c.index * CHUNK;
                    if (c.len > CHUNK || at + c.len > wset_buf.size()) continue;
                    memcpy(&wset_buf[at], c.data, c.len);
                    wset_got[c.index] = true;
                    if (--wset_missing) continue;
                    std::string err;
                    if (fnv(wset_buf.data(), wset_buf.size()) != wset) { // damaged on the way: again
                        std::fill(wset_got.begin(), wset_got.end(), false);
                        wset_missing = wset_got.size();
                    } else if (!weapon_set_numbers_ok(wset_buf, err)) { // checked here: a session without it would drift apart
                        plog("netplay: the host's weapon set is refused: %s\n", err.c_str());
                        fail("The host's weapon set is damaged or not one this version reads.");
                        return false;
                    } else {
                        wset_have = wset;
                        s_session_wset = wset_buf;
                        room_set(wset_buf);
                        plog("netplay: the host's weapon set is here (%zu bytes)\n", wset_buf.size());
                    }
                    continue;
                }
                if (!pack || c.pack != pack || pack_have == pack || c.index >= pack_got.size() || pack_got[c.index]) continue;
                const size_t at = (size_t)c.index * CHUNK;
                if (c.len > CHUNK || at + c.len > pack_buf.size()) continue;
                memcpy(&pack_buf[at], c.data, c.len);
                pack_got[c.index] = true;
                if (--pack_missing) continue;
                if (fnv(pack_buf.data(), pack_buf.size()) == pack) {
                    tbmap::Map m;   // checked here, in the waiting room: a session without it would drift apart
                    std::string err;
                    if (!tbmap::parse(pack_buf, "(from the host)", m, err)) {
                        plog("netplay: the host's custom level is refused: %s\n", err.c_str());
                        fail("The host's custom level is damaged or not safe to load.");
                        return false;
                    }
                    pack_have = pack;
                    s_rx_pack = pack_buf;
                    plog("netplay: the host's custom level is here (%zu bytes)\n", pack_buf.size());
                } else { // damaged on the way: again
                    plog("netplay: the host's custom level came damaged: asking again\n");
                    std::fill(pack_got.begin(), pack_got.end(), false);
                    pack_missing = pack_got.size();
                }
            } else if (type == P_LOBBY) {
                Lobby lb = read_pkt<Lobby>(buf, n);
                if (lb.pack != pack) { // the host's custom level: here already, or to get
                    pack = lb.pack;
                    pack_have = 0;
                    pack_buf.clear();
                    pack_got.clear();
                    pack_missing = 0;
                    s_rx_pack.clear();
                    if (pack && custom_levels::with_hash(pack) != custom_levels::NONE) pack_have = pack;
                    else if (pack && lb.pack_bytes && lb.pack_bytes <= tbmap::MAX_PACKAGE_BYTES) {
                        pack_buf.assign(lb.pack_bytes, 0);
                        pack_got.assign((lb.pack_bytes + CHUNK - 1) / CHUNK, false);
                        pack_missing = pack_got.size();
                        plog("netplay: the host's battle is on a custom level this machine lacks: getting it (%u bytes)\n", lb.pack_bytes);
                    }
                }
                if (lb.wset != wset) { // the host's weapon set: to get
                    wset = lb.wset;
                    wset_have = 0;
                    wset_buf.clear();
                    wset_got.clear();
                    wset_missing = 0;
                    s_session_wset.clear();
                    room_set({});
                    if (wset && lb.wset_bytes && lb.wset_bytes <= WEAPON_SET_MAX_NUMBERS) {
                        wset_buf.assign(lb.wset_bytes, 0);
                        wset_got.assign((lb.wset_bytes + CHUNK - 1) / CHUNK, false);
                        wset_missing = wset_got.size();
                        plog("netplay: the host plays with a weapon set: getting it (%u bytes)\n", lb.wset_bytes);
                    }
                }
                if (lb.moves != moves) { // the host's animations that count in the rules: to get
                    moves = lb.moves;
                    const u32 moves_bytes = lb.moves_bytes;
                    s_session_moves.clear();
                    moves_share.room(&moves, &moves_bytes, 1);
                    if (moves) plog("netplay: the host's pack has animations that count in the rules: getting them (%u bytes)\n", moves_bytes);
                }
                if (lb.count < 1 || lb.count > MAX_PLAYERS || lb.you < 1 || lb.you >= lb.count) continue;
                slots = std::clamp<int>(lb.slots, lb.count, MAX_PLAYERS);
                if (lobby_rev && (s16)(u16)(lb.rev - lobby_rev) < 0) continue; // overtaken by a newer one on the way
                lobby_rev = lb.rev;
                memcpy(look, lb.look, sizeof look);
                if (see) {
                    u32 look_bytes[MAX_PLAYERS];
                    memcpy(look_bytes, lb.look_bytes, sizeof look_bytes);
                    looks.room(look, look_bytes, MAX_PLAYERS);
                }
                {
                    std::lock_guard<std::mutex> lk(s_pick_mtx);
                    s_room_choice = lb.choice;
                }
                if (lb.you != me) plog("netplay: you are player %d now\n", lb.you + 1);
                me = lb.you;
                count = lb.count;
                for (int k = 0; k < count; k++) name_put(lb.name[k], lb.name[k], sizeof lb.name[k]);
                u32 ids[MAX_PLAYERS] = {};
                for (int k = 0; k < count && k < MAX_PLAYERS; k++) ids[k] = lb.p[k].id;
                names_publish(lb.name, count, ids);
                for (int j = 1; j < MAX_PLAYERS; j++) {
                    if (j >= count || lb.p[j].id != rm[j].id) { rm[j] = {}; rm[j].rtt = NO_RTT; }
                    if (j >= count || j == me) continue;
                    rm[j].id = lb.p[j].id;
                    rm[j].pub = from_net(lb.p[j].pub);
                    rm[j].lan = from_net(lb.p[j].lan);
                    // the host reaches that player through the server's relay: try its real addresses from the room
                    // first (without them the punches go through the relay too, which also works)
                    const int vs = virt_slot(rm[j].pub);
                    if (vs >= 0 && vs != s_mm.slot && member_present(vs)) {
                        rm[j].pub = from_addr4(s_mm.info.m[vs].pub);
                        const sockaddr_in ml = from_addr4(s_mm.info.m[vs].lan);
                        if (ml.sin_addr.s_addr) rm[j].lan = ml;
                    }
                }
            } else if (type == P_START && n >= (int)sizeof(Start) && in_room) {
                // a copy first: the same batch may hold another START, a broken one too; taken only for the room
                // this machine knows, as the player it is there
                const Start got = read_pkt<Start>(buf, n);
                if (!started && lobby_rev && got.rev == lobby_rev && got.you == me && got.players == count &&
                    got.players >= 2 && got.players <= MAX_PLAYERS && got.you >= 1 && got.you < got.players &&
                    got.delay >= 1 && got.delay <= MAX_DELAY) { st = got; started = true; }
            }
        }
        if (!in_room && !welcomes && s_mm.on) {
            // the relay is tried last: give it the same time as a direct connection
            if (!info_at && now - t0 > PEER_TIMEOUT) { fail("The matchmaking server stopped answering. Try again."); return false; }
            // a fresh reading: info_at was taken after `now`, a tick later in some loops (now - info_at wrapped around)
            if (info_at && now_ms() - info_at > RELAY_AFTER + PEER_TIMEOUT) {
                fail("No answer from the host of the room, not even through the matchmaking server.");
                return false;
            }
        } else if (!in_room && !welcomes && now - t0 > PEER_TIMEOUT) {
            fail("No answer from the host. Check the address, that the host is waiting, and the host's port forward / firewall.");
            return false;
        }
        if (welcomes && now - last_rx > PEER_TIMEOUT) { fail("The host stopped responding."); return false; }
        if (!started && !lobby_wait(2)) {
            Hdr bye = {MAGIC, P_BYE};
            if (have_host) for (int i = 0; i < 3; i++) send_to(bye, host);
            return false;
        }
    }
    s_players = st.players;
    s_slot = st.you;
    memcpy(s_relay, st.relay, sizeof s_relay);
    s_delay = st.delay;
    s_ref_want = (st.how & START_REFEREE) != 0;
    s_by_steps = (st.how & START_BY_STEPS) != 0;
    s_ref_frame_us = std::clamp(st.ref_frame_us, tbm::REF_TICK_LEAST_US, tbm::REF_TICK_MOST_US);
    s_battle = battle_from(st.battle);
    s_session_pack = st.pack;
    for (int k = 0; k < MAX_PLAYERS; k++) s_session_look[k] = looks.pack(look[k]);
    if (!st.wset || fnv(s_session_wset.data(), s_session_wset.size()) != st.wset) s_session_wset.clear();   // START came only once it was here
    if (st.moves != moves) s_session_moves.clear(); // the same
    if (st.pack) plog("netplay: the battle is on the host's custom level\n");
    if (s_battle.on) plog("netplay: the host's battle: type %d, map %d, limit %d, toys %d\n", s_battle.type, s_battle.map, s_battle.limit, s_battle.toys);
    s_rules = rules_from_byte(st.rules);
    s_rules.referee = 0;
    plog("netplay: the host's rules: radar %d, others' stats %d, orders with the pointer %d\n", s_rules.radar, s_rules.stats, s_rules.orders);
    s_to[0] = host;
    s_has_to[0] = true;
    for (int j = 1; j < s_players; j++) {
        if (j == s_slot || relayed(s_slot, j)) continue;
        s_to[j] = rm[j].has_addr ? rm[j].addr : rm[j].pub;
        s_has_to[j] = true;
        s_alt[j][0] = rm[j].pub;
        s_alt[j][1] = rm[j].lan;
        // TB_NET_SPLIT (test harness): the two of a pair settle on different addresses for each other
        static const bool split = getenv("TB_NET_SPLIT") != nullptr;
        if (split && rm[j].lan.sin_addr.s_addr && !same_addr(rm[j].lan, rm[j].pub)) s_to[j] = j > s_slot ? rm[j].pub : rm[j].lan;
    }
    for (int j = 1; j < s_players; j++)
        if (j != s_slot) plog("netplay: player %d: %s\n", j + 1, relayed(s_slot, j) ? "relayed through the host" : addr_str(s_to[j]).c_str());
    for (int j = 0; j < s_players; j++) if (s_has_to[j] && virt_slot(s_to[j]) >= 0) s_mm.relayed = true;
    s_session = offered;
    s_session.multitap = st.multitap != 0;
    return true;
}

// ---------------------------------------------------------------- matchmaking
enum { M_HOST = 1, M_JOIN, M_QUICK, M_ROOM, M_CODE, M_REJOIN };

// --quick / --room / --code: the server puts this machine in a room; the room's member 0 hosts, the others join it
bool match_session(int mode, const std::string& code, const std::string& server, int port, int delay, u64 disc) {
    // --room still works without the server: an ordinary host (its players join by address)
    auto host_without = [&](const char* why) {
        plog("netplay: %s; hosting without a room code\n", why);
        s_mm = {};
        s_host_note = why;
        return host_session(port, delay, disc);
    };
    std::string name = server;
    int sport = tbm::DEFAULT_PORT;
    const size_t c = server.rfind(':');
    if (c != std::string::npos) { name = server.substr(0, c); sport = atoi(server.c_str() + c + 1); }
    if (name.empty() || sport <= 0 || sport > 65535) {
        if (mode == M_ROOM) return host_without("no matchmaking server is set");
        fail("Quick Match and room codes need a matchmaking server: set match_server in teambuddies.ini.");
        return false;
    }
    // the port players may have forwarded; another copy on this PC has it already: any port
    if (!open_socket(mode == M_CODE ? 0 : port)) {
        close_socket();
        if (!open_socket(0)) { fail("Cannot open a UDP socket."); return false; }
    }
    addrinfo hints = {}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name.c_str(), std::to_string(sport).c_str(), &hints, &res) != 0 || !res) {
        if (mode == M_ROOM) return host_without("the matchmaking server's name was not found");
        fail(("Cannot find the matchmaking server \"" + name + "\".").c_str());
        return false;
    }
    s_mm = {};
    s_mm.on = true;
    s_mm.quick = mode == M_QUICK;
    memcpy(&s_mm.server, res->ai_addr, sizeof s_mm.server);
    freeaddrinfo(res);
    std::random_device rd;
    s_mm.ticket = ((u64)rd() << 32 | rd()) | 1;
    s_mm.lan.port = htons((u_short)bound_port());
    inet_pton(AF_INET, local_ip().c_str(), &s_mm.lan.ip);
    tbm::Find f;
    mm_hdr(f, tbm::T_FIND);
    f.ticket = s_mm.ticket;
    f.mode = mode == M_QUICK ? tbm::MODE_QUICK
           : mode == M_ROOM ? (s_listed ? tbm::MODE_PUBLIC : tbm::MODE_CREATE) : tbm::MODE_JOIN;
    if (mode == M_CODE) memcpy(f.code, code.data(), code.size() < (size_t)tbm::CODE_LEN ? code.size() : (size_t)tbm::CODE_LEN);
    f.build = build_id();
    f.disc = disc;
    f.lan = s_mm.lan;
    set_title("Team Buddies - %s: asking the matchmaking server...", mode == M_QUICK ? "Quick Match" : mode == M_ROOM ? "New room" : code.c_str());
    publish([&](LobbyInfo& L) {
        L.stage = LOBBY_SEARCHING;
        L.host = mode == M_ROOM;
        L.quick = mode == M_QUICK;
        L.code = mode == M_CODE ? code : "";
    });
    const u32 t0 = now_ms();
    u32 last = 0;
    u8 buf[2048];
    sockaddr_in from;
    while (!s_mm.joined) {
        const u32 now = now_ms();
        if (now - last >= 500 || f.cookie != s_mm.cookie) { // at once with the cookie it asked for
            f.cookie = s_mm.cookie;
            mm_raw(&f, sizeof f);
            last = now;
        }
        while (recv_one(buf, sizeof buf, from)) {} // the server's answers are handled on the way; nobody else knows us yet
        if (const char* why = mm_fatal()) {
            if (mode != M_ROOM) { fail(why); return false; }
            plog("netplay: %s\n", why);
            return host_without("the matchmaking server refused");
        }
        if (now - t0 > FIND_WAIT) {
            if (mode == M_ROOM) return host_without("the matchmaking server did not answer");
            fail("The matchmaking server does not answer. Try again later, or host / join by address.");
            return false;
        }
        if (!lobby_wait(20)) return false;
    }
    plog("netplay: room %s (%s), member %d\n", s_mm.code, s_mm.quick ? "Quick Match" : "code", s_mm.slot);
    s_host_note.clear();
    return s_mm.slot == 0 ? host_session(port, delay, disc) : join_session("", delay, disc);
}

// ---------------------------------------------------------------- back to the match after the game was closed
// A session with kept seats is written to a file when it begins and the file goes when it ends or the player leaves.
// A game that was closed otherwise (a crash, a power cut) finds it there: started with --rejoin, it takes its seat in
// the room back, begins the session as it did the first time, goes to the battle the others are in and gets their
// match (REF_SYNC, below).
const u32 REJOIN_EVERY_MS = 500;              // the server is asked for the seat this often
const u32 SAVED_SESSION_TOUCH_MS = 60000;
const size_t SAVED_SESSION_MOST = 64u << 20;  // more than a weapon set and a Buddy pack's moves take

std::string saved_session_path() { return g_ini_path + ".match"; }

// what it finds: false: the session is of another version of the game, or of other data, and the rest of it is not read
bool saved_session_snap(Snap& s) {
    s.section("SESS");
    u64 build = build_id(), disc = s_disc;
    s.value(build);
    s.value(disc);
    if (s.ok && (build != build_id() || disc != s_disc)) return false;
    s.section("ROOM");
    s.value(s_mm.server);
    s.value(s_mm.ticket);
    s.value(s_mm.room);
    s.value(s_mm.slot);
    s.value(s_mm.key);
    s.value(s_mm.code);
    s.value(s_mm.quick);
    s.value(s_mm.id);
    s.section("PLAY");
    s.value(s_slot);
    s.value(s_players);
    s.value(s_delay);
    s.value(s_names);
    s.value(s_regs);
    s.value(s_devices);
    s.value(s_battle);
    s.value(s_rules);
    s.value(s_session);
    s.value(s_session_pack);
    s.value(s_by_steps);
    s.value(s_ref_frame_us);
    s.list(s_session_wset);
    s.list(s_session_moves);
    return true;
}

void save_session() {
    std::vector<u8> bytes;
    Snap s(bytes, false);
    saved_session_snap(s);
    bytes = pack_bytes(bytes);
    const std::string path = saved_session_path(), part = path + ".part";
    FILE* f = fopen(part.c_str(), "wb");
    const bool written = f && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) fclose(f);
    if (!written || !file_move(part, path)) plog("netplay: the session could not be saved: no way back if the game is closed\n");
}

// The file's time says that the match still went on: the launcher asks about a recent one only (app.cpp, back_ask_look).
void touch_saved_session() {
    static u32 touched_at = 0;
    if (now_ms() - touched_at < SAVED_SESSION_TOUCH_MS) return;
    touched_at = now_ms();
    std::error_code none;
    std::filesystem::last_write_time(saved_session_path(), std::filesystem::file_time_type::clock::now(), none);
}

void forget_saved_session() {
    if (file_exists(saved_session_path())) file_delete(saved_session_path());
}

// nullptr: it is read; else why there is no going back to it
const char* load_session() {
    const char* const none = "There is no match to go back to.";
    FILE* f = fopen(saved_session_path().c_str(), "rb");
    if (!f) return none;
    std::vector<u8> packed, bytes;
    u8 part[4096];
    while (const size_t n = fread(part, 1, sizeof part, f)) packed.insert(packed.end(), part, part + n);
    fclose(f);
    if (!unpack_bytes(packed, bytes, SAVED_SESSION_MOST)) return none;
    Snap s(bytes, true);
    if (!saved_session_snap(s)) return "That match was played with another version of the game: you can't go back to it.";
    return s.ok && s_players >= 2 && s_players <= MAX_PLAYERS && s_slot >= 0 && s_slot < s_players ? nullptr : none;
}

// The lobby thread of --rejoin: the seat in the room, and with it all a session needs to begin.
bool rejoin_session() {
    s_mm = {};
    if (const char* why = load_session()) {
        forget_saved_session();
        fail(why);
        return false;
    }
    if (!open_socket(0)) { fail("Cannot open a UDP socket."); return false; }
    s_mm.on = true;
    std::random_device random;
    tbm::Rejoin ask;
    mm_hdr(ask, tbm::T_REJOIN);
    ask.ticket = s_mm.ticket;
    ask.room = s_mm.room;
    ask.slot = s_mm.slot;
    ask.nonce = ((u64)random() << 32 | random()) | 1;
    const u32 began = now_ms();
    u32 asked = began - REJOIN_EVERY_MS;
    u8 buf[2048];
    sockaddr_in from;
    while (!s_mm.joined) {
        const u32 now = now_ms();
        if (now - asked >= REJOIN_EVERY_MS || ask.cookie != s_mm.cookie) { // at once with the cookie it asked for
            ask.cookie = s_mm.cookie;
            ask.mac = 0;
            const u64 mac = tbm::packet_mac(s_mm.key, &ask, sizeof ask, offsetof(tbm::Rejoin, mac));
            ask.mac = mac;
            mm_raw(&ask, sizeof ask);
            asked = now;
        }
        while (recv_one(buf, sizeof buf, from)) {} // the answer is taken on the way in (mm_packet)
        if (s_mm.error == tbm::ERR_NOT_MEMBER) {
            forget_saved_session();
            fail("The match is over, or your place in it is gone.");
            return false;
        }
        if (now - began > FIND_WAIT) { fail("The matchmaking server stopped answering. Try again."); return false; }
        if (!lobby_wait(20)) return false;
    }
    plog("netplay: back in room %s as player %d of %d\n", s_mm.code, s_slot + 1, s_players);
    s_ref_want = s_returned = true;
    for (int& look : s_session_look) look = BUDDY_PACK_NONE; // the others' packs went round in the waiting room only
    return true;
}

// ---------------------------------------------------------------- per frame
void store(int slot, u32 frame, const NetInput& in) {
    s_in[slot][frame % RING] = in;
    s_in_frame[slot][frame % RING] = frame;
    s_in_at[slot][frame % RING] = now_us();
}
bool have_input(int slot, u32 frame) { return s_in_frame[slot][frame % RING] == frame; }

bool dropped(int j) { return (s_drop >> j) & 1; }
bool gone(int j) { return (s_gone >> j) & 1; }

// ---- what is played, told to the server for the project's own statistics (BATTLE): nothing of the game depends on it
struct BattleTold {
    u32 begin = 0;              // the session's frame it began at
    tbm::BattleSeen seen = {};  // state BATTLE_NONE until the first one
    int told = 0;               // how many times since it last changed
};
BattleTold s_told;

tbm::BattleSeen battle_that_begins() {
    tbm::BattleSeen b = {};
    b.state = tbm::BATTLE_RUNS;
    b.type = (u8)setup::battle_type(MATCH_SETUP);
    const u32 map = setup::chosen_map(MATCH_SETUP);
    const tbmap::Map* const level = battle_maps::custom_level(map);
    b.map = level ? tbm::MAP_CUSTOM : (u8)map;
    if (level) memcpy(b.level, level->id.data(), std::min(level->id.size(), sizeof b.level));
    for (int j = 0; j < s_players; j++) b.players += !gone(j);
    b.computers = (u8)std::max(0, (int)setup::teams(MATCH_SETUP) - s_players);   // teams_in_battle counts the map's empty bases too
    return b;
}
void battle_look() { // where the battle is, from the game's own state
    if (s_warp) return;
    tbm::BattleSeen& b = s_told.seen;
    const bool in_battle = online_battle_running(), was_running = b.state == tbm::BATTLE_RUNS;
    if (was_running && (!in_battle || battle_over())) b.state = in_battle ? tbm::BATTLE_PLAYED : tbm::BATTLE_CUT;
    else if (!was_running && in_battle && !battle_over()) {
        b = battle_that_begins();
        s_told.begin = s_frame;
        plog("netplay: battle: type %d, map %d%s%s, %d players, %d computers\n", b.type, b.map, b.level[0] ? " " : "",
             std::string(b.level, strnlen(b.level, sizeof b.level)).c_str(), b.players, b.computers);
    } else return;
    s_told.told = 0;
}
// One player tells it, the first still in: every 10 s, in the menus too (it keeps the room of a match without the
// server's referee), and a few times at once when it changes, in case one is lost.
void battle_tell() {
    if (!s_mm.on || !s_mm.joined) return;
    for (int j = 0; j < s_slot; j++) if (!gone(j)) return;
    const u32 now = now_ms();
    if (now - s_mm.last_battle < (s_told.told < 3 ? 500u : 10000u)) return;
    s_mm.last_battle = now;
    s_told.told++;
    tbm::BattleReq q;
    mm_hdr(q, tbm::T_BATTLE);
    q.ticket = s_mm.ticket;
    q.cookie = s_mm.cookie;
    q.room = s_mm.room;
    q.slot = s_mm.slot;
    q.begin = s_told.begin;
    q.battle = s_told.seen;
    mm_sign(q);
    mm_raw(&q, sizeof q);
}

// the first frame, from the current one on, that player k's input is not here for (a gone player: its last at most)
u32 known_upto(int k) {
    u32 f = s_frame;
    const u32 end = gone(k) ? s_from[k] : s_frame + RING / 2;
    while (f < end && have_input(k, f)) f++;
    return f < end ? f : end;
}

// an input packet as it travels: without the places of the inputs it does not carry
int input_bytes(int count) { return (int)(offsetof(InputPkt, in) + count * sizeof(NetInput)); }
void send_input(const InputPkt& p, const sockaddr_in& to) { send_raw(&p, input_bytes(p.count), to); }

// a dropped player's inputs up to frame `end` (not included), as many as a packet holds, to one machine
void pass_on(int k, u32 end, const sockaddr_in& to) {
    u32 first = end;
    while (first > 0 && end - first < (u32)IN_MAX && have_input(k, first - 1)) first--;
    if (first == end) return;
    InputPkt p;
    init_hdr(p, P_INPUT);
    p.slot = (u8)k;
    p.first = first;
    p.count = (u8)(end - first);
    for (u32 f = first; f < end; f++) p.in[f - first] = s_in[k][f % RING];
    send_input(p, to);
}

// players as the log names them: "3", "2+4+5+6", "nobody"
std::string who(u8 m) {
    std::string s;
    for (int j = 0; j < MAX_PLAYERS; j++)
        if ((m >> j) & 1) {
            if (!s.empty()) s += '+';
            s += (char)('1' + j);
        }
    return s.empty() ? "nobody" : s;
}

// to every player this machine reaches directly (relayed ones get it from the host)
// ---- the ping chip: display only
const sockaddr_in& ping_route(int j) { return relayed(s_slot, j) ? s_to[0] : s_to[j]; }

void ping_publish(u32 now) { // the chip's copy: the middle one of the last round trips of each player
    {
        u8 out = 0;
        for (int j = 0; j < s_players; j++) if (dropped(j) || gone(j)) out |= (u8)(1 << j);
        std::lock_guard<std::mutex> lock(s_ping_mtx);
        s_out_info = out;
    }
    PingInfo info;
    info.players = s_players;
    info.me = s_slot;
    if (s_ref.on) { // with a referee: every player's round trip to the server, this machine's own too
        info.me = -1;
        for (int j = 0; j < s_players; j++) {
            if (gone(j)) continue;
            const u32 v = j == s_slot ? s_ref.rtt : s_ref.rtts[j];
            info.ms[j] = v == 0xFFFF ? -1 : (int)v;
            info.via[j] = 2;
            info.stall[j] = s_stall_at[j] && now - s_stall_at[j] < STALL_SHOWN;
            info.there[j] = true;
        }
        std::lock_guard<std::mutex> lock(s_ping_mtx);
        s_ping_info = info;
        return;
    }
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || dropped(j)) continue;
        const int n = (int)std::min<u32>(s_ping_n[j], PING_KEPT);
        if (n) {
            u16 v[PING_KEPT];
            std::copy(s_ping_hist[j], s_ping_hist[j] + n, v);
            std::sort(v, v + n);
            info.ms[j] = v[n / 2];
        }
        info.via[j] = relayed(s_slot, j) ? 1 : s_has_to[j] && virt_slot(s_to[j]) >= 0 ? 2 : 0;
        info.stall[j] = s_stall_at[j] && now - s_stall_at[j] < STALL_SHOWN;
        info.there[j] = s_ping_n[j] != 0 || s_ping_asked[j] < PING_SILENT; // never answered: an older build
    }
    std::lock_guard<std::mutex> lock(s_ping_mtx);
    s_ping_info = info;
}

// The host, between the battles of a session: what it picks, to the others (Choice)
void choice_send() {
    static HostChoice s_said;
    static u32 s_said_at;
    if (s_slot != 0 || !session_between_battles()) return;
    const u32 now = now_ms();
    Choice c;
    init_hdr(c, P_CHOICE);
    c.choice = own_choice();
    if (memcmp(&c.choice, &s_said, sizeof s_said) == 0 && now - s_said_at < CHOICE_AGAIN) return;
    s_said = c.choice;
    s_said_at = now;
    for (int j = 1; j < s_players; j++) if (!dropped(j)) send_to(c, s_to[j]);
}

void ping_send() { // once a second: asks every other player
    const u32 now = now_ms();
    if (now - s_ping_at < PING_EVERY) return;
    s_ping_at = now;
    if (s_ref.on) { ping_publish(now); return; } // nobody to ask: the referee passes the numbers on
    Ping p;
    init_hdr(p, P_PING);
    p.from = (u8)s_slot;
    p.t = now ? now : 1;
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || dropped(j) || !s_has_to[relayed(s_slot, j) ? 0 : j]) continue;
        p.to = (u8)j;
        send_to(p, ping_route(j));
        if (s_ping_asked[j] < PING_SILENT) s_ping_asked[j]++;
    }
    ping_publish(now);
}

void ping_got(int k, const Ping& p) { // from player k's address
    if (p.from >= s_players || p.to >= s_players || p.from == s_slot || dropped(p.from)) return;
    if (p.to != s_slot) { // the host passes it on, for a pair that only reaches each other through it
        if (s_slot == 0 && p.from == k && p.to != k && !dropped(p.to) && s_has_to[p.to]) send_to(p, s_to[p.to]);
        return;
    }
    if (p.from != k && k != 0) return; // only the host passes on
    if (p.t) { // asked: answered at once
        Ping a;
        init_hdr(a, P_PING);
        a.from = (u8)s_slot;
        a.to = p.from;
        a.t_echo = p.t;
        send_to(a, ping_route(p.from));
        return;
    }
    const u32 rtt = now_ms() - p.t_echo;
    if (rtt > 5000) return;
    s_ping_hist[p.from][s_ping_n[p.from]++ % PING_KEPT] = (u16)rtt;
}

void send_inputs() {
    s_sent_at = now_ms();
    ping_send();
    InputPkt p;
    init_hdr(p, P_INPUT);
    p.slot = (u8)s_slot;
    u32 last = s_local_upto;
    u32 lacked = last;      // the first frame that somebody lacks (the newest goes in any case)
    for (int j = 0; j < s_players; j++) if (j != s_slot && !dropped(j)) lacked = std::min(lacked, s_has_mine[j]);
    const u32 first = std::max(lacked, last >= (u32)IN_MAX - 1 ? last - (IN_MAX - 1) : 0);
    p.first = first;
    p.count = (u8)(last - first + 1);
    for (u32 f = first; f <= last; f++) p.in[f - first] = s_in[s_slot][f % RING];
    p.hash_frame = s_last_hash_frame;
    p.hash = s_last_hash_frame ? s_my_hash[(s_last_hash_frame / HASH_EVERY) % 64] : 0;
    p.drop = s_drop;
    if (s_slot == 0) {
        p.gone = s_gone;
        p.left = s_left;
        for (int k = 1; k < s_players; k++) if (gone(k)) p.from[k] = s_from[k];
    } else {
        p.deaf = s_deaf;
        if (s_deaf != s_deaf_told) {
            plog("netplay: frame %u: tells the host it does not hear %s (was %s)\n", s_frame, who(s_deaf).c_str(),
                 who(s_deaf_told).c_str());
            s_deaf_told = s_deaf;
        }
        for (int k = 1; k < s_players; k++) if (dropped(k)) p.from[k] = known_upto(k);
    }
    for (int j = 0; j < MAX_PLAYERS; j++) {
        const bool counts = j < s_players && j != s_slot && !dropped(j);
        p.hand[j] = counts && s_hand_set ? (s16)(s_hand[j] / 256) : HAND_NOT_TOLD;
        p.have[j] = counts ? known_upto(j) : 0;
    }
    for (int j = 0; j < s_players; j++)
        if (j != s_slot && s_has_to[j] && !dropped(j) && !relayed(s_slot, j)) send_input(p, s_to[j]);
    if (!s_drop) return;
    // a dropped player's last inputs must be the same everywhere: the clients give the host what they have of them,
    // the host settles the last frame and gives the clients what they lack
    for (int k = 1; k < s_players; k++) {
        if (!dropped(k)) continue;
        if (s_slot != 0) {
            if (!gone(k)) pass_on(k, known_upto(k), s_to[0]);
        } else if (gone(k)) {
            for (int c = 1; c < s_players; c++)
                if (c != k && !dropped(c) && s_has_to[c] && s_report[c][k] < s_from[k]) pass_on(k, s_from[k], s_to[c]);
        }
    }
}

void send_bye_to(int j, const char* reason, u8 kind, int times) {
    Bye bye;
    init_hdr(bye, P_BYE);
    snprintf(bye.reason, sizeof bye.reason, "%s", reason);
    bye.kind = kind;
    for (int i = 0; i < times; i++) send_to(bye, s_to[j]);
}

// to everyone still in the session (before it began: to everyone)
void send_bye(const char* reason, u8 kind = BYE_LEFT) {
    if (s_ref.on && s_active) ref_bye();
    const u8 skip = s_active ? s_drop : 0;
    for (int j = 0; j < s_players; j++)
        if (j != s_slot && s_has_to[j] && !((skip >> j) & 1)) send_bye_to(j, reason, kind, 3);
}

// After a session ended by itself the game goes on offline. In a match the other players' pads stay plugged in with
// nothing pressed: a match waits for a pad that goes away (online_pause.cpp), and these would never come back. This
// machine's pad stays that of its own team. Once that match is over the machine starts again (offline_battle.cpp), with the
// others unplugged and this machine as player 1.
void keep_ghosts() {
    if (!s_ghosts) return;
    for (int p = 1; p < s_ghosts; p++) g_pads[p].connected = true;
    if (s_slot <= 0 || s_slot >= s_ghosts) return;
    PadState &mine = g_pads[s_slot], &first = g_pads[0];
    mine.buttons = first.buttons;
    mine.lx = first.lx; mine.ly = first.ly; mine.rx = first.rx; mine.ry = first.ry;
    first.buttons = 0;
    first.lx = first.ly = first.rx = first.ry = 0x80;
}

// why = shown here; peer_why = what the other players are told (nullptr: they already know)
void end_session(const char* why, const char* peer_why, u8 kind = BYE_LEFT) {
    plog("netplay: session ended: %s\n", why);
    launcher_link_bye(why); // the launcher says it when it shows again
    if (peer_why) send_bye(peer_why, kind);
    else if (s_ref.on && s_active) ref_bye();   // no one left to tell but the server: it frees the room at once
    // between battles nothing would go on offline: this machine leaves too, as a player who left (the game restarts with its
    // own settings and cards). In mid-battle it does when that is over (offline_battle.cpp). The waiting screen says why
    const bool party = s_active && (session_arrives() || session_between_battles());
    if (s_active) s_ghosts = s_players;
    forget_saved_session();
    s_active = false;
    keep_ghosts();   // this frame's pads too
    s_warp = false;
    s_gone_now = 0;
    set_title("Team Buddies - Offline (%s)", why);
    std::string msg = why; // over the picture: the game keeps running
    if (!msg.empty() && msg[0] >= 'a' && msg[0] <= 'z') msg[0] = (char)(msg[0] - 'a' + 'A');
    waiting_screen_session_ended(msg);
    if (party) {
        s_party_over = true;
    } else {
        msg += s_exit_after ? "\nThe online session ended. Back to the launcher in a moment."
                            : "\nThe online session ended. The game continues offline.";
        if (s_exit_after) s_exit_at = now_ms() + 5000; // the note is read first
        notice_show(msg.c_str(), 8);
    }
}

// what player j's packet says of this machine's input
void note_word_on_mine(int j, const InputPkt& p) {
    s_peer_hand[j] = p.hand[s_slot];
    s_has_mine[j] = std::max(s_has_mine[j], std::min(p.have[s_slot], s_local_upto + 1));
}

// how far player j has come: the last frame its packet has a pad for
void note_upto(int j, const InputPkt& p) {
    if (!p.count) return;
    const u32 last = p.first + p.count - 1;
    if (last > s_rx_upto[j] && last <= s_frame + RING / 2) {
        Arrivals& a = s_arr[j];
        const u64 t = now_us();
        if (a.last_us) { // the first packet of a session only starts the count
            const u64 g = t - a.last_us;
            a.gaps++;
            a.frames += last - s_rx_upto[j];
            a.gap_sum += g;
            a.gap_sq += g * g;
            a.gap_max = (std::max)(a.gap_max, g);
        }
        a.last_us = t;
        s_rx_upto[j] = last;
    }
}

// what player j's packet says of its match
void note_print(int j, const InputPkt& p) {
    if (!p.hash_frame || p.hash_frame <= s_peer_hash_frame[j]) return;
    s_peer_hash_frame[j] = p.hash_frame;
    s_peer_hash[j] = p.hash;
    s_prints[j].note(p.hash_frame, p.hash);
}

// how long a mismatch waits for the server's vote (a strict majority stays, the others are dropped)
const u32 VOTE_WAIT_MS = 2000;
// ... and with kept seats, where the server always finds one: it waits until the players are level, which takes slow PCs long
const u32 VOTE_WAIT_KEPT_MS = 60000;

void check_hashes() {
    int in = 0; // players still in, this machine too
    for (int j = 0; j < s_players; j++) in += j == s_slot || !dropped(j);
    bool mismatch = false;
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || dropped(j) || !s_peer_hash_frame[j]) continue;
        u32 f = s_peer_hash_frame[j];
        int k = (f / HASH_EVERY) % 64;
        if (s_my_hash_frame[k] != f) continue; // not there yet (or too old)
        if (s_my_hash[k] != s_peer_hash[j]) {
            if (!s_ref.on && realign_awaited(j, f)) continue;
            const bool server_decides = s_ref.keep || (s_ref.vote && in >= 3); // with kept seats, or by a majority
            if (s_ref.on && server_decides) { // its word first
                mismatch = true;
                const u32 now = now_ms();
                if (!s_ref.desync_at) {
                    s_ref.desync_at = now | 1;
                    session_watch_apart();
                    plog("netplay: fingerprints of players %d and %d differ at frame %u: waiting for the server's "
                         "vote\n", s_slot + 1, j + 1, f);
                }
                const u32 wait = s_ref.keep ? VOTE_WAIT_KEPT_MS : VOTE_WAIT_MS;
                if ((s32)(now - s_ref.desync_at) < (s32)wait) continue; // (desync_at may be now + 1)
            }
            session_watch_apart();
            char b[128];
            snprintf(b, sizeof b, "desync at frame %u (the games of players %d and %d diverged)", f, s_slot + 1, j + 1);
            end_session(b, b, BYE_FATAL);
            return;
        }
        s_peer_hash_frame[j] = 0;
        if (f > s_print_alike[j]) { s_print_alike[j] = f; s_prints_alike++; }   // it comes in many packets
    }
    if (!s_ref.on) realign_look();
    if (!mismatch && s_ref.desync_at) {
        plog("netplay: the fingerprints agree again (the server dropped who was out of step)\n");
        s_ref.desync_at = 0;
    }
}

void notice_player(int k, bool left) {
    char b[48];
    snprintf(b, sizeof b, left ? "Player %d left" : "Player %d disconnected", k + 1);
    notice_show(b);
}

// The host: player k is out of the session (left: it said goodbye; else its connection is gone). The others play on
// without it and learn it from the host's input packets. With nobody else left the session ends.
void host_drop(int k, bool left, const char* why_out = "connection to the other players lost") {
    if (k <= 0 || k >= s_players || dropped(k)) return;
    if (s_ref.on) return; // the referee says who is out, at one frame for everyone
    bool others = false;
    for (int j = 1; j < s_players; j++) if (j != k && !dropped(j)) others = true;
    if (!others) {
        char why[64];
        snprintf(why, sizeof why, left ? "player %d left" : "connection to player %d lost", k + 1);
        end_session(why, left ? nullptr : "connection to the host lost", BYE_LOST);
        return;
    }
    const u8 bit = (u8)(1 << k);
    s_drop |= bit;
    if (left) s_left |= bit;
    s_peer_hash_frame[k] = 0;
    for (int c = 0; c < MAX_PLAYERS; c++) { s_report[c][k] = 0; s_ack[c] &= (u8)~bit; }
    s_drop_at[k] = s_bye_at[k] = now_ms();
    plog("netplay: player %d %s at frame %u: the others play on\n", k + 1, left ? "left" : "lost its connection", s_frame);
    notice_player(k, left);
    if (!left) send_bye_to(k, why_out, BYE_LOST, 3); // in case it still listens
}

// The host: a dropped player's last frame is settled once every client knows of the drop and the host has all the
// inputs any of them got from that player. From that frame on its pads are neutral, on every machine.
void settle(u32 now) {
    for (int k = 1; k < s_players; k++) {
        if (!dropped(k) || gone(k)) continue;
        const u32 upto = known_upto(k);
        bool ok = true;
        for (int c = 1; c < s_players && ok; c++)
            if (c != k && !dropped(c) && (!((s_ack[c] >> k) & 1) || s_report[c][k] > upto)) ok = false;
        if (ok) {
            s_gone |= (u8)(1 << k);
            s_from[k] = upto;
            plog("netplay: player %d's pads are neutral from frame %u\n", k + 1, upto);
        } else if (now - s_drop_at[k] > DROP_STALL) {
            end_session("the players fell out of step", "the players fell out of step", BYE_FATAL);
            return;
        }
    }
}

// a gone player's pad for the current frame (over anything of its own that came in late: the same everywhere)
void fill_gone() {
    const NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
    for (int k = 1; k < s_players; k++)
        if (gone(k) && s_frame >= s_from[k]) store(k, s_frame, neutral);
}

// TB_NET_DEAF_LATE="700" (test harness): this client tells the host of a player it does not hear that much later
// (a slow machine whose word comes late); "750 4:650": of player 4 after 650 instead (a word that comes in parts)
u32 deaf_late(int j) {
    struct Late { u32 ms[MAX_PLAYERS] = {}; };
    static const Late late = [] {
        Late l;
        const char* e = getenv("TB_NET_DEAF_LATE");
        if (!e) return l;
        char* p = nullptr;
        const u32 all = (u32)strtoul(e, &p, 10);
        for (u32& m : l.ms) m = all;
        while (*p) { // " 4:650": player number, then its own wait; each round moves on or stops
            const long n = strtol(p, &p, 10);
            if (*p != ':') break;
            const u32 v = (u32)strtoul(p + 1, &p, 10);
            if (n >= 1 && n <= MAX_PLAYERS) l.ms[n - 1] = v;
        }
        return l;
    }();
    return late.ms[j];
}

// A client: the players it reaches directly and has not heard for PEER_TIMEOUT, whether it waits for their input or
// not (one that lost everyone names them all, so its own word is enough to find it)
u8 deaf_mask(u32 now) {
    u8 m = 0;
    for (int j = 1; j < s_players; j++)
        if (j != s_slot && !dropped(j) && s_has_to[j] && !relayed(s_slot, j) && now - s_last_rx[j] > PEER_TIMEOUT + deaf_late(j))
            m |= (u8)(1 << j);
    return m;
}

int count_bits(u8 b) {
    int c = 0;
    for (; b; b &= (u8)(b - 1)) c++;
    return c;
}

// The clients' word on players they reach directly and do not hear (DEAF_WAIT for all of it to come in): of the
// players in such pairs the one in the most is out (on a tie the higher number), again until no pair is left. A broken
// link between two costs one of them, not both; a player who lost everyone goes alone. A pair counts on the word of
// either of its two. A tie waits up to DEAF_WAIT more and is decided as soon as it breaks: a slow machine's word may
// still come, or come in parts (its links time out one by one, tens of ms apart), and a player cut from several then
// is in more pairs than anyone. A tie that never breaks (one broken link, either way) is decided after that.
// A session made through the server (room or Quick Match) puts nobody out for it: from the first word on, the host
// passes on what the two of such a pair send each other, as for a pair that never reached each other (START). A player
// the host does not hear either is still out by the host's own PEER_TIMEOUT.
void deaf_decide() {
    u8 pair[MAX_PLAYERS] = {};
    for (int k = 1; k < s_players; k++)
        for (int j = 1; j < s_players; j++)
            if (j != k && !dropped(k) && !dropped(j) && !relayed(k, j) && ((s_deaf_rep[k] >> j) & 1)) {
                pair[k] |= (u8)(1 << j);
                pair[j] |= (u8)(1 << k);
            }
    const u32 waited = now_ms() - s_deaf_at;
    if (s_mm.on) {
        memset(s_deaf_rep, 0, sizeof s_deaf_rep);
        s_deaf_at = 0;
        s_deaf_held = false;
        for (int a = 1; a < s_players; a++)
            for (int b = a + 1; b < s_players; b++)
                if ((pair[a] >> b) & 1) {
                    s_relay[a] |= (u8)(1 << b);
                    s_relay[b] |= (u8)(1 << a);
                    plog("netplay: players %d and %d do not hear each other: relayed through the host from frame %u (%u ms "
                         "after the first report)\n", a + 1, b + 1, s_frame, waited);
                }
        return;
    }
    if (waited <= 2 * DEAF_WAIT) {
        int most = 0, tied = 0;
        for (int k = 1; k < s_players; k++) {
            const int c = count_bits(pair[k]);
            if (c > most) { most = c; tied = 0; }
            if (c && c == most) tied++;
        }
        if (tied > 1) { // gather on
            if (!s_deaf_held)
                plog("netplay: a tie, %u ms after the first report: up to %u ms more\n", waited, 2 * DEAF_WAIT - waited);
            s_deaf_held = true;
            return;
        }
    }
    std::string l;
    for (int k = 1; k < s_players; k++)
        if (!dropped(k) && (s_deaf_rep[k] & ~s_drop)) l += " " + std::to_string(k + 1) + ":" + who((u8)(s_deaf_rep[k] & ~s_drop));
    plog("netplay: deciding at frame %u, %u ms after the first report, on what each does not hear:%s\n", s_frame, waited,
         l.c_str());
    memset(s_deaf_rep, 0, sizeof s_deaf_rep);
    s_deaf_at = 0;
    s_deaf_held = false;
    for (;;) {
        int out = 0, most = 0;
        for (int k = 1; k < s_players; k++) {
            const int c = count_bits(pair[k]);
            if (c > 0 && c >= most) { most = c; out = k; }
        }
        if (!out) return;
        plog("netplay: player %d is not heard by %d of the others\n", out + 1, most);
        host_drop(out, false);
        if (!s_active) return;
        for (int k = 0; k < MAX_PLAYERS; k++) pair[k] &= (u8)~(1 << out);
        pair[out] = 0;
    }
}

// A wait of over a second for player j's input: a chip over the picture says whom for and about how long until the
// game goes on anyway: a player not heard for PEER_TIMEOUT is out (outside the server, a pair that does not hear each
// other is decided DEAF_WAIT later; through it the pair is relayed at once). The time counts from the player's last
// word or from the wait's start, whichever is earlier. No frame is shown meanwhile, so the picture is shown again
// with the chip, 20 times a second. TB_SHOT_WAIT=ms (test harness): one screenshot of it once a wait is that long.
void wait_chip(int j, u32 now, u32 waited) {
    static u32 shown_at = 0;
    static const char* const shot_env = hidden_run() ? getenv("TB_SHOT_WAIT") : nullptr;   // hidden runs only
    static const u32 shot_at = shot_env ? (u32)atoi(shot_env) : 0;
    static bool shot_done = false;
    const u32 past = std::max<u32>(waited, now - s_last_rx[j]), after = PEER_TIMEOUT + (s_mm.on ? 0 : DEAF_WAIT);
    char b[96];
    if (past + 1000 <= after)
        snprintf(b, sizeof b, "Waiting for player %d\nThe game goes on in about %u s", j + 1,
                 (after - past + 999) / 1000);
    else snprintf(b, sizeof b, "Waiting for player %d\nThe game goes on in a moment", j + 1);
    notice_status(b);
    if (now - shown_at < 50) return;
    shown_at = now;
    const bool shot = shot_at && !shot_done && waited >= shot_at;
    shot_done |= shot;
    platform_reshow(shot);
}

void receive() {
    u8 buf[2048];
    sockaddr_in from;
    if (lag_ms()) lag_flush();
    while (int n = recv_one(buf, sizeof buf, from)) {
        int k = -1;
        for (int j = 0; j < s_players && k < 0; j++) if (j != s_slot && s_has_to[j] && same_addr(from, s_to[j])) k = j;
        // two clients on one network answer each other at the public and at the LAN address, and each may have
        // settled on a different one: a packet then comes from the address this machine does not send to
        for (int j = 1; j < s_players && k < 0; j++)
            if (j != s_slot && s_has_to[j] && (same_addr(from, s_alt[j][0]) || same_addr(from, s_alt[j][1]))) k = j;
        const u8 type = buf[4];
        if (k < 0) {
            if (type == P_HELLO && s_slot == 0) reject(from, "the game already started");
            continue;
        }
        if (dropped(k)) { // out of the session: nothing of it counts any more
            // it still plays (it did not hear, or its connection came back): the host tells it again, now and then
            const u32 now = now_ms();
            if (s_slot == 0 && !((s_left >> k) & 1) && now - s_bye_at[k] >= 1000) {
                s_bye_at[k] = now;
                send_bye_to(k, "connection to the other players lost", BYE_LOST, 1);
            }
            continue;
        }
        if (type == P_BYE) {
            Bye bye = read_pkt<Bye>(buf, n);
            bye.reason[sizeof bye.reason - 1] = 0;
            const char* fatal = bye.reason[0] ? bye.reason : "the players fell out of step";
            if (s_slot == 0) {
                if (bye.kind == BYE_FATAL) { end_session(fatal, fatal, BYE_FATAL); return; } // the host tells everyone
                host_drop(k, bye.kind != BYE_LOST);
                if (!s_active) return;
                continue;
            }
            if (k != 0) { // another player
                if (bye.kind != BYE_FATAL) continue; // it is gone: the host says how the session goes on
                end_session(fatal, nullptr);
                return;
            }
            if (s_ref.on && bye.kind != BYE_FATAL && !session_between_battles()) {
                if (!s_ref.host_bye)
                    plog("netplay: the host said goodbye in a battle: the referee says from which frame it is out\n");
                s_ref.host_bye = true;
                continue; // (ref_sync: the battle goes on without it)
            }
            end_session(bye.reason[0] ? bye.reason : bye.kind == BYE_LOST ? "connection to the host lost" : "the host left", nullptr);
            return;
        }
        if (type == P_READY && s_slot == 0) { // START was lost
            s_start_pkt.you = (u8)k;
            send_to(s_start_pkt, from);
            continue;
        }
        if (type == P_EMOTE) { // quick chat: the host shows a player's and passes it on, a client shows the host's
            const Emote e = read_pkt<Emote>(buf, n);
            if (s_slot == 0 && k > 0 && emote_show(k, e.what))
                for (int j = 1; j < s_players; j++) if (j != k && !dropped(j)) send_to(emote_pkt(k, e.what), s_to[j]);
            if (s_slot != 0 && k == 0 && e.player != s_slot) emote_show(e.player, e.what);
            continue;
        }
        if (type == P_CHAT) { // typed chat: the same way
            const Chat c = read_pkt<Chat>(buf, n);
            if (s_slot == 0 && k > 0) chat_came(c, k, true);
            if (s_slot != 0 && k == 0 && c.player != s_slot) chat_came(c, c.player, false);
            continue;
        }
        if (type == P_CHOICE) { // the host picks the next battle
            if (n < (int)sizeof(Choice) || k != 0) continue;
            const Choice said = read_pkt<Choice>(buf, n);
            std::lock_guard<std::mutex> lk(s_pick_mtx);
            s_room_choice = said.choice;
            continue;
        }
        if (type == P_PING) { // the ping chip's echo
            if (n >= (int)sizeof(Ping)) ping_got(k, read_pkt<Ping>(buf, n));
            continue;
        }
        if (type >= P_REALIGN && type <= P_MISSING) { realign_packet(k, type, buf, n); if (!s_active) return; continue; }
        if (type != P_INPUT || n < input_bytes(0)) continue;
        InputPkt p = read_pkt<InputPkt>(buf, n);
        const int o = p.slot;
        if (o >= s_players || o == s_slot || p.count > IN_MAX || n < input_bytes(p.count)) continue;
        if (o != k) { // another player's inputs, passed on
            u32 before = 0xFFFFFFFFu; // only frames before this one
            if (s_slot == 0) {
                if (!dropped(o) || gone(o)) continue; // the host: a dropped player's only, until its last frame is settled
            } else {
                if (k != 0) continue; // only the host passes on
                if (dropped(o)) { // not before the host settled its last frame, and nothing from there on
                    if (!gone(o)) continue;
                    before = s_from[o];
                }
            }
            for (int i = 0; i < p.count; i++) {
                u32 f = p.first + i;
                if (f < before && f + RING / 2 > s_frame && !have_input(o, f)) store(o, f, p.in[i]);
            }
            if (!dropped(o)) {
                s_last_rx[o] = now_ms();
                note_upto(o, p);
                note_print(o, p);
                // the host passes on a player this machine reaches directly: the two did not hear each other
                // (deaf_decide, a session through the server). From here on it goes through the host both ways.
                if (s_slot != 0 && !relayed(s_slot, o)) {
                    s_relay[s_slot] |= (u8)(1 << o);
                    s_relay[o] |= (u8)(1 << s_slot);
                    plog("netplay: frame %u: player %d is relayed through the host from now on\n", s_frame, o + 1);
                }
                note_word_on_mine(o, p);
            }
            continue;
        }
        s_last_rx[k] = now_ms();
        note_upto(k, p);
        note_word_on_mine(k, p);
        for (int i = 0; i < p.count; i++) {
            u32 f = p.first + i;
            if (f + RING / 2 > s_frame && !have_input(k, f)) store(k, f, p.in[i]);
        }
        note_print(k, p);
        if (s_slot == 0) {
            // what this client knows of the dropped players
            const u8 ack = p.drop & s_drop;
            s_ack[k] |= ack;
            for (int j = 1; j < s_players; j++)
                if (((ack >> j) & 1) && p.from[j] <= s_frame + RING / 2 && p.from[j] > s_report[k][j]) s_report[k][j] = p.from[j];
            // players it reaches directly and does not hear any more: gathered from everyone, decided when all had
            // time to say so (one word does not undo another: a link that came back still broke for 10 s)
            if (!dropped(k)) {
                const u8 was = s_deaf_rep[k];
                s_deaf_rep[k] |= (u8)(p.deaf & ~s_drop & ~(1u << k) & ~1u);
                if (s_deaf_rep[k] != was) {
                    char t[48] = "no report pending";
                    if (s_deaf_at) snprintf(t, sizeof t, "%u ms after the first report", now_ms() - s_deaf_at);
                    plog("netplay: player %d says it does not hear %s (was %s), frame %u, %s\n", k + 1,
                         who(s_deaf_rep[k]).c_str(), who(was).c_str(), s_frame, t);
                }
                if (s_deaf_rep[k] && !s_deaf_at) { // 0 means none; never a time ahead of now (now - at would wrap)
                    const u32 t = now_ms();
                    s_deaf_at = t ? t : ~0u;
                }
            }
            // the host passes it on to the players this one cannot reach
            for (int j = 1; j < s_players; j++)
                if (j != k && !dropped(j) && relayed(k, j)) send_raw(buf, n, s_to[j]);
        } else if (k == 0 && !s_warp) {
            // the host's word on who is out (in the warp nobody's input counts yet: taken when the lockstep begins)
            if ((p.drop >> s_slot) & 1) { end_session("connection to the other players lost", nullptr); return; }
            for (int j = 1; j < s_players; j++) {
                const u8 bit = (u8)(1 << j);
                if ((p.drop & bit) && !dropped(j)) { // from here on only what the host passes on of this player counts
                    const bool left = (p.left & bit) != 0;
                    s_drop |= bit;
                    if (left) s_left |= bit;
                    s_peer_hash_frame[j] = 0;
                    plog("netplay: player %d %s: the others play on\n", j + 1, left ? "left" : "lost its connection");
                    notice_player(j, left);
                }
                if ((p.gone & s_drop & bit) && !gone(j)) {
                    s_gone |= bit;
                    s_from[j] = p.from[j];
                    plog("netplay: player %d's pads are neutral from frame %u\n", j + 1, s_from[j]);
                }
            }
        }
    }
    if (s_slot == 0 && s_active && s_deaf_at && (s_mm.on || now_ms() - s_deaf_at > DEAF_WAIT)) deaf_decide();
}

} // namespace

// ---------------------------------------------------------------- interface
bool online_args(OnlineMode mode, const std::string& address, std::vector<std::string>& args, std::string& why) {
    args.clear();
    if (netplay_active()) { why = "Already playing online."; return false; }
    std::string a = address;
    while (!a.empty() && a.back() == ' ') a.pop_back();
    while (!a.empty() && a.front() == ' ') a.erase(a.begin());
    const std::string port = std::to_string(g_settings.online_port);
    const bool server = !g_settings.match_server.empty();
    if (mode == ONLINE_QUICK) {
        if (!server) { why = "Quick Match needs a matchmaking server: set match_server in teambuddies.ini."; return false; }
        args = {"--quick", port};
        return true;
    }
    if (mode == ONLINE_HOST) {
        args = {server ? "--room" : "--host", port};
        return true;
    }
    if (mode == ONLINE_LISTED) { // offered only once the server answered the room list
        if (!server) {
            why = "A listed room needs a matchmaking server: set match_server in teambuddies.ini.";
            return false;
        }
        args = {"--listed", port};
        return true;
    }
    if (a.empty()) { why = server ? "Enter the room code or the host's address." : "Enter the host's address."; return false; }
    // a room code (with a server; without one it can only be a host name)
    std::string code = a;
    bool is_code = server && code.size() == (size_t)tbm::CODE_LEN;
    for (char& ch : code) {
        ch = (char)toupper((u8)ch);
        if (!ch || !strchr(tbm::CODE_ALPHABET, ch)) is_code = false;
    }
    if (is_code) { args = {"--code", code}; return true; }
    // only plain host names / IPs reach the command line
    for (char ch : a)
        if (!isalnum((u8)ch) && ch != '.' && ch != '-' && ch != ':' && ch != '[' && ch != ']') { why = "The address contains invalid characters."; return false; }
    g_settings.online_address = a;
    args = {"--join", a.find(':') == std::string::npos ? a + ":" + port : a};
    return true;
}

bool netplay_active() { return s_active; }
PingInfo netplay_pings() {
    std::lock_guard<std::mutex> lock(s_ping_mtx);
    return s_ping_info;
}
std::string name_shown(const char* name, bool registered) { return registered || !*name ? name : std::string("[GUEST]") + name; }
void netplay_pass(const char* hex) {
    u8 p[tbm::PASS_BYTES] = {};
    if (strlen(hex) == 2 * sizeof p && strspn(hex, "0123456789abcdef") == 2 * sizeof p)
        for (size_t i = 0; i < sizeof p; i++) { const char two[3] = {hex[2 * i], hex[2 * i + 1], 0}; p[i] = (u8)strtol(two, nullptr, 16); }
    std::lock_guard<std::mutex> lk(s_pass_mtx);
    if (!memcmp(p, s_pass, sizeof p)) return;
    memcpy(s_pass, p, sizeof p);
    s_pass_n++;
}
NetPlayers netplay_players() {
    NetPlayers r;
    if (!s_active) return r;
    std::lock_guard<std::mutex> lock(s_ping_mtx);
    const PingInfo& pi = s_ping_info;
    r.count = std::clamp(s_players, 0, MAX_PLAYERS);
    r.me = s_slot;
    r.referee = pi.me < 0;
    for (int k = 0; k < r.count; k++) {
        NetPlayer& p = r.p[k];
        p.named = s_names[k][0] != 0;
        if (p.named) memcpy(p.name, s_names[k], NAME_BYTES);
        else snprintf(p.name, sizeof p.name, "Player %d", k + 1);
        p.reg = s_regs[k];
        p.me = k == s_slot;
        p.host = k == 0;
        p.out = (s_out_info >> k) & 1;
        p.ms = pi.ms[k];
        p.via = pi.via[k];
        p.stall = pi.stall[k];
    }
    return r;
}
u32 netplay_frame() { return s_active ? s_frame : 0; }
bool netplay_plays_by_steps() { return s_active && s_steps.is_on(); }
bool netplay_warping() { return s_active && s_warp; }
bool netplay_rushing() { return s_active && !s_warp && s_ref.on && s_ref.rush; }
double netplay_ref_hz() { return s_active && s_ref.on && !s_ref.free_clock ? 1e6 / s_ref_frame_us : 0; }
bool netplay_ghosts() { return s_ghosts != 0; }
int netplay_local_slot() { return s_active || s_ghosts ? s_slot : 0; }
// the player is out of the session: its pad stays neutral (the same answer on every machine, frame by frame)
bool netplay_player_gone(int slot) { return s_active && slot >= 0 && slot < MAX_PLAYERS && ((s_gone_now >> slot) & 1); }

// ---------------------------------------------------------------- the waiting room
// the socket, the router's port forward and the server's room let go (the session over, or never begun)
static void end_net() {
    int p, g;
    {
        std::lock_guard<std::mutex> l(s_upnp_mx);
        p = s_upnp_port;
        g = s_upnp_gen;
        s_upnp_port = 0;
    }
    s_upnp_cv.notify_all(); // its renewal ends
    // the router may take a while; a later session's forward (another owner) stays
    if (p) std::thread([p, g] { port_forward(p, false, std::string(), nullptr, g, nullptr); }).detach();
    mm_leave();
    s_mm = {};
    close_socket();
}

static void lobby_thread(int mode, std::string target, std::string server, int port, int delay) {
    t_lobby = true;
    const bool ok = mode == M_HOST ? host_session(port, delay, s_disc)
                  : mode == M_JOIN ? join_session(target, delay, s_disc)
                  : mode == M_REJOIN ? rejoin_session()
                  : match_session(mode, target, server, port, delay, s_disc);
    if (!ok) {
        end_net();
        set_title("Team Buddies");
        publish([](LobbyInfo& L) { L.stage = L.error.empty() ? LOBBY_OFF : LOBBY_FAILED; });
    } else if (!s_cancel) {
        // the waiting room says so for a few frames: that picture stays up while the game restarts into the session
        publish([](LobbyInfo& L) { L.stage = LOBBY_STARTING; });
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
    s_worker_ok = ok;
    s_worker_done = true; // after everything above (seq_cst): lobby_poll joins
}

// the game thread, every frame: the lobby's window title; once the lobby thread is done, the session begins
static void lobby_poll() {
    std::string t;
    {
        std::lock_guard<std::mutex> lk(s_lobby_mtx);
        if (s_title != s_title_shown) t = s_title_shown = s_title;
    }
    if (!t.empty()) platform_set_title(t.c_str());
    if (!s_worker.joinable() || !s_worker_done) return;
    s_worker.join();
    s_worker_done = false;
    const bool ok = s_worker_ok, cancelled = s_cancel.exchange(false);
    s_worker_ok = false;
    if (ok && !cancelled) {
        s_pending_start = true;
        plog("netplay: everyone is in: the game restarts into the session\n");
        machine_request_reset(); // netplay_machine_reset() does the rest
        return;
    }
    if (ok) { send_bye(""); end_net(); } // left just as it started: the others are told
    if (cancelled) publish([](LobbyInfo& L) { L = LobbyInfo{}; });
}

// the next soft reset begins the session: everyone at power-on with the same settings and first inputs
static void activate() {
    s_active = true;
    s_warp = true;
    ref_reset(s_ref_want && s_mm.on && s_mm.joined);
    sync_reset();
    realign_reset();
    for (PrintsKept& kept : s_prints) kept = PrintsKept();
    if (s_returned) return_begin();
    if (s_ref.on) s_mm.relayed = true; // the binding is kept alive (mm_tick)
    memset(s_ping_n, 0, sizeof s_ping_n);
    memset(s_ping_asked, 0, sizeof s_ping_asked);
    memset(s_stall_at, 0, sizeof s_stall_at);
    s_ping_at = 0;
    s_lagged.clear();
    {
        std::lock_guard<std::mutex> lock(s_ping_mtx);
        std::string who;
        for (int k = 0; k < s_players && k < MAX_PLAYERS; k++)
            who += (k ? ", " : "") + std::to_string(k + 1) + " " + (s_names[k][0] ? name_shown(s_names[k], s_regs[k]) : "-");
        plog("netplay: players %s\n", who.c_str());
    }
    { std::lock_guard<std::mutex> lock(s_ping_mtx); s_ping_info = PingInfo{}; s_out_info = 0; }
    s_frame = 0;
    s_told = BattleTold{};
    s_told.seen.state = tbm::BATTLE_NONE;
    memset(s_in_frame, 0xFF, sizeof s_in_frame);
    memset(s_my_hash_frame, 0, sizeof s_my_hash_frame);
    s_last_hash_frame = s_prints_alike = 0;
    memset(s_print_alike, 0, sizeof s_print_alike);
    for (int j = 0; j < MAX_PLAYERS; j++) { s_last_rx[j] = now_ms(); s_peer_hash_frame[j] = 0; }
    s_drop = s_gone = s_left = s_deaf = s_deaf_told = s_gone_now = 0;
    memset(s_deaf_rep, 0, sizeof s_deaf_rep);
    s_deaf_at = 0;
    s_deaf_held = false;
    memset(s_from, 0, sizeof s_from);
    memset(s_ack, 0, sizeof s_ack);
    memset(s_hand, 0, sizeof s_hand);
    std::fill(std::begin(s_peer_hand), std::end(s_peer_hand), HAND_NOT_TOLD);
    memset(s_has_mine, 0, sizeof s_has_mine);
    s_hand_set = false;
    memset(s_report, 0, sizeof s_report);
    memset(s_drop_at, 0, sizeof s_drop_at);
    memset(s_bye_at, 0, sizeof s_bye_at);
    memset(s_rx_upto, 0, sizeof s_rx_upto);
    memset(s_arr, 0, sizeof s_arr);
    s_stat_t0_us = 0;
    s_sent_at = 0;
    // the first `delay` frames have no input from anyone yet: neutral pads
    NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
    for (u32 f = 0; f < (u32)s_delay; f++)
        for (int j = 0; j < s_players; j++) store(j, f, neutral);
    s_local_upto = s_delay ? s_delay - 1 : 0;
    plog("netplay: started as player %d of %d, input delay %d frames%s\n", s_slot + 1, s_players, s_delay,
         s_players >= 3 ? ", multitap" : "");
    set_title("Team Buddies - Starting the online game...");
}

struct Plan { int mode = 0, port = DEFAULT_PORT, delay = 0; std::string target, server; };

static Plan parse_args(int argc, char** argv) {
    Plan pl;
    s_listed = false;
    int& mode = pl.mode;
    int& port = pl.port;
    int& delay = pl.delay;
    std::string& target = pl.target;
    std::string& server = pl.server;
    server = g_settings.match_server;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        const bool has_port = i + 1 < argc && isdigit((u8)argv[i + 1][0]);
        if (a == "--listed") { a = "--room"; s_listed = true; } // a room code, and the room list shows it
        if (a == "--host" || a == "--room" || a == "--quick") {
            mode = a == "--host" ? M_HOST : a == "--room" ? M_ROOM : M_QUICK;
            if (has_port) port = atoi(argv[++i]);
        }
        else if (a == "--rejoin") mode = M_REJOIN;
        else if (a == "--join" && i + 1 < argc) { mode = M_JOIN; target = argv[++i]; }
        else if (a == "--code" && i + 1 < argc) {
            mode = M_CODE;
            target = argv[++i];
            for (char& ch : target) ch = (char)toupper((u8)ch);
        }
        else if (a == "--server" && i + 1 < argc) server = argv[++i];
        else if (a == "--delay" && i + 1 < argc) delay = std::max<int>(0, std::min<int>(atoi(argv[++i]), MAX_DELAY));
        else if (a == "--exit-after-session") s_exit_after = true;
    }
    if (port <= 0 || port > 65535) port = DEFAULT_PORT;
    return pl;
}

static bool s_lobby_from_args = false; // the waiting room was opened by netplay_start

// the waiting room opens: the lobby thread starts (the game keeps running)
static void start_lobby(const Plan& p) {
    s_lobby_from_args = false;
    if (s_sock != INVALID_SOCKET) end_net(); // what a session that ended left open
    s_mm = {};
    s_host_note.clear();
    memset(s_has_to, 0, sizeof s_has_to);
    memset(s_alt, 0, sizeof s_alt);
    memset(s_relay, 0, sizeof s_relay);
    s_drop = s_gone = s_left = s_gone_now = 0;
    s_slot = 0;
    s_players = 2;
    s_delay = 3;
    s_offered = s_settings_applied ? s_own : settings_in_use();   // what the host's players get
    s_cancel = false;
    s_start_req = false;
    s_emote_req = 0;
    memset(s_emote_at, 0, sizeof s_emote_at);
    { std::lock_guard<std::mutex> lk(s_chat_mtx); s_chat_req.clear(); }
    s_chat_out.clear();
    chat::forget();
    s_worker_done = false;
    s_worker_ok = false;
    publish([&](LobbyInfo& L) {
        L = LobbyInfo{};
        L.stage = p.mode == M_HOST || p.mode == M_JOIN ? LOBBY_CONNECTING : LOBBY_SEARCHING;
        L.host = p.mode == M_HOST || p.mode == M_ROOM;
        L.slots = p.mode == M_QUICK ? tbm::QUICK_SLOTS : MAX_PLAYERS;
        L.quick = p.mode == M_QUICK;
    });
    static const char* const names[] = {"", "host", "join", "quick match", "room", "room code", "back to the match"};
    plog("netplay: waiting room (%s)\n", names[p.mode]);
    s_worker = std::thread(lobby_thread, p.mode, p.target, p.server, p.port, p.delay);
}

// the fingerprint of what battles are made from: the port's own maps (made_maps.h) and the game's files and texts
// (disc_files.h). Only machines with the same play together; a disc makes no difference
static u64 data_id() {
    const u64 of_maps = made_maps::hash(), of_files = disc_files_hash();
    return fnv(&of_files, sizeof of_files, fnv(&of_maps, sizeof of_maps));
}

void netplay_version(const std::string& version) { s_version = version; }

void netplay_ids(u64& build, u64& data, int& proto) {
    proto = PROTO;
    build = build_id();
    data = data_id();
}

bool netplay_start(int argc, char** argv) {
    s_disc = data_id();
    // players can only meet with the same build id: compare this line across platforms
    plog("netplay: PROTO %d, game build %016llx\n", (int)PROTO, (unsigned long long)build_id());
    const Plan p = parse_args(argc, argv);
    if (p.mode) { start_lobby(p); s_lobby_from_args = true; } // --host / --join ...: the game boots meanwhile
    return true;
}

bool netplay_lobby_held() { return s_lobby_from_args && s_worker.joinable(); }

bool netplay_needs_leave() { return s_active || s_settings_applied; }

const char* online_start(OnlineMode mode, const std::string& address) {
    static std::string why;
    std::vector<std::string> args;
    if (netplay_needs_leave()) why = "Leave the online session first.";
    else if (s_worker.joinable()) why = "Already in a waiting room.";
    else if (online_args(mode, address, args, why)) {
        std::vector<char*> argv = {const_cast<char*>("teambuddies")};
        for (std::string& a : args) argv.push_back(&a[0]);
        start_lobby(parse_args((int)argv.size(), argv.data()));
        return nullptr;
    }
    plog("netplay: not started: %s\n", why.c_str());
    publish([&](LobbyInfo& L) { L = LobbyInfo{}; L.stage = LOBBY_FAILED; L.error = why; });
    return why.c_str();
}

LobbyInfo netplay_lobby() {
    const bool leaving = s_cancel && s_worker.joinable();
    std::lock_guard<std::mutex> lk(s_lobby_mtx);
    LobbyInfo L = s_lobby;
    if (leaving) L.stage = LOBBY_LEAVING;
    return L;
}

void netplay_lobby_start() { s_start_req = true; }
void netplay_kick(u32 id) { s_kick_req = id; }
void netplay_set_battle(const BattleSetup& b) { std::lock_guard<std::mutex> lk(s_pick_mtx); s_battle_pick = b; }
BattleSetup netplay_battle() { return s_active ? s_battle : BattleSetup{}; }
void netplay_set_rules(const MatchRules& r) { std::lock_guard<std::mutex> lk(s_pick_mtx); s_rules_pick = r; s_rules_picked = true; }
MatchRules netplay_rules() { return s_active ? s_rules : MatchRules{}; }
BattleSetup netplay_battle_pick() { std::lock_guard<std::mutex> lk(s_pick_mtx); return s_battle_pick; }
std::string netplay_room_set() { std::lock_guard<std::mutex> lk(s_pick_mtx); return s_room_set; }
RoomChoice netplay_room_choice() {
    HostChoice said;
    if (netplay_active() ? netplay_local_slot() == 0 : netplay_lobby().host) said = own_choice();
    else { std::lock_guard<std::mutex> lk(s_pick_mtx); said = s_room_choice; }
    RoomChoice choice;
    choice.battle = battle_from(said.battle);
    choice.rules = rules_from_byte(said.rules);
    choice.map = said.pack ? battle_maps::row_of_level_file(said.pack) : choice.battle.map;
    choice.bases = std::min<int>(said.bases, tbmap::MOST_TEAMS);
    choice.level.assign(said.level, strnlen(said.level, sizeof said.level));
    return choice;
}

bool netplay_emote(int what) {
    if (what < 1 || what > chat::PHRASES || !(s_active || s_worker.joinable())) return false;
    s_emote_req = what;
    return true;
}

bool netplay_chat(const char* text) {
    if (!text || !(s_active || s_worker.joinable())) return false;
    const std::string t = chat_text::clean(text, strlen(text));
    std::lock_guard<std::mutex> lk(s_chat_mtx);
    if (t.empty() || s_chat_req.size() >= CHAT_LINES_WAITING) return false;
    s_chat_req.push_back(t);
    return true;
}

void netplay_lobby_leave() {
    if (s_exit_after) { plog("netplay: left the waiting room: back to the launcher\n"); platform_request_quit(); }
    if (s_worker.joinable()) {
        if (!s_cancel) plog("netplay: leaving the waiting room\n");
        s_cancel = true; // lobby_poll joins the thread once it has said goodbye
        return;
    }
    publish([](LobbyInfo& L) { L = LobbyInfo{}; }); // an error read
}

bool netplay_leave() {
    s_party_over = false;
    if (s_worker.joinable()) return false; // a waiting room, not a session
    if (s_active) {
        send_bye("");
        forget_saved_session();
        s_active = false;
    }
    plog("netplay: left the session: the game restarts offline\n");
    end_net();
    s_pending_offline = true;
    machine_request_reset();
    return true;
}

void netplay_machine_reset() {
    session_battle_reset();
    s_ghosts = 0;
    if (s_pending_start) {
        s_pending_start = false;
        apply_session_settings(s_session);
        six_session(s_players);
        if (s_ref_want && s_mm.on) save_session();
        weapon_set_session(s_session_wset);   // the host's weapon set, on every machine
        room_set(s_session_wset);
        buddy_rules_session(&s_session_moves);
        s_session_look[s_slot] = BUDDY_PACK_OWN; // also one that is too large to send
        buddy_pack_session(s_session_look, s_players);
        battle_maps::offer_for_session(s_session_pack, s_rx_pack);
        s_rx_pack.clear();
        publish([](LobbyInfo& L) {   // the waiting room is over; what the room is called and who is in it stay the session's
            LobbyInfo session;
            session.quick = L.quick;
            session.code = L.code;
            std::copy(std::begin(L.name), std::end(L.name), session.name);
            std::copy(std::begin(L.reg), std::end(L.reg), session.reg);
            std::copy(std::begin(L.device), std::end(L.device), session.device);
            L = session;
        });
        activate();
        return;
    }
    if (s_pending_offline) {
        s_pending_offline = false;
        publish([](LobbyInfo& L) { L = LobbyInfo{}; });
        s_battle = BattleSetup{};
        s_rules = MatchRules{};
        s_session_pack = 0;
        s_session_wset.clear();
        room_set({});
        weapon_set_session({});
        s_session_moves.clear();
        buddy_rules_session(nullptr);
        buddy_pack_session(nullptr, 0);
        battle_maps::offer_all();   // every custom level of this machine again
        if (s_exit_after) { plog("netplay: the session is over: back to the launcher\n"); platform_request_quit(); }
        restore_settings();
        six_session(0);
    }
    if (!s_active) six_session(0);   // the reset that a battle on this PC with five or six teams comes and goes with
}

// the RAM fingerprint at fixed frames (the state at this frame boundary is the same on every machine)
static void frame_hash() {
    if (!s_frame || s_frame % HASH_EVERY) return;
    int k = (s_frame / HASH_EVERY) % 64;
    s_my_hash[k] = ram_hash();
    s_my_hash_frame[k] = s_frame;
    s_last_hash_frame = s_frame;
}

// every player's pad for this frame; the frame is done
static void frame_step() {
    s_gone_now = 0;
    if (s_active) {
        for (int k = 1; k < s_players; k++) if (gone(k) && s_frame >= s_from[k]) s_gone_now |= (u8)(1 << k);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            g_pads[p].buttons = 0;
            g_pads[p].connected = p < s_players;
            g_pads[p].lx = g_pads[p].ly = g_pads[p].rx = g_pads[p].ry = 0x80;
        }
        for (int p = 0; p < s_players; p++) {
            const NetInput& in = s_in[p][s_frame % RING];
            g_pads[p].buttons = in.buttons;
            g_pads[p].lx = in.lx; g_pads[p].ly = in.ly; g_pads[p].rx = in.rx; g_pads[p].ry = in.ry;
        }
        // the game's pause would stop the battle for everyone: no START reaches it in a battle (online_pause.cpp)
        if (online_battle_running())
            for (int p = 0; p < s_players; p++) g_pads[p].buttons &= (u16)~PAD_START;
    }
    if (s_frame % 600 == 0 && g_settings.log_level >= 2) plog("netplay: frame %u (vblank %llu)\n", s_frame, g_dbg_frames);
    // TB_NET_DESYNC=frame corrupts one RAM byte on player 2 (test harness: desync detection)
    static u32 corrupt_at = getenv("TB_NET_DESYNC") ? (u32)atoi(getenv("TB_NET_DESYNC")) : 0;
    if (corrupt_at && s_slot == 1 && s_frame == corrupt_at) g_ram[0x180] ^= 0x5A; // unused kernel area: harmless, but the fingerprint must differ
    s_frame++;
}

// The session's start. Nothing here waits for anyone: what a frame gets depends on the frame and the game's own
// state alone, so every machine arrives at the same frame in the same state, each in its own time: the one the first
// battle begins at (session_battle.cpp).
// False: the warp ended at this frame (on every machine), the lockstep goes on from it.
static bool warp_frame() {
    receive(); // a player leaving; the others' packets are their own made-up pads, or wait in the ring
    if (s_active) check_hashes();
    if (!s_active) return true;
    const NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
    if (!session_arrives()) {
        // as at power-on: the first `delay` frames have no input from anyone yet
        for (u32 f = s_frame; f < s_frame + (u32)s_delay; f++)
            for (int j = 0; j < s_players; j++) store(j, f, neutral);
        s_warp = false;
        for (int j = 0; j < MAX_PLAYERS; j++) s_last_rx[j] = s_drop_at[j] = now_ms();
        plog("netplay: in step from frame %u\n", s_frame);
        return false;
    }
    // stored right before it is used: a packet from a machine far ahead may have landed in this ring slot
    // (that machine sends it again while it waits)
    for (int j = 0; j < s_players; j++) store(j, s_frame, neutral);
    s_local_upto = s_frame;
    frame_hash();
    static u32 sent = 0; // the others see this machine is alive (and get its fingerprints)
    if (!s_ref.on && now_ms() - sent >= 100) { sent = now_ms(); send_inputs(); }
    frame_step();
    return true;
}

// at the start of a frame, after the packets that were waiting: how much of every player's input is in hand
void note_hand(u32 frame) {
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || dropped(j)) continue;
        const int v = std::min<int>((int)(known_upto(j) - frame), 30) * 8 * 256;
        s_hand[j] = s_hand_set ? s_hand[j] + (v - s_hand[j]) / 32 : v;
    }
    s_hand_set = true;
}

// How far this machine is ahead of the player it is most ahead of (see s_hand), in eighths of a frame, both ways together
int ahead_of_others() {
    int ahead = 0;
    for (int j = 0; j < s_players && s_hand_set; j++)
        if (j != s_slot && !dropped(j) && s_peer_hand[j] != HAND_NOT_TOLD) ahead = std::max(ahead, s_peer_hand[j] - s_hand[j] / 256);
    return ahead;
}

// ahead of a player: the frames to come are due that much later
void hold_back(int us) {
    if (platform_fast()) return;
    platform_pace_shift(us);
    s_stat_held_us += us;
}

const int REF_LATE_US = 500; // a frame that had to wait for its decided inputs: the next ones are due this much later
const u32 REF_RUSH_SEND_MS = 5;  // far behind: a packet to the server at most this often
const int REF_CHIP_FROM = 120;   // this far behind, the player is told that the game catches up
const int REF_RUSH_FROM = 3; // decided frames to run that start a catch-up (ref_sync's end)
bool ref_have(u32 f) { return s_ref.ring_frame[f % REF_HOLD] == f; }
int ref_hand() { // decided frames in hand, from the next one to run
    int n = 0;
    while (n < (int)REF_HOLD && ref_have(s_ref.need + (u32)n)) n++;
    return n;
}

// to the referee: this machine's newest inputs (each packet repeats the last REF_IN_MAX) and what it needs next
void ref_send(bool load) {
    u8 b[sizeof(tbm::RefIn) + tbm::REF_IN_MAX * tbm::REF_INPUT];
    tbm::RefIn in = {};
    in.type = tbm::REF_IN;
    in.player = (u8)s_slot;
    const bool timed = s_steps.is_on();
    const NetInput* const inputs = timed ? s_ref.timed : s_ref.hist;
    const u32 newest = timed ? s_ref.timed_next - 1 : s_ref.seq;
    in.count = (u8)std::min<u32>(timed ? s_ref.timed_n : s_ref.seq, tbm::REF_IN_MAX);
    in.flags = (u8)((load ? tbm::REF_LOADING : 0) | (timed ? tbm::REF_TIMED : 0));
    in.seq = newest;
    in.need = returning() ? tbm::REF_NO_FRAME : s_ref.need;
    in.clock = now_ms();
    in.rtt = (u16)std::min<u32>(s_ref.rtt, 0xFFFF);
    in.hash_frame = s_last_hash_frame;
    in.hash = s_last_hash_frame ? s_my_hash[(s_last_hash_frame / HASH_EVERY) % 64] : 0;
    memcpy(b, &in, sizeof in);
    for (u32 k = 0; k < in.count; k++)
        memcpy(b + sizeof in + k * tbm::REF_INPUT, &inputs[(newest - in.count + 1 + k) % tbm::REF_IN_MAX], tbm::REF_INPUT);
    send_raw(b, (int)(sizeof in + in.count * tbm::REF_INPUT), virt(tbm::REF_MEMBER));
    s_ref.sent_at = in.clock;
}

void ref_dropped() { // the server says why (servers before 117 don't)
    const char* why = "the match server dropped this machine (silent or too far behind)";
    switch (s_ref.out_why) {
    case tbm::REF_WHY_NEVER_CAME: why = "this machine never reached the match server"; break;
    case tbm::REF_WHY_SILENT: why = "the match server stopped hearing this machine (connection lost)"; break;
    case tbm::REF_WHY_TOO_FAR:
    case tbm::REF_WHY_BEHIND: why = "this machine fell too far behind the others (slow PC or connection)"; break;
    case tbm::REF_WHY_LOADING: why = "this machine took too long to load"; break;
    case tbm::REF_WHY_DESYNC:
        session_watch_apart();
        why = "this machine's game went out of step with the others (desync)";
        break;
    default: break;
    }
    end_session(why, nullptr, BYE_LOST);
}

// The words of a wait for the server, or of the catch-up after it: the game shows no new picture meanwhile, so the last
// one is drawn again with them. nullptr: the wait is over. TB_SHOT_WAIT as in wait_chip.
void ref_chip(const char* text) {
    static const char* const shot_env = hidden_run() ? getenv("TB_SHOT_WAIT") : nullptr;
    static bool shot_done = false;
    if (!text) {
        if (s_ref.chip_up) notice_status(nullptr);
        s_ref.chip_up = false;
        return;
    }
    const u32 now = now_ms();
    if (s_ref.chip_up && now - s_ref.chip_at < WAIT_CHIP_MS) return;
    if (!s_ref.chip_up) {
        s_ref.chip_from = now;
        shot_done = false;
    }
    s_ref.chip_up = true;
    s_ref.chip_at = now;
    notice_status(text);
    const bool shot = shot_env && !shot_done && now - s_ref.chip_from >= (u32)atoi(shot_env);
    shot_done |= shot;
    platform_reshow(shot);
}

// This machine's seat is lost (tbm::SEAT_LOST) and no other player's copy of the match can bring it back: it leaves. The
// server does not say which of the two reasons it is: a machine that misses nearly all the server holds was away for too
// long, any other one was outvoted as different.
void leave_lost_seat() {
    const u32 missing = s_ref.server_next - s_ref.need;
    const u32 nearly_all = (SEAT_KEPT_MS - SEAT_AWAY_MS) * 1000u / s_ref_frame_us;
    const bool away_too_long = missing < 0x80000000u && missing > nearly_all;
    s_ref.out_why = away_too_long ? tbm::REF_WHY_SILENT : tbm::REF_WHY_DESYNC;
    ref_dropped();
}

// With kept seats: ends the session when there is nothing left to wait for. True: it ended.
bool ref_wait_is_over() {
    const u32 now = now_ms();
    bool anyone_else = false;
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || gone(j)) continue;
        const u8 bit = (u8)(1 << j);
        const bool away = s_ref.seat[j] == tbm::SEAT_AWAY && !(s_ref.seat_expired & bit);
        if (away && now - s_ref.away_at[j] > seat_kept_ms() - SEAT_AWAY_MS) {
            s_ref.seat_expired |= bit;
            plog("netplay: player %d was away for longer than its seat is kept\n", j + 1);
            notice_player(j, false);
        }
        anyone_else |= !(s_ref.seat_expired & bit);
    }
    if (!anyone_else) {
        end_session("the other players left", nullptr, BYE_LOST);
        return true;
    }
    const bool host_expired = s_ref.seat_expired & 1;
    if (host_expired && session_between_battles()) { // the next battle is player 1's choice
        end_session("the host left", nullptr);
        return true;
    }
    return false;
}

// With kept seats, while the server is silent: how long this player's own seat is still kept.
void show_server_wait(u32 silent_ms) {
    if (silent_ms <= SERVER_WAIT_TOLD_MS || silent_ms >= seat_kept_ms()) return;
    const u32 seconds_left = (seat_kept_ms() - silent_ms + 999) / 1000;
    char text[96];
    snprintf(text, sizeof text, "Connection lost: trying again\nYour place is kept for about %u s", seconds_left);
    ref_chip(text);
}

// ---- the match from another player (REF_SYNC, tbmatch_proto.h)
// A machine whose seat is lost (away for longer than the server holds the decided frames, or its match differs from the
// others') cannot play its own way back. The server picks a player who plays on: that machine takes a snapshot of its
// match (snapshot.h) and sends it while it goes on playing. This one stands still at the fixed point of its own battle,
// puts the snapshot in, and then runs the decided frames it lacks faster, as after a short absence.
// A snapshot can be put back only in the battle it was taken in. Outside a battle there is no fixed point and nothing to
// take, so a machine that loses its seat there leaves, as all did before.
namespace {
const u32 SYNC_SAY_MS = 500;            // what this machine has to tell the server about it is said this often
const u32 SYNC_FORGET_MS = 2000;        // the server says REF_SYNC twice a second: without it for this long, it is over
const u32 FIXED_POINT_MS = 3000;        // a running battle comes to its fixed point well within this
const u32 TAKE_MATCH_MS = 120000;       // all tries together; the server gives one try a minute at most
const u32 MATCH_BYTES_MOST = 24u << 20; // no snapshot is longer (snapshot.cpp)
const u32 RETURN_MS = 90000;            // a game that was closed: from its start into the battle

struct MatchHead {                      // before the packed snapshot
    BattleBytes setup;                  // the battle it is of, for a game that was closed
    u8 unused[4];                       // 0
    u64 battle;                         // SyncSession::battle of the machine that sends it
    u64 ram;                            // the RAM's fingerprint in the snapshot
};
struct SyncSession {
    u64 battle = 0;                     // this battle's name: the RAM's fingerprint at its first step, alike everywhere
    bool returns = false;               // this game was closed: it has no match yet
    bool knows_battle = false;          // ... but has been told which battle the others are in
    u8 kind = tbm::SYNC_MATCH;          // what is passed in the RefSync below: a tbm::SyncKind
    u32 id = 0;                         // the RefSync this machine takes part in (0: none)
    u32 newest_id = 0;                  // of all so far: a late packet must not start an old one again
    bool gives = false;                 // it sends the match (else it gets it)
    bool given = false;                 // ... and has taken the snapshot
    bool taken = false;                 // the snapshot that came is in
    u8 other_member = 0;                // the other machine's seat in the room, for SYNC_DATA
    u32 after = 0;                      // the snapshot must be of a later decided frame than this
    u32 bytes_per_second = 0;           // the sender's limit
    u32 heard_at = 0, said_at = 0;      // the server's last word about it, and this machine's
    u32 lost_at = 0;                    // when this machine began to look for its fixed point (0: its seat is not lost)
    std::future<std::vector<u8>> packing; // the snapshot made small, on a thread of its own: the sender plays on
    PieceSender sender;
    PieceReceiver receiver;
};
SyncSession s_sync;
void sync_reset() { s_sync = SyncSession(); }
bool returning() { return s_sync.returns; }
void return_begin() {
    s_returned = false;
    s_sync.returns = true;
    s_ref.keep = s_ref.own_seat_lost = true;
}

// the session goes on without this transfer; what lasts longer than one stays
void sync_over() {
    SyncSession next;
    next.battle = s_sync.battle;
    next.returns = s_sync.returns;
    next.knows_battle = s_sync.knows_battle;
    next.newest_id = s_sync.newest_id;
    next.lost_at = s_sync.lost_at;
    s_sync = std::move(next);
}

void sync_told(const u8* packet) {
    tbm::RefSync told;
    memcpy(&told, packet, sizeof told);
    if (told.id == s_sync.id && !told.on) {
        sync_over();
        return;
    }
    const u32 now = now_ms();
    if (told.id == s_sync.id) s_sync.heard_at = now;
    const bool for_this_machine = told.from == s_slot || told.to == s_slot;
    if (!told.on || !for_this_machine || told.id <= s_sync.newest_id) return;
    sync_over();
    s_sync.id = s_sync.newest_id = told.id;
    s_sync.kind = told.kind;
    s_sync.gives = told.from == s_slot;
    s_sync.other_member = s_sync.gives ? told.to_member : told.from_member;
    s_sync.after = told.after;
    s_sync.bytes_per_second = told.rate * 1024u;
    s_sync.heard_at = now;
    s_sync.receiver.start(told.id, now);
    plog("netplay: sync %u: this machine %s the %s, player %d %s it\n", told.id, s_sync.gives ? "sends" : "gets",
         told.kind == tbm::SYNC_START ? "battle's name" : "match",
         (s_sync.gives ? told.to : told.from) + 1, s_sync.gives ? "gets" : "sends");
}

void sync_packet(int from_member, const u8* packet, size_t size) {
    if (!s_sync.id || from_member != s_sync.other_member) return;
    if (!s_sync.gives) {
        s_sync.receiver.piece(packet, size, now_ms());
        return;
    }
    MissingPacket report;
    if (size != sizeof report) return;
    memcpy(&report, packet, sizeof report);
    s_sync.sender.missing(report, now_ms());
}

void sync_send(const void* packet, size_t size) {
    if (!packet_lost()) mm_relay(s_sync.other_member, packet, (int)size, tbm::T_SYNC_DATA);
}

void sync_say(tbm::SyncState state) {
    tbm::RefSyncState word = {};
    word.type = tbm::REF_SYNC_STATE;
    word.player = (u8)s_slot;
    word.state = state;
    const bool wants_battle = s_sync.returns && !s_sync.knows_battle;
    word.kind = state != tbm::SYNC_WANT ? s_sync.kind : wants_battle ? tbm::SYNC_START : tbm::SYNC_MATCH;
    word.id = state == tbm::SYNC_WANT ? 0 : s_sync.id;
    word.need = s_ref.need;
    send_raw(&word, sizeof word, virt(tbm::REF_MEMBER));
    s_sync.said_at = now_ms();
}

bool sync_forgotten() { return s_sync.id && now_ms() - s_sync.heard_at > SYNC_FORGET_MS; }

// The machine that sends: once a frame, and while it waits for one.
void sync_give() {
    if (sync_forgotten()) sync_over();
    if (!s_sync.gives) return;
    const u32 now = now_ms();
    if (!s_sync.given) {                // it is taken at the next fixed point (give_match), which may be a menu away
        if (now - s_sync.said_at > SYNC_SAY_MS) sync_say(tbm::SYNC_WAIT);
        return;
    }
    if (s_sync.packing.valid()) {
        if (s_sync.packing.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        std::vector<u8> block = s_sync.packing.get();
        plog("netplay: sync %u: %u KB to send\n", s_sync.id, (u32)(block.size() / 1024));
        s_sync.sender.start(s_sync.id, std::move(block), s_sync.bytes_per_second, now);
    }
    u8 packet[PIECE_PACKET_MOST];
    while (const size_t size = s_sync.sender.next_packet(packet, now)) sync_send(packet, size);
}

// What netplay_snap keeps, for when another moment's snapshot is put in and the session stays where it is
std::vector<u8> session_now() {
    std::vector<u8> session;
    Snap snap(session, false);
    netplay_snap(snap);
    return session;
}
void session_back(std::vector<u8>& session) {
    Snap snap(session, true);
    netplay_snap(snap);
}

// The battle as its settled steps left it: the session's frame is theirs already
void with_settled_match(const std::function<void()>& use) {
    std::vector<u8> session = session_now();
    s_steps.with_settled_battle([&] {
        session_back(session);
        use();
    });
}

// ... at the fixed point: a snapshot of it, with its head, which `packing` makes small. False: it cannot be taken now
bool take_snapshot(std::future<std::vector<u8>>& packing) {
    std::vector<u8> match;
    MatchHead head = {battle_bytes(session_battle()), {}, s_sync.battle, 0};
    bool whole = false;
    const auto take = [&] {
        whole = snapshot_save(match);
        head.ram = ram_hash();
    };
    if (s_steps.is_on()) with_settled_match(take);
    else take();
    if (!whole) return false;
    packing = std::async(std::launch::async, [head, plain = std::move(match)] {
        std::vector<u8> block(sizeof head);
        memcpy(block.data(), &head, sizeof head);
        const std::vector<u8> packed = pack_bytes(plain);
        block.insert(block.end(), packed.begin(), packed.end());
        return block;
    });
    return true;
}

// ... for the player the server names
void give_match() {
    const bool late_enough = (s32)(s_ref.need - s_sync.after) > 0;
    if (!s_sync.gives || s_sync.given || !late_enough) return;
    const BattleBytes setup = battle_bytes(session_battle());
    if (s_sync.kind == tbm::SYNC_START) {
        s_sync.given = true;
        s_sync.sender.start(s_sync.id, std::vector<u8>(setup.begin(), setup.end()), s_sync.bytes_per_second, now_ms());
        return;
    }
    s_sync.given = take_snapshot(s_sync.packing);
    if (s_sync.given) plog("netplay: sync %u: the match as it is before decided frame %u\n", s_sync.id, s_ref.need);
}

// What this machine knew of its own match no longer holds once another one's is in.
void forget_own_match() {
    memset(s_my_hash_frame, 0, sizeof s_my_hash_frame);
    memset(s_peer_hash_frame, 0, sizeof s_peer_hash_frame);
    s_last_hash_frame = 0;
    s_ref.desync_at = 0;
    s_ref.rush = s_ref.carrying = s_ref.was_load = false;
}

bool head_of(const std::vector<u8>& block, MatchHead& head) {
    if (block.size() < sizeof head) return false;
    memcpy(&head, block.data(), sizeof head);
    return true;
}

// The snapshot after its head goes in. False: it cannot, and this machine's battle may be spoilt.
bool load_snapshot(const std::vector<u8>& block, const MatchHead& head) {
    const std::vector<u8> packed(block.begin() + sizeof head, block.end());
    std::vector<u8> match;
    return unpack_bytes(packed, match, MATCH_BYTES_MOST) && snapshot_load(match) && ram_hash() == head.ram;
}

// The match that came goes in. False: as above.
bool put_match_in() {
    const std::vector<u8>& block = s_sync.receiver.block();
    MatchHead head;
    if (!head_of(block, head)) return false;
    const bool same_battle = s_sync.returns ? head.setup == battle_bytes(s_battle) : head.battle == s_sync.battle;
    if (!same_battle) {
        plog("netplay: sync %u: the others are in another battle\n", s_sync.id);
        return false;
    }
    if (!load_snapshot(block, head)) return false;
    forget_own_match();
    s_sync.battle = head.battle;
    s_sync.returns = false;
    plog("netplay: sync %u: the match is in, from frame %u (%u to catch up)\n", s_sync.id, s_ref.need,
         s_ref.server_next - s_ref.need);
    return true;
}

// A game that was closed: the battle the others are in came. False: it is not one it could go to by itself.
bool learn_battle() {
    const std::vector<u8>& block = s_sync.receiver.block();
    if (block.size() != sizeof(BattleBytes)) return false;
    BattleBytes bytes;
    std::copy(block.begin(), block.end(), bytes.begin());
    const BattleSetup setup = battle_from(bytes);
    if (!setup.on) return false;
    s_battle = setup;
    s_sync.knows_battle = true;
    plog("netplay: the others are in a battle of type %d on map %d\n", setup.type, setup.map);
    return true;
}

// A server that says nothing may not know where this machine is: its address changed, or the message that said so was lost when
// it took its seat back. False: the room is gone, and the session is over with it
bool bind_again_if_silent() {
    constexpr u32 SILENT_MS = 1000;
    const u32 now = now_ms();
    if (now - s_ref.heard_at <= SILENT_MS || now - s_mm.last_bind <= SILENT_MS) return true;
    if (s_ref.keep && s_mm.error == tbm::ERR_NOT_MEMBER) { // the answer to the last one
        end_session("connection to the match server lost", nullptr, BYE_LOST);
        return false;
    }
    s_mm.error = 0; // so that one seen above answers this message
    mm_member(tbm::T_RELAY_BIND);
    s_mm.last_bind = now;
    return true;
}

// The machine that gets it, while it stands at its fixed point: one round of asking, taking and telling.
// False: it cannot be put in.
bool take_pieces() {
    if (sync_forgotten()) sync_over();
    const u32 now = now_ms();
    const bool say = now - s_sync.said_at > SYNC_SAY_MS;
    if (s_sync.id && !s_sync.taken && s_sync.receiver.complete()) {
        s_sync.taken = s_sync.kind == tbm::SYNC_START ? learn_battle() : put_match_in();
        sync_say(s_sync.taken ? tbm::SYNC_DONE : tbm::SYNC_FAILED);
        return s_sync.taken;
    }
    if (say && s_sync.returns) ref_send(false); // the server gives a seat back on an input packet's word
    if (say) sync_say(s_sync.taken ? tbm::SYNC_DONE : tbm::SYNC_WANT); // it also tells that this machine is here
    MissingPacket report;
    if (s_sync.id && s_sync.receiver.report_due(report, now)) sync_send(&report, sizeof report);
    return true;
}

// ... until the server gives the seat back, or it is of no use. A game that was closed first gets the battle's name.
void take_match() {
    const u32 began = now_ms();
    const bool wants_battle = s_sync.returns && !s_sync.knows_battle;
    while (s_ref.own_seat_lost && !(wants_battle && s_sync.knows_battle)) {
        receive();
        if (!s_active) return;
        if (s_ref.out) { ref_dropped(); return; }
        if (!bind_again_if_silent()) return;
        const bool silent = now_ms() - s_ref.heard_at > SEAT_KEPT_MS;
        if (silent || now_ms() - began > TAKE_MATCH_MS || !take_pieces()) {
            leave_lost_seat();
            return;
        }
        char text[96];
        snprintf(text, sizeof text, "Getting the match from another player\n%d%%", s_sync.receiver.percent());
        ref_chip(text);
        if (!idle(5)) return; // closing: the quit path ends the session
    }
}

// A frame of a machine whose seat is lost: its battle runs on, with nobody's buttons, to the fixed point where the
// others' match can go in (netplay_fixed_point). What these frames do is thrown away with the rest of it.
void lost_seat_frame() {
    const u32 now = now_ms();
    if (!s_sync.lost_at) {
        s_sync.lost_at = std::max<u32>(now, 1);
        plog("netplay: this machine's seat is lost at frame %u: it needs the others' match\n", s_ref.need);
    }
    if (s_sync.returns && !s_sync.knows_battle) {
        take_match();
        if (!s_sync.knows_battle) return;
    }
    if (s_sync.returns && now - s_ref.sent_at > SYNC_SAY_MS) ref_send(false); // this machine is here
    s_ref.rush = s_sync.returns;        // the way to the battle: unseen and as fast as it goes
    if (now - s_sync.lost_at > (s_sync.returns ? RETURN_MS : FIXED_POINT_MS)) {
        leave_lost_seat();
        return;
    }
    receive();
    if (!s_active) return;
    if (s_ref.out) { ref_dropped(); return; }
    if (!bind_again_if_silent()) return;
    const NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
    for (int p = 0; p < s_players; p++) store(p, s_frame, neutral);
    frame_step();
}
} // namespace

static void steps_fixed_point();
static void steps_end();
static void direct_fixed_point();
namespace { void direct_end(); }
void netplay_fixed_point(bool first_step) {
    if (!s_active) return;
    if (first_step) s_sync.battle = ram_hash(); // the level is loaded in it, and with it what the port keeps of a battle outside a snapshot
    if (!s_ref.on) {
        if (first_step || !s_by_steps) return;
        if (!match_is_left()) direct_fixed_point();
        else if (s_steps.is_on()) direct_end();
        return;
    }
    touch_saved_session();
    if (first_step) return;
    if (s_steps.is_on() && match_is_left()) steps_end();
    give_match();
    if (s_ref.own_seat_lost) {
        take_match();
        s_steps.drop();                 // what it had of its own match is gone
    }
    if (s_active && s_by_steps && !match_is_left()) steps_fixed_point();
}

void netplay_snap(Snap& s) {
    s.section("NETP");
    s.value(s_frame);
    s.value(s_ref.need);
    s.value(s_ref.host_out);
    s.value(s_drop);
    s.value(s_gone);
    s.value(s_left);
    s.value(s_from);
    s.value(g_six_pick);
}

// Waits until the server's word that `is_here` looks for has come
enum WaitEnd { IS_HERE, SEAT_IS_LOST, SESSION_ENDED };
template <class IsHere> static WaitEnd wait_for_server(IsHere is_here) {
    const u32 wait_start = now_ms();
    // The server is lost when it has not answered for PEER_TIMEOUT (SEAT_KEPT_MS if it keeps seats) while this machine
    // was asking. Time this machine spent elsewhere does not count: the start's warp (the server is not asked during it; on a slow or
    // busy PC it can take longer than that), or a stall (a suspended process, a starved PC).
    u32 asked_from = wait_start, last = wait_start;
    bool warned = false;
    for (;;) {
        receive();
        if (!s_active) return SESSION_ENDED;
        check_hashes();
        if (!s_active) return SESSION_ENDED;
        if (s_ref.out) { ref_dropped(); return SESSION_ENDED; }
        if (s_ref.keep && ref_wait_is_over()) return SESSION_ENDED;
        if (s_ref.own_seat_lost) return SEAT_IS_LOST;
        sync_give();
        if (is_here()) return IS_HERE;
        const u32 now = now_ms();
        if (now - last > 1000) asked_from = now; // this machine stood still: it asks again from now
        last = now;
        if (now - s_ref.sent_at > 30) ref_send(false);
        if (!bind_again_if_silent()) return SESSION_ENDED;
        const u32 longest_wait = s_ref.keep ? seat_kept_ms() : PEER_TIMEOUT;
        const u32 silent = now - s_ref.heard_at;
        if (s_ref.keep) show_server_wait(silent);
        if (silent > longest_wait && now - asked_from > longest_wait) {
            end_session("connection to the match server lost", "", BYE_LOST);
            return SESSION_ENDED;
        }
        if (now - wait_start > 1000 && !warned) {
            set_title("Team Buddies - Waiting for the match server...");
            warned = true;
            s_ref.title_at = 0;         // the usual one again as soon as the wait is over
        }
        if (!idle(5)) return SESSION_ENDED; // closing: the quit path ends the session
    }
}

// The server says who is out from its next frame on. False: the session is over with it
static bool players_out(const tbm::RefDecided& d) {
    for (int p = 0; p < s_players; p++) {
        const u8 bit = (u8)(1 << p);
        if (!(d.gone & bit) || gone(p)) continue;
        if (p == s_slot) { ref_dropped(); return false; }
        // player 1 picks the next battle: out between two, the session ends; out in a battle, the battle goes on to its
        // end (its pad neutral, as any player's who is out) and the wait for the next one ends the session (netplay_sync)
        if (p == 0 && session_between_battles()) { end_session("the host left", nullptr); return false; }
        if (p == 0) s_ref.host_out = true;
        s_drop |= bit;
        s_gone |= bit;
        s_from[p] = s_frame;
        s_peer_hash_frame[p] = 0;
        plog("netplay: player %d is out from frame %u (the referee's word): the others play on\n", p + 1, s_frame);
        notice_player(p, false);
        bool others = false;
        for (int j = 0; j < s_players; j++) if (j != s_slot && !gone(j)) others = true;
        if (!others) {
            end_session("the other players left", nullptr, BYE_LOST);
            return false;
        }
    }
    return true;
}

static void show_title() {
    const u32 now = now_ms();
    if (now - s_ref.title_at <= 2000 || !s_active) return;
    s_ref.title_at = now;
    set_title("Team Buddies - Online as player %d of %d%s", s_slot + 1, s_players, s_ref.on ? " (server referee)" : "");
}

static void show_catching_up(bool is_behind) { ref_chip(s_ref.keep && is_behind ? "Catching up with the others" : nullptr); }

// One frame of a session with a referee (netplay_sync, after the warp).
static void ref_sync() {
    const NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
    if (s_ref.out) { ref_dropped(); return; }
    if (s_ref.keep && ref_wait_is_over()) return;
    if (s_ref.own_seat_lost) { lost_seat_frame(); return; }
    s_sync.lost_at = 0;
    sync_give();
    frame_hash();
    if (loading::is_under_way()) { // no decided frame: neutral pads, as fast as this machine loads
        receive();
        if (!s_active) return;
        check_hashes();
        if (!s_active) return;
        // A machine that is behind comes to a load the others have left already. Its load holds the clock (and
        // with it the others) only once it has lasted LOAD_HOLD_MS: a short one is caught up afterwards.
        const u32 now = now_ms(), due = s_ref.server_next - s_ref.need;
        if (!s_ref.was_load) s_ref.load_at = now;
        const bool late = !s_ref.free_clock && due >= 2 && due < 0x80000000u && now - s_ref.load_at < LOAD_HOLD_MS;
        if (!s_ref.was_load || now - s_ref.sent_at >= LOAD_SEND_MS) ref_send(!late);
        s_ref.was_load = true;
        s_ref.rush = false;
        for (int j = 0; j < s_players; j++) store(j, s_frame, neutral);
        frame_step();
        return;
    }
    s_ref.was_load = false;
    // 1. this machine's pad: one sample per frame it runs at its own pace (a frame run to catch up takes none: the
    //    server has already filled that time). The server holds 2 or more of them: one is held back and merged into
    //    the next, so a short press is not lost.
    if (!s_ref.rush) {
        const PadState& lp = g_pads[0];
        NetInput li = {lp.buttons, lp.lx, lp.ly, lp.rx, lp.ry};
        if (s_ref.carrying) li.buttons |= s_ref.carry.buttons;
        if (s_ref.queue >= 2 && !s_ref.free_clock && s_ref.need - s_ref.held_at > 10) {
            s_ref.carry = li;
            s_ref.carrying = true;
            s_ref.held_at = s_ref.need;
            s_ref.held_n++;
        } else {
            s_ref.carrying = false;
            s_ref.hist[++s_ref.seq % tbm::REF_IN_MAX] = li;
        }
    }
    // far behind, the frames run faster than the server takes packets
    const bool far_behind = s_ref.rush && s_ref.server_next - s_ref.need >= REF_HOLD;
    if (!far_behind || now_ms() - s_ref.sent_at >= REF_RUSH_SEND_MS) ref_send(false);
    ping_send(); // the ping chip, once a second
    // TB_NET_SLOW=ms (hidden test runs): every frame this machine shows takes that much longer, a PC too slow
    // to draw at full speed. After the send: the server hears at once that a load is over.
    static const int slow = hidden_run() && getenv("TB_NET_SLOW") ? atoi(getenv("TB_NET_SLOW")) : 0;
    if (slow > 0 && !s_ref.rush) std::this_thread::sleep_for(std::chrono::milliseconds(slow));
    // 2. the decided inputs for this frame
    const auto t0 = std::chrono::steady_clock::now();
    const WaitEnd wait = wait_for_server([] { return ref_have(s_ref.need); });
    if (wait == SEAT_IS_LOST) lost_seat_frame();
    if (wait != IS_HERE) return;
    const auto waited = std::chrono::steady_clock::now() - t0;
    const u64 us = (u64)std::chrono::duration_cast<std::chrono::microseconds>(waited).count();
    s_ref.wait_us += us;
    if (us > s_ref.wait_max_us) s_ref.wait_max_us = us;
    // The decided frame was not here when this frame was due (a display a little faster than the server's clock, or
    // a longer way to the server): the frames to come are due a little later, until they are in hand when wanted.
    if (us > 1000 && !s_ref.free_clock && !platform_fast()) platform_pace_shift(REF_LATE_US);
    // 3. every player's pad for this frame, as decided
    const tbm::RefDecided d = s_ref.ring[s_ref.need % REF_HOLD];
    for (int p = 0; p < s_players; p++) {
        const u8 bit = (u8)(1 << p);
        NetInput in = neutral;
        if (!((d.gone | d.idle) & bit)) memcpy(&in, d.in[p], sizeof in);
        if (d.idle & bit) s_stall_at[p] = now_ms() | 1; // the ping chip's mark: the server has nothing from it
        store(p, s_frame, in);
    }
    if (!players_out(d)) return;
    s_ref.need++;
    frame_step();
    // 3 or more decided frames to run (in hand, or decided by the server and still on their way: a packet holds
    // 12 at most): this machine is behind. One extra frame at a time (every other frame unpaced and not shown:
    // gpu_vblank); far behind, all of them. 2 stays: that one frame in hand takes a late packet without a wait
    // (with vsync a wait costs a shown frame, and each catch-up frame one more).
    const int hand = ref_hand();
    const u32 due = s_ref.server_next - s_ref.need;
    const int behind = std::max<int>(hand, due < 0x80000000u ? (int)std::min<u32>(due, 1000) : 0);
    s_ref.rush = !s_ref.free_clock && behind >= REF_RUSH_FROM && (behind > 10 || !s_ref.rush);
    s_ref.rushed += s_ref.rush;
    if (s_ref.rush) (hand >= behind ? s_ref.rushed_hand : s_ref.rushed_due)++;
    const int told_from = s_ref.chip_up ? REF_RUSH_FROM : REF_CHIP_FROM; // once said, it stays until this machine is level
    show_catching_up(s_ref.rush && behind >= told_from);
    show_title();
    if (s_ref.need % 600 == 0 && g_settings.log_level >= 2) {
        plog("netplay: referee: decided frame %u, %d in hand, the server holds %u of this machine's inputs, "
             "ping %u ms, waited %.1f ms in all (longest %.1f), held back %u, caught up %u "
             "(in hand %u, on the way %u)\n", s_ref.need, hand,
             s_ref.queue, s_ref.rtt == 0xFFFF ? 0 : s_ref.rtt, s_ref.wait_us / 1000.0, s_ref.wait_max_us / 1000.0,
             s_ref.held_n, s_ref.rushed, s_ref.rushed_hand, s_ref.rushed_due);
        s_ref.wait_us = s_ref.wait_max_us = 0;
    }
}

// Waits for the other players' pads. missing(): after each round of packets, the player whose pads are lacking, NOBODY when none is.
// Who says nothing for PEER_TIMEOUT is out. The session may end in it (s_active); false: the game is closing
const int NOBODY = -1;
template <class Missing> static bool wait_for_players(bool load, Missing missing) {
    const u32 wait_start = now_ms();
    const u64 began = now_us();
    bool warned = false, chip = false, stalled = false;
    int waited_for = NOBODY;
    for (;;) {
        if (!s_active) break;
        receive();
        if (!s_active) break;
        check_hashes();
        if (!s_active) break;
        const u32 now = now_ms();
        if (s_drop && s_slot == 0) { settle(now); if (!s_active) break; }
        const int lacks = missing();
        if (lacks == NOBODY) break;
        waited_for = lacks;
        if (now - s_sent_at > (load ? LOAD_SEND_MS - 1 : 30)) send_inputs();
        if (now - wait_start > 1000 && !stalled) { // diagnostic: what this machine has of everyone, and when it last heard them
            stalled = true;
            std::string l;
            char b[96];
            for (int j = 0; j < s_players; j++) {
                if (j == s_slot) continue;
                snprintf(b, sizeof b, " player %d up to %u (its own %u) heard %u ms ago%s;", j + 1, known_upto(j), s_rx_upto[j],
                         now - s_last_rx[j], dropped(j) ? " (out)" : "");
                l += b;
            }
            plog("netplay: frame %u%s waits for player %d, own inputs up to %u:%s\n", s_frame, load ? " (a load)" : "", lacks + 1,
                 s_local_upto, l.c_str());
        }
        if (now - wait_start > 1000 && !warned && !dropped(lacks)) { set_title("Team Buddies - Waiting for player %d...", lacks + 1); warned = true; }
        if (now - wait_start > 1000 && !dropped(lacks)) { wait_chip(lacks, now, now - wait_start); chip = true; }
        if (s_slot == 0) {
            // a silent player is out; the others play on
            for (int j = 1; j < s_players && s_active; j++)
                if (!dropped(j) && now - s_last_rx[j] > PEER_TIMEOUT) host_drop(j, false);
            if (!s_active) break;
        } else {
            if (now - s_last_rx[0] > PEER_TIMEOUT) { end_session("connection to the host lost", "", BYE_LOST); break; }
            // the players this machine reaches directly and does not hear: the host is told
            s_deaf = deaf_mask(now);
        }
        if (!idle(5)) return false; // closing: the quit path ends the session
    }
    if (waited_for != NOBODY) {
        const u64 us = now_us() - began;
        s_stat_wait_us[waited_for] += us;
        if (us >= STALL_WAIT_US) s_stall_at[waited_for] = now_ms() | 1; // the ping chip's stall mark
        s_stat_wait_max_us = std::max(s_stat_wait_max_us, us);
    }
    if (warned && s_active) set_title("Team Buddies - Online");
    if (chip) notice_status(nullptr); // fades out over the frames that run again
    return true;
}

// ---------------------------------------------------------------- a battle that does not wait for the others' pads
// The battle's turns are played one after the other, each with this player's pad and a guess of the others' (online_battle.h).
// s_frame is that of the settled steps: what is known of the session (who is out, the fingerprints) never rests on a guess.
//
// With the referee they are played at the server's pace. The server hears for which frames this machine's pads are, and the machine keeps far enough
// ahead of the server that they are there in time. s_ref.need is that of the settled steps, as s_frame.
//
// Without it (direct_fixed_point) each player alone decides its own pads: they are in s_in, by the session's frame, and what is
// there has been sent and never changes. A frame is settled once everyone's are in, and all machines play it with the same. The
// one thing that is not a player's own word is from which frame somebody who left has no pad: that is the host's (settle).
namespace {
const NetInput AT_REST = {0, 0x80, 0x80, 0x80, 0x80};
const int STEPS_LEAD = 2;               // frames the server should hold of this machine's pads, for packets that are late
const int STEPS_LEAD_SPARE = 1;         // so many more are let be
const u32 STEPS_A_LOOK = 8;             // the pace is set anew after so many steps, by the fewest frames the server held
const s32 STEPS_BEHIND = 4;             // so many frames behind the server the machine catches up unpaced

struct StepsState {
    u32 session_frame_less = 0;         // s_frame less the server's frame, the same for the whole battle
    u32 to_print = 0;                   // the server's frame of the next step to look at for a fingerprint
    // this player's pad since the last step
    NetInput own = AT_REST;
    bool is_fresh = false;              // it was read since then
    // the pace
    u32 looks = 0;
    int least_held = 0, shift_us = 0;
    u64 wait_us = 0, wait_max_us = 0;   // since the last line of the log
} s_steps_state;

bool is_command(const NetInput& in) { return (in.buttons & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) == (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT); }

// A step takes what was pressed in any of its frames. An order for the port (player_commands_apply) uses the buttons for
// something else: it goes alone
void read_own_pad() {
    NetInput& own = s_steps_state.own;
    const PadState& pad = g_pads[0];
    NetInput now = {pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry};
    if (s_steps_state.is_fresh && is_command(own)) return;
    if (s_steps_state.is_fresh && !is_command(now)) now.buttons |= own.buttons;
    own = now;
    s_steps_state.is_fresh = true;
}

NetInput take_own_pad() {
    if (!s_steps_state.is_fresh && is_command(s_steps_state.own)) s_steps_state.own = AT_REST;   // an order is given once
    s_steps_state.is_fresh = false;
    return s_steps_state.own;
}

// Nobody's START reaches a battle online: it would stop the battle for everyone (online_pause.cpp)
RollbackPad rollback_pad(const NetInput& in) { return {(u16)(in.buttons & ~PAD_START), in.lx, in.ly, in.rx, in.ry}; }

// TB_NET_DESYNC=frame[,players] (test harness): for a second the machines of those players ("13": the host's and player 3's; player
// 2's when none is said) take everyone's directions for other ones; each for different ones when a "d" follows, and every 12 s when
// an "r" does. What they know is wrong then, and stays: a wrong guess, or memory spoilt between two steps, would be put right
RollbackPad after_test_desync(u32 frame, int player, RollbackPad pad) {
    static const u32 at = getenv("TB_NET_DESYNC") ? (u32)atoi(getenv("TB_NET_DESYNC")) : 0;
    static const char* const comma = at ? strchr(getenv("TB_NET_DESYNC"), ',') : nullptr;
    static const std::string who = comma ? comma + 1 : "2";
    static const bool misreads = who.find((char)('1' + s_slot)) != std::string::npos;
    static const bool each_another = who.find('d') != std::string::npos, again = who.find('r') != std::string::npos;
    if (!at || !misreads || frame < at || (again ? (frame - at) % 600 : frame - at) >= 50) return pad;
    if (!each_another || player % 3 == s_slot % 3) pad.buttons ^= PAD_UP | PAD_LEFT;
    return pad;
}

StepPads step_pads(u32 frame, const tbm::RefDecided& d) {
    StepPads pads;
    pads.gone = d.gone;
    for (int p = 0; p < s_players; p++) {
        if ((d.gone | d.idle) >> p & 1) continue;
        NetInput in;
        memcpy(&in, d.in[p], sizeof in);
        pads.pad[p] = after_test_desync(frame, p, rollback_pad(in));
    }
    return pads;
}

void note_fingerprints() {
    u32& frame = s_steps_state.to_print;
    for (; (s32)(s_steps.settled_frame() - frame) >= 0 && (s32)(s_steps.next_frame() - frame) > 0; frame += OnlineBattle::FRAMES_A_STEP) {
        const u32 session_frame = frame + s_steps_state.session_frame_less;
        if (session_frame % HASH_EVERY >= OnlineBattle::FRAMES_A_STEP) continue;
        const u32 k = (session_frame / HASH_EVERY) % 64;
        s_my_hash[k] = s_steps.fingerprint(frame);
        s_my_hash_frame[k] = s_last_hash_frame = session_frame;
    }
}

// Takes in what the server has decided. False: the session is over with it
bool settle_steps() {
    for (u32 frame = s_ref.need; ref_have(frame); frame++) s_steps.decided(frame, step_pads(frame, s_ref.ring[frame % REF_HOLD]));
    s_steps.settle();
    note_fingerprints();
    while (s_ref.need != s_steps.settled_frame()) {
        const tbm::RefDecided d = s_ref.ring[s_ref.need % REF_HOLD];
        for (int p = 0; p < s_players; p++)
            if (d.idle >> p & 1) s_stall_at[p] = now_ms() | 1;   // the ping chip's mark: the server has nothing from it
        if (!players_out(d)) return false;
        s_ref.need++;
        s_frame++;
    }
    s_gone_now = s_gone;
    if (s_steps.all_settled()) battle_look();
    return true;
}

void note_own_pad(const NetInput& in) {
    s_ref.timed_next = s_steps.next_frame();             // the step has just been taken, these are its frames
    for (u32 back = OnlineBattle::FRAMES_A_STEP; back > 0; back--) s_ref.timed[(s_ref.timed_next - back) % tbm::REF_IN_MAX] = in;
    s_ref.timed_n = std::min<u32>(s_ref.timed_n + OnlineBattle::FRAMES_A_STEP, tbm::REF_IN_MAX);
}

// Far enough ahead of the server that it has this machine's pads in time, and no further: each step more is one more that
// can go wrong. `waited`: this machine is as far ahead as it may be
void set_pace(bool waited) {
    StepsState& state = s_steps_state;
    const s32 behind = (s32)(s_ref.server_next - s_steps.next_frame());
    s_ref.rush = !s_ref.free_clock && behind >= STEPS_BEHIND;
    s_ref.rushed += s_ref.rush;
    show_catching_up(s_ref.rush && behind >= (s_ref.chip_up ? STEPS_BEHIND : REF_CHIP_FROM));
    if (s_ref.rush || s_ref.free_clock || platform_fast()) return;
    state.least_held = state.looks == 0 ? s_ref.queue : std::min<int>(state.least_held, s_ref.queue);
    if (++state.looks == STEPS_A_LOOK) {
        const int missing = STEPS_LEAD - state.least_held;
        const int frames = missing > 0 ? std::min(missing, STEPS_LEAD) : std::min(missing + STEPS_LEAD_SPARE, 0);
        // half of what is missing by the next look: what the server says of it is late by a round trip
        state.shift_us = -frames * (int)s_ref_frame_us / (int)(2 * STEPS_A_LOOK);
        state.looks = 0;
    }
    if (state.shift_us > 0 || (state.shift_us < 0 && !waited)) platform_pace_shift(state.shift_us);
}

void note_wait(u64 took_us) {
    s_steps_state.wait_us += took_us;
    s_steps_state.wait_max_us = std::max(s_steps_state.wait_max_us, took_us);
}

// how the others' pads come: through the server, or from each of them
std::string steps_link() {
    char part[96];
    if (s_ref.on) {
        snprintf(part, sizeof part, " the server holds %u frames of this machine's pads, ping %u ms,", s_ref.queue,
                 s_ref.rtt == 0xFFFF ? 0 : s_ref.rtt);
        return part;
    }
    std::string all;
    for (int j = 0; j < s_players; j++) {
        if (j == s_slot || gone(j)) continue;
        snprintf(part, sizeof part, " player %d's pads come %.1f frames late,", j + 1, -s_hand[j] / 2048.0);
        all += part;
    }
    return all;
}

void steps_log() {
    if (g_settings.log_level < 2 || s_steps.counts().steps % 300 != 0) return;
    const Rollback::Counts& counts = s_steps.counts();
    plog("netplay: steps: %u played, %u corrections, %u played again, %u at most;%s waited %.1f ms in all (longest %.1f), "
         "%u fingerprints alike\n",
         counts.steps, counts.corrections, counts.replayed, counts.deepest, steps_link().c_str(), s_steps_state.wait_us / 1000.0,
         s_steps_state.wait_max_us / 1000.0, s_prints_alike);
    s_steps_state.wait_us = s_steps_state.wait_max_us = 0;
}

void steps_begin() {
    s_steps.begin(s_ref.need, s_players, s_slot);
    s_steps_state = StepsState();
    s_steps_state.session_frame_less = s_frame - s_ref.need;
    s_steps_state.to_print = s_ref.need;
    s_ref.timed_n = 0;
    s_ref.rush = s_ref.carrying = s_ref.was_load = false;
    plog("netplay: the battle plays on without waiting from decided frame %u\n", s_ref.need);
}

void steps_forget() { s_steps.drop(); }
} // namespace

// The match is about to play a turn (netplay_fixed_point)
static void steps_fixed_point() {
    if (!s_steps.is_on()) steps_begin();
    const u64 began = now_us();
    bool goes_on = true;
    bool waited = false;                // for the server's word: playing steps again takes long too, and is no wait
    const WaitEnd wait = wait_for_server([&] {
        goes_on = settle_steps();
        if (!goes_on || !s_steps.must_wait()) return true;
        waited = true;
        return false;
    });
    if (wait == SEAT_IS_LOST) {         // the others' match first
        netplay_fixed_point(false);
        return;
    }
    if (wait == SESSION_ENDED || !goes_on) return;
    note_wait(now_us() - began);
    const NetInput own = take_own_pad();
    s_steps.play(rollback_pad(own));
    note_own_pad(own);
    ref_send(false);
    set_pace(waited);
    show_title();
    steps_log();
}

// The battle is being left: from here on every frame waits for its pads again
static void steps_end() {
    std::vector<u8> session = session_now();
    s_steps.end();
    session_back(session);
    s_ref.rush = false;
    plog("netplay: the battle is over: in step again from frame %u\n", s_ref.on ? s_ref.need : s_frame);
}

// ---- without the match server's referee: each player's pads come from that player
namespace {
// This player's pads up to that frame, those that were not said yet: the one of now, held. An order is given once
void own_pads_until(u32 end) {
    if (s_local_upto + 1 >= end) return;
    NetInput pad = take_own_pad();
    for (u32 frame = s_local_upto + 1; frame != end; frame++) {
        store(s_slot, frame, pad);
        const bool step_ends = (frame - s_steps.next_frame()) % OnlineBattle::FRAMES_A_STEP == OnlineBattle::FRAMES_A_STEP - 1;
        if (step_ends && is_command(pad)) pad = AT_REST;
    }
    s_local_upto = end - 1;
}

// Is this player out in that frame, on the host's word?
bool is_out(int player, u32 frame) { return gone(player) && frame >= s_from[player]; }

// Takes in everyone's pads as far as they are here, puts right what went another way and moves the session on to the settled steps
void settle_direct_steps() {
    const u32 end = s_steps.next_frame() + OnlineBattle::FRAMES_A_STEP;
    for (int p = 0; p < s_players; p++) {
        const u8 bit = (u8)(1 << p);
        for (u32 frame = s_frame; frame != end && (is_out(p, frame) || have_input(p, frame)); frame++) {
            StepPads pads;
            if (is_out(p, frame)) pads.gone = bit;
            else pads.pad[p] = after_test_desync(frame, p, rollback_pad(s_in[p][frame % RING]));
            s_steps.known(frame, bit, pads);
        }
    }
    s_steps.settle();
    note_fingerprints();
    s_frame = s_steps.settled_frame();
    s_gone_now = 0;
    for (int p = 1; p < s_players; p++) if (is_out(p, s_frame)) s_gone_now |= (u8)(1 << p);
    if (s_steps.all_settled()) battle_look();
}

// The player whose pads are the furthest from the next step's: whom this machine waits for
int furthest_player() {
    int furthest = NOBODY;
    for (int p = 0; p < s_players; p++)
        if (p != s_slot && !gone(p) && (furthest == NOBODY || known_upto(p) < known_upto(furthest))) furthest = p;
    return furthest;
}

// Machines that are not at the same step are brought level faster than in lockstep, where the one ahead waits anyway
void set_direct_pace() {
    constexpr int MOST_GAPS = 4;
    const int gaps = std::min(ahead_of_others() / LEVEL_GAP, MOST_GAPS);
    if (gaps > 0) hold_back(gaps * LEVEL_STEP_US * (int)OnlineBattle::FRAMES_A_STEP);
}

void direct_begin() {
    s_steps.begin(s_frame, s_players, s_slot);
    s_steps_state = StepsState();
    s_steps_state.to_print = s_frame;
    s_hand_set = false;
    plog("netplay: the battle plays on without waiting from frame %u\n", s_frame);
}

// The battle is being left. Its last step was played with everyone's pads
void direct_end() {
    settle_direct_steps();
    steps_end();
    s_hand_set = false;
    own_pads_until(s_frame + (u32)s_delay);     // the frames that wait again begin with these
}
} // namespace

// ---- ... and a battle that differs from the others'
// Each player's own pads are its own word, so what is wrong on a machine that differs is only what it made of them. The host sees it
// from everyone's fingerprints and says who gets the battle from whom (match_vote.h). The giver takes a snapshot of its settled
// battle and sends it while it plays on. So does the one that gets it, in a battle that is wrong, for the pads its player gives
// meanwhile count for everyone. Once it is there it goes in, and is played on from there with the pads of all the frames since,
// unseen: nobody stops, and one player sees the battle jump.
// Only while the battle runs: between battles there is no fixed point, and the session ends as it does without steps.
namespace {
const u32 REALIGN_SAY_MS = 500;
const u32 REALIGN_FORGET_MS = 3000;         // the host's word, or its first one, does not come: it is over
const u32 REALIGN_MOST_MS = 35000;          // the pads of the frames since are kept for a little longer (RING)
const u32 APART_MOST_MS = 60000;            // several can be out of step, one is helped after the other
const u32 REALIGN_RATE = 512 * 1024, REALIGN_RATE_RELAYED = 160 * 1024;     // bytes a second; the match server relays 256 KB/s a player
const int REALIGN_TIMES = 3;                // ... within this long: the next time that player is out
const u32 REALIGN_TIMES_MS = 5 * 60000;

struct RealignSession {
    u32 id = 0, newest_id = 0;              // the one this machine takes part in or hears of (0: none), and the newest there was
    int from = NOBODY, to = NOBODY;
    u32 began_at = 0, heard_at = 0, said_at = 0;
    bool given = false, taken = false;
    u32 own_upto = 0;                       // taken: how far its own battle had been played
    std::future<std::vector<u8>> packing;
    PieceSender sender;
    PieceReceiver receiver;

    bool gives() const { return id && from == s_slot; }
    bool gets() const { return id && to == s_slot; }
    int other() const { return gives() ? to : from; }
};
struct Apart {
    u32 since = 0;                          // the players' fingerprints differ since (ms), 0: they don't
    u32 frame = 0;                          // the newest that did
    u32 held_from = 0;                      // realign_holds: the last news of it, 0: nothing to hold for
    bool held = false;                      // ... it did, and the log says so
    u32 count_from = 0;                     // the host: fingerprints up to this frame may be of a battle that was given up
    u32 times[MAX_PLAYERS][REALIGN_TIMES] = {};     // the host: when each player last got another's battle, newest first
};
RealignSession s_realign;
Apart s_apart;

void realign_reset() { s_realign = RealignSession(); s_apart = Apart(); }
void realign_over() {
    if (s_realign.gets()) ref_chip(nullptr);
    const u32 newest = s_realign.newest_id;
    s_realign = RealignSession();
    s_realign.newest_id = newest;
}

void realign_begin(u32 id, int from, int to) {
    realign_over();
    s_realign.id = s_realign.newest_id = id;
    s_realign.from = from;
    s_realign.to = to;
    s_realign.began_at = s_realign.heard_at = now_ms();
    s_realign.receiver.start(id, now_ms());
    plog("netplay: realign %u: player %d gets the battle from player %d\n", id, to + 1, from + 1);
}

// The host's word, to everyone
void realign_say(u32 id, int from, int to, bool on) {
    Realign word;
    init_hdr(word, P_REALIGN);
    word.id = id;
    word.from = (u8)from;
    word.to = (u8)to;
    word.on = on;
    for (int j = 1; j < s_players; j++) if (!dropped(j)) send_to(word, s_to[j]);
    s_realign.said_at = now_ms();
}

// The host: it is over
void realign_close() {
    realign_say(s_realign.id, s_realign.from, s_realign.to, false);
    realign_over();
    s_apart.held_from = 0;
}

void realign_failed() {
    const char* const why = "the players fell out of step";
    end_session(why, why, BYE_FATAL);
}

void realign_say_done(bool ok) {
    RealignDone word;
    init_hdr(word, P_REALIGN_DONE);
    word.id = s_realign.id;
    word.frame = s_realign.own_upto;
    word.ok = ok;
    send_to(word, s_to[match_vote::HOST]);
    s_realign.said_at = now_ms();
}

// Do the fingerprints of this machine and that player, which differ, wait for a battle to be passed on? False: the session ends
bool realign_awaited(int player, u32 frame) {
    const u32 now = now_ms();
    if (!s_apart.since) {
        if (!s_steps.is_on()) return false;
        s_apart.since = s_apart.held_from = now | 1;
        session_watch_apart();
        plog("netplay: fingerprints of players %d and %d differ at frame %u: the host counts\n", s_slot + 1, player + 1, frame);
    }
    s_apart.frame = std::max(s_apart.frame, frame);
    return (s32)(now - s_apart.since) < (s32)APART_MOST_MS;     // (since may be now + 1)
}

// The host: the newest frame that everyone still in has told the fingerprint of, 0: none
u32 frame_to_compare() {
    for (int back = 0; back < PrintsKept::COUNT; back++) {
        const u32 frame = s_last_hash_frame - back * HASH_EVERY;
        if ((s32)(frame - s_apart.count_from) <= 0 || s_my_hash_frame[frame / HASH_EVERY % 64] != frame) return 0;
        bool all = true;
        for (int j = 1; j < s_players; j++) all = all && (dropped(j) || s_prints[j].of(frame));
        if (all) return frame;
    }
    return 0;
}

// The host: is that player out of step once too often?
bool realigned_too_often(int player) {
    u32* const times = s_apart.times[player];
    const u32 now = now_ms();
    if (times[REALIGN_TIMES - 1] && now - times[REALIGN_TIMES - 1] < REALIGN_TIMES_MS) return true;
    std::copy_backward(times, times + REALIGN_TIMES - 1, times + REALIGN_TIMES);
    times[0] = now | 1;
    return false;
}

// The host: who gets the battle from whom?
void realign_count() {
    const u32 frame = frame_to_compare();
    if (!frame) return;
    u64 prints[MAX_PLAYERS] = {};
    u8 in = 0;
    std::string all;
    for (int j = 0; j < s_players; j++) {
        if (dropped(j)) continue;
        in |= (u8)(1 << j);
        prints[j] = j == s_slot ? s_my_hash[frame / HASH_EVERY % 64] : *s_prints[j].of(frame);
    }
    const u8 right = match_vote::who_is_right(prints, in);
    const match_vote::Passing next = match_vote::next_passing(right, in);
    if (next.to < 0) return;
    plog("netplay: frame %u: the battle of %s counts\n", frame, who(right).c_str());
    if (realigned_too_often(next.to)) {
        if (next.to == match_vote::HOST) realign_failed();
        else host_drop(next.to, false, "the players fell out of step");
        return;
    }
    realign_begin(s_realign.newest_id + 1, next.from, next.to);
    realign_say(s_realign.id, next.from, next.to, true);
}

// After every round of comparing (check_hashes)
void realign_look() {
    if (!s_active || !s_apart.since) return;
    bool alike = true;
    for (int j = 0; j < s_players; j++) alike = alike && (j == s_slot || dropped(j) || s_print_alike[j] > s_apart.frame);
    if (alike && !s_realign.id) {
        plog("netplay: the fingerprints agree again\n");
        s_apart.since = s_apart.held_from = 0;
        return;
    }
    if (s_slot == match_vote::HOST && !s_realign.id && s_steps.is_on()) realign_count();
}

// The end of a battle waits for the battle that is passed on: it has to be left at the same step by everyone
bool realign_holds() {
    const bool is_news = s_apart.held_from && (s32)(now_ms() - s_apart.held_from) < (s32)REALIGN_FORGET_MS;     // (it may be now + 1)
    const bool holds = is_news && match_is_decided();
    if (holds != s_apart.held) plog("netplay: frame %u: the end of the battle %s\n", s_frame, holds ? "waits for the realigning" : "goes on");
    return s_apart.held = holds;
}

void realign_told(const Realign& word) {
    if (word.id == s_realign.newest_id && !word.on) {
        realign_over();
        s_apart.held_from = 0;
        return;
    }
    if (!word.on || word.id < s_realign.newest_id || word.from >= s_players || word.to >= s_players) return;
    if (word.id == s_realign.newest_id && !s_realign.id) return;    // forgotten
    if (word.id > s_realign.newest_id) realign_begin(word.id, word.from, word.to);
    s_realign.heard_at = now_ms();
    s_apart.held_from = now_ms() | 1;
}

void realign_done(int player, const RealignDone& word) {
    if (word.id != s_realign.id || player != s_realign.to) {        // it did not hear that it is over
        realign_say(word.id, match_vote::HOST, player, false);
        return;
    }
    if (!word.ok) { realign_failed(); return; }
    s_apart.count_from = word.frame;
    realign_close();
}

void realign_packet(int from, u8 type, const u8* packet, int size) {
    const u8* const body = packet + sizeof(Hdr);
    const int body_size = size - (int)sizeof(Hdr);
    if (type == P_REALIGN) {
        if (from == match_vote::HOST && size >= (int)sizeof(Realign)) realign_told(read_pkt<Realign>(packet, size));
    } else if (type == P_REALIGN_DONE) {
        if (s_slot == match_vote::HOST && size >= (int)sizeof(RealignDone)) realign_done(from, read_pkt<RealignDone>(packet, size));
    } else if (type == P_PIECE) {
        if (s_realign.gets() && from == s_realign.from) s_realign.receiver.piece(body, (size_t)body_size, now_ms());
    } else if (s_realign.gives() && from == s_realign.to && body_size == (int)sizeof(MissingPacket)) {
        MissingPacket report;
        memcpy(&report, body, sizeof report);
        s_realign.sender.missing(report, now_ms());
    }
}

void realign_send(u8 type, const void* body, size_t size) {
    struct { Hdr h; u8 body[std::max(PIECE_PACKET_MOST, sizeof(MissingPacket))]; } packet;
    init_hdr(packet, type);
    memcpy(packet.body, body, size);
    send_raw(&packet, (int)(sizeof(Hdr) + size), s_to[s_realign.other()]);
}

void realign_give() {
    const u32 now = now_ms();
    if (s_realign.packing.valid()) {
        if (s_realign.packing.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        std::vector<u8> block = s_realign.packing.get();
        plog("netplay: realign %u: %u KB to send\n", s_realign.id, (u32)(block.size() / 1024));
        const bool is_relayed = virt_slot(s_to[s_realign.to]) >= 0;
        s_realign.sender.start(s_realign.id, std::move(block), is_relayed ? REALIGN_RATE_RELAYED : REALIGN_RATE, now);
    }
    u8 piece[PIECE_PACKET_MOST];
    while (const size_t size = s_realign.sender.next_packet(piece, now)) realign_send(P_PIECE, piece, size);
}

// Its share of a passing, once a frame and while it waits
void realign_work() {
    if (!s_active || !s_realign.id) return;
    const u32 now = now_ms();
    const bool say = now - s_realign.said_at >= REALIGN_SAY_MS;
    if (s_slot == match_vote::HOST) {
        const int client = s_realign.from == match_vote::HOST ? s_realign.to : s_realign.from;
        if (dropped(client)) { realign_close(); return; }           // whoever is still apart is counted again
        if (now - s_realign.began_at > REALIGN_MOST_MS) { realign_failed(); return; }
        if (say) realign_say(s_realign.id, s_realign.from, s_realign.to, true);
    } else if (now - s_realign.heard_at > REALIGN_FORGET_MS) {
        realign_over();
        return;
    }
    if (s_realign.gives()) realign_give();
    if (!s_realign.gets()) return;
    if (s_realign.taken) {
        if (say) realign_say_done(true);
        return;
    }
    MissingPacket report;
    if (s_realign.receiver.report_due(report, now)) realign_send(P_MISSING, &report, sizeof report);
    char text[96];
    snprintf(text, sizeof text, "Getting the match from another player\n%d%%", s_realign.receiver.percent());
    ref_chip(text);
}

// Plays the battle that has just come in up to that frame, unseen, with the pads that everyone gave meanwhile. The end of a battle
// is not passed over: it is shown
void play_on_to(u32 frame) {
    while ((s32)(frame - s_steps.next_frame()) > 0 && !match_is_decided()) {
        settle_direct_steps();
        if (s_steps.must_wait()) break;
        s_steps.play_unseen(rollback_pad(s_in[s_slot][(s_steps.next_frame() + OnlineBattle::FRAMES_A_STEP - 1) % RING]));
    }
    settle_direct_steps();
}

// The battle that came takes the place of this machine's. False: it cannot, and this machine's may be spoilt.
bool realign_put_in() {
    const u64 began = now_us();
    const std::vector<u8>& block = s_realign.receiver.block();
    MatchHead head;
    if (!head_of(block, head) || head.battle != s_sync.battle) return false;
    const u32 own_upto = s_steps.next_frame(), own_settled = s_frame;
    s_steps.remember_sounds();
    std::vector<u8> session = session_now();
    if (!load_snapshot(block, head)) return false;
    const u32 frame = s_frame;          // the giver's. Who is out since then this machine knows itself
    session_back(session);
    s_frame = frame;
    if ((s32)(own_settled - frame) >= RING / 2) return false;   // the pads since are no longer kept
    forget_own_match();
    direct_begin();
    play_on_to(own_upto);
    s_steps.put_sounds_right();
    s_realign.own_upto = own_upto;
    plog("netplay: realign %u: the battle is in, from frame %u on to %u, in %.0f ms\n", s_realign.id, frame, s_steps.next_frame(),
         (now_us() - began) / 1000.0);
    return true;
}

// ... and what of it needs the fixed point
void realign_at_fixed_point() {
    if (s_realign.gives() && !s_realign.given) s_realign.given = take_snapshot(s_realign.packing);
    if (!s_realign.gets() || s_realign.taken || !s_realign.receiver.complete()) return;
    s_realign.taken = realign_put_in();
    ref_chip(nullptr);
    if (s_slot != match_vote::HOST) {
        realign_say_done(s_realign.taken);
        return;
    }
    if (!s_realign.taken) { realign_failed(); return; }
    s_apart.count_from = s_realign.own_upto;
    realign_close();
}
} // namespace

// The match is about to play a turn (netplay_fixed_point). Once the battle is decided nothing is guessed any more
// (OnlineBattle::must_wait): the pads are said as far ahead as in lockstep then, so that nobody waits for them at every step.
static void direct_fixed_point() {
    if (!s_steps.is_on()) direct_begin();
    const u64 began = now_us();
    const u32 ahead = match_is_decided() ? (u32)s_delay : 0;
    realign_at_fixed_point();
    if (!s_active) return;
    own_pads_until(s_steps.next_frame() + OnlineBattle::FRAMES_A_STEP + ahead);
    s_deaf = s_slot ? deaf_mask(now_ms()) : 0;
    send_inputs();
    receive();
    if (!s_active) return;
    note_hand(s_steps.next_frame());
    s_stat_frames += OnlineBattle::FRAMES_A_STEP;
    const bool goes_on = wait_for_players(false, [] {
        realign_work();
        realign_at_fixed_point();
        if (!s_active) return NOBODY;
        settle_direct_steps();
        return s_steps.must_wait() || realign_holds() ? furthest_player() : NOBODY;
    });
    if (!goes_on || !s_active) return;
    own_pads_until(s_steps.next_frame() + OnlineBattle::FRAMES_A_STEP);     // another's match may have come in while it waited
    note_wait(now_us() - began);
    s_steps.play(rollback_pad(s_in[s_slot][(s_steps.next_frame() + OnlineBattle::FRAMES_A_STEP - 1) % RING]));
    set_direct_pace();
    show_title();
    steps_log();
}

// A frame of the screen in such a battle: the turns take their pads by themselves
static void steps_vblank() {
    if (s_ref.on && s_ref.out) { ref_dropped(); return; }
    if (s_ref.on && s_ref.keep && ref_wait_is_over()) return;
    read_own_pad();
    for (int p = 0; p < MAX_PLAYERS; p++) {
        PadState& pad = g_pads[p];
        pad.buttons = 0;
        pad.lx = pad.ly = pad.rx = pad.ry = 0x80;
        pad.connected = p < s_players;
    }
    receive();
    if (!s_active) return;
    check_hashes();
    if (!s_active) return;
    constexpr u32 SEND_AGAIN_MS = 12;   // the pads once more between two steps, in case a packet is lost
    if (!s_ref.on) {
        if (now_ms() - s_sent_at >= SEND_AGAIN_MS) send_inputs();
        realign_work();
        return;
    }
    sync_give();
    if (now_ms() - s_ref.sent_at >= SEND_AGAIN_MS) ref_send(false);
    ping_send();
}

void netplay_sync() {
    lobby_poll();
    if (s_exit_at && (s32)(now_ms() - s_exit_at) >= 0) {
        s_exit_at = 0;
        plog("netplay: the session is over: back to the launcher\n");
        platform_request_quit();
    }
    if (s_party_over) { netplay_leave(); return; } // end_session between battles
    if (!s_active) { keep_ghosts(); return; }
    if (s_ref.host_out && session_between_battles()) { end_session(HOST_PLAYED_OUT, nullptr); return; }
    mm_tick(false); // the host's START to the server, the relay binding
    if (!s_steps.is_on()) battle_look();   // the steps look for themselves, where nothing is guessed
    battle_tell();
    // TB_NET_END=frame ends the session on this machine there, as if the host had left (test harness)
    static const u32 end_at = getenv("TB_NET_END") ? (u32)atoi(getenv("TB_NET_END")) : 0;
    if (end_at && s_frame == end_at) { end_session("the host left", "left"); return; }
    // test harness, at the session's frames (the same point of the game on every machine): TB_NET_DUMP="f1,f2" writes
    // RAM to ram_<frame>.bin in TB_SHOT_DIR; TB_NET_POKE="hexaddr=byte@frame;.." writes a byte (give every player
    // the same, or the session desyncs)
    if (const char* e = getenv("TB_NET_DUMP"))
        for (const char* p = e; *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : "")
            if ((u32)atoi(p) == s_frame) {
                const std::string dir = getenv("TB_SHOT_DIR") ? getenv("TB_SHOT_DIR") : ".";
                if (FILE* f = fopen((dir + "/ram_" + std::to_string(s_frame) + ".bin").c_str(), "wb")) {
                    fwrite(g_ram, 1, 0x200000, f);
                    fclose(f);
                }
                plog("netplay: test: RAM at frame %u\n", s_frame);
            }
    if (const char* e = getenv("TB_NET_POKE"))
        for (const char* p = e; *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : "") {
            unsigned a = 0, v = 0, at = 0;
            if (sscanf(p, "%x=%u@%u", &a, &v, &at) == 3 && at == s_frame) { g_ram[a & 0x1FFFFF] = (u8)v; plog("netplay: test: poke %x=%u\n", a, v); }
        }
    if (s_warp && warp_frame()) return;
    if (!s_active) return;
    if (const int w = s_emote_req.exchange(0)) // this machine's quick chat: the host to everyone, a client to it
        if (emote_show(s_slot, w, true)) {
            for (int j = s_slot ? 0 : 1; j < (s_slot ? 1 : s_players); j++)
                if (!dropped(j)) send_to(emote_pkt(s_slot, w), s_to[j]);
        }
    choice_send();
    chat_say_next(s_slot);
    chat_send_due([](const Chat& line, int except) {
        for (int j = s_slot ? 0 : 1; j < (s_slot ? 1 : s_players); j++)
            if (j != except && !dropped(j)) send_to(line, s_to[j]);
    });
    if (s_steps.is_on()) { steps_vblank(); return; }
    if (s_ref.on) { ref_sync(); return; } // the match server decides the inputs
    // 1. schedule this machine's pad for frame + delay
    const PadState& lp = g_pads[0];
    NetInput li = {lp.buttons, lp.lx, lp.ly, lp.rx, lp.ry};
    const u32 target = s_frame + s_delay;
    if (target > s_local_upto) store(s_slot, target, li);   // what has been sent never changes
    s_local_upto = std::max(s_local_upto, target);
    // 2. the RAM fingerprint
    frame_hash();
    s_deaf = s_slot ? deaf_mask(now_ms()) : 0;
    // A frame of a load takes nobody's buttons: every pad is neutral. Which frames those are the
    // load itself says (loading_progress.h), so every machine says the same of every frame. Such a frame waits for
    // nobody's input, and a machine goes through the load as fast as it can. Its own pad is still scheduled: the
    // first frames after the load use it. It may not get further ahead of another player than a packet's inputs
    // reach back: whatever that player still lacks of this one is then in every packet (and a dropped player's last
    // inputs fit in the one the host passes on).
    const bool load = loading::is_under_way();
    const u32 ahead_max = (u32)std::max(1, LOAD_REACH - s_delay);
    const auto waits_for = [&](int j) {
        return load ? !dropped(j) && s_local_upto > s_rx_upto[j] + ahead_max : !have_input(j, s_frame);
    };
    if (!load || now_ms() - s_sent_at >= LOAD_SEND_MS) send_inputs();
    // 3. wait for every other player's input for this frame (a player who is out: the host settles its last frame,
    //    from there on its pad is neutral); in a load: for a player this machine is too far ahead of
    const u64 began = now_us();
    s_stat_frames++;
    receive();
    if (s_active && !load) { // a load's frames are not paced: they say nothing
        for (int j = 0; j < s_players; j++) if (j != s_slot && !gone(j)) s_stat_ahead[j] += known_upto(j) - s_frame;
        note_hand(s_frame);
    }
    const bool goes_on = wait_for_players(load, [&] {
        fill_gone();
        for (int j = 0; j < s_players; j++) if (j != s_slot && waits_for(j)) return j;
        return NOBODY;
    });
    if (!goes_on) return;
    if (s_active && !load) { // the link line's spare: how long before this frame began each player's input for it came
        for (int j = 0; j < s_players; j++) {
            if (j == s_slot || dropped(j) || !have_input(j, s_frame)) continue;
            const long long d = (long long)began - (long long)s_in_at[j][s_frame % RING];
            s_spare_min[j] = s_spare_n[j] ? (std::min)(s_spare_min[j], d) : d;
            s_spare_sum[j] += d;
            s_spare_n[j]++;
        }
    }
    if (s_active && !load && ahead_of_others() > LEVEL_GAP) hold_back(LEVEL_STEP_US);
    // 4. every player's pad for this frame
    if (s_active && load) { // over what came in for it: the same everywhere
        const NetInput neutral = {0, 0x80, 0x80, 0x80, 0x80};
        for (int j = 0; j < s_players; j++) store(j, s_frame, neutral);
    }
    frame_step();
    static u32 title_at = 0;
    if (s_active && now_ms() - title_at > 2000) {
        title_at = now_ms();
        set_title("Team Buddies - Online as player %d of %d (input delay %d frames)", s_slot + 1, s_players, s_delay);
    }
}

// the log's speed line (every 60 frames, log_level 2): who this machine waited for, and whose input came early
// log_level 2, after the net line: what tells a slow link (or relay) apart from a slow machine. For each player: the
// way its packets come; how its new frames came since the last line (every so many ms on average, +- the spread, the
// longest gap; frames a packet: over 1, packets were lost on the way); the spare (how long before this machine
// needed them its frames were here, on average and the least; below 0 it was waited for); from the frames in hand
// both ways (s_hand and its InputPkt::hand) how many frames that player is behind this machine. Last, this machine's
// busy time a frame: the time less the pacing, the presents' waits for the monitor and the waits for the others.
// Reading it: a machine too slow for the game is busy for more than a frame (16.7 ms) in its own log; in the
// others' it is behind and has no spare (they wait for it, it does not wait for them) while its frames come evenly.
// A link or relay too slow for the input delay: no spare both ways, nobody behind. A bad one: long gaps, bunches.
void log_link(u64 window_us) {
    std::string line = "    link:";
    char b[200];
    u64 waited = 0;
    for (int j = 0; j < s_players; j++) {
        waited += s_stat_wait_us[j];
        if (j == s_slot || gone(j)) continue;
        const Arrivals& a = s_arr[j];
        snprintf(b, sizeof b, " player %d %s", j + 1,
                 relayed(s_slot, j) ? "through the host" : s_has_to[j] && virt_slot(s_to[j]) >= 0 ? "through the server's relay" : "direct");
        line += b;
        if (a.gaps) {
            const double avg = (double)a.gap_sum / a.gaps, spread = std::sqrt((std::max)(0.0, (double)a.gap_sq / a.gaps - avg * avg));
            snprintf(b, sizeof b, ", frames every %.1f ms (+-%.1f, longest %.0f), %.2f a packet", avg / 1000.0, spread / 1000.0,
                     a.gap_max / 1000.0, (double)a.frames / a.gaps);
            line += b;
        } else {
            line += ", no new frames";
        }
        if (s_spare_n[j]) {
            snprintf(b, sizeof b, ", spare %.1f ms (least %.0f)", s_spare_sum[j] / 1000.0 / s_spare_n[j], s_spare_min[j] / 1000.0);
            line += b;
        }
        if (s_peer_hand[j] != HAND_NOT_TOLD) {
            const double behind = (s_peer_hand[j] / 8.0 - s_hand[j] / 2048.0) / 2;
            if (std::fabs(behind) < 0.5) {
                line += ", level";
            } else {
                snprintf(b, sizeof b, ", %.1f frames %s", std::fabs(behind), behind > 0 ? "behind" : "ahead");
                line += b;
            }
        }
        line += ";";
    }
    const u64 idle = platform_idle_us(), busy = window_us > idle + waited ? window_us - idle - waited : 0;
    snprintf(b, sizeof b, " this machine busy %.1f ms a frame\n", busy / 1000.0 / s_stat_frames);
    plog("%s", (line + b).c_str());
}

void netplay_log_stats() {
    if (!s_active || !s_stat_frames) return;
    { // the player list as netplay_players gives it
        const NetPlayers np = netplay_players();
        std::string line = "    players:";
        for (int k = 0; k < np.count; k++)
            line += " " + std::to_string(k + 1) + "=" + np.p[k].name + (np.p[k].me ? "(me)" : "") + (np.p[k].out ? "(out)" : "") +
                    "/" + (np.p[k].ms < 0 ? std::string("-") : std::to_string(np.p[k].ms) + "ms");
        plog("%s\n", line.c_str());
    }
    if (!s_warp) { // the warp's frames are unpaced: not counted
        std::string line = "    net:";
        char b[96];
        for (int j = 0; j < s_players; j++) {
            if (j == s_slot || gone(j)) continue;
            snprintf(b, sizeof b, " player %d wait %.1f ms/frame, ahead %.1f, in hand %.1f", j + 1,
                     s_stat_wait_us[j] / 1000.0 / s_stat_frames, (double)s_stat_ahead[j] / s_stat_frames, s_hand[j] / 2048.0);
            line += b;
            if (s_peer_hand[j] != HAND_NOT_TOLD) { snprintf(b, sizeof b, " (theirs %.1f)", s_peer_hand[j] / 8.0); line += b; }
            line += ";";
        }
        snprintf(b, sizeof b, " longest wait %.0f ms, held back %.1f ms\n", s_stat_wait_max_us / 1000.0, s_stat_held_us / 1000.0);
        plog("%s", (line + b).c_str());
        if (s_stat_t0_us) log_link(now_us() - s_stat_t0_us);
        const PingInfo pi = netplay_pings(); // what the ping chip shows
        std::string pl = "    ping:";
        for (int j = 0; j < s_players; j++) {
            if (j == s_slot || gone(j)) continue;
            const char* via = pi.via[j] == 1 ? " through the host" : pi.via[j] == 2 ? " through the server" : "";
            if (pi.ms[j] >= 0) snprintf(b, sizeof b, " player %d %d ms%s;", j + 1, pi.ms[j], via);
            else snprintf(b, sizeof b, " player %d --%s;", j + 1, via);
            pl += b;
        }
        plog("%s\n", pl.c_str());
    }
    for (Arrivals& a : s_arr) a.gaps = a.frames = 0, a.gap_sum = a.gap_sq = a.gap_max = 0;
    memset(s_spare_sum, 0, sizeof s_spare_sum);
    memset(s_spare_n, 0, sizeof s_spare_n);
    platform_idle_us(); // the next window starts now
    s_stat_t0_us = now_us();
    s_stat_held_us = 0;
    memset(s_stat_wait_us, 0, sizeof s_stat_wait_us);
    memset(s_stat_ahead, 0, sizeof s_stat_ahead);
    s_stat_wait_max_us = 0;
    s_stat_frames = 0;
}

// quitting in the waiting room: the lobby thread says goodbye and ends (it may be stuck in a slow DNS lookup or
// router request: then it is left behind, with the socket it owns)
static bool stop_worker() {
    if (!s_worker.joinable()) return true;
    s_cancel = true;
    for (int i = 0; i < 300 && !s_worker_done; i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (!s_worker_done) {
        s_worker.detach();
        plog("netplay: the waiting room did not close in time\n");
        return false;
    }
    s_worker.join();
    if (s_worker_ok) send_bye(""); // everyone was in, the session not begun yet
    s_worker_ok = false;
    return true;
}

void netplay_shutdown() {
    if (!stop_worker()) return;
    if (s_active) {
        send_bye("");
        forget_saved_session();
        s_active = false;
    }
    restore_settings(); // the session's settings must not reach the ini
    upnp_stop();
    mm_leave();
    s_mm = {};
    close_socket();
}
