// tbmatch_proto.h - wire format between the game and tbmatch, the matchmaking, introducer and
// relay server for Team Buddies online play (2-6 players, peer-to-peer lockstep mesh).
// Shared by server/tbmatch.cpp and game/online/netplay.cpp. Header-only, no OS includes.
//
// ENCODING
//   Packed structs, integers little-endian, EXCEPT Addr4 (ip + port) which is in network byte
//   order, exactly as in sockaddr_in. One UDP datagram = one message. Every message starts with
//   Header {magic "TBMS", version, type}. Sizes are exact; anything else is dropped silently.
//
// ONE SOCKET
//   The game must use ONE UDP socket for the server and for all peers: the public address the
//   server reflects back is the NAT mapping of that socket, which is what peers punch to.
//
// MESSAGES (c = game, s = server; size in bytes)
//   PING       c->s 14   token. Answered with PONG (14, same token). No cookie needed. Health/RTT.
//   COOKIE     s->c 22   Reply to any request whose cookie is missing/expired: store it, resend.
//   FIND       c->s 50   mode QUICK / CREATE / JOIN(code), build + disc fingerprint, LAN addr.
//   JOINED     s->c 64   room id, your slot (0 = host), room code, your member key, room nonce.
//   ROOM       s->c 113  room state: rev, LOBBY/STARTED, your slot, code, 6 x {flags, pub, lan}.
//   ERROR      s->c 15   ticket + ErrorCode.
//   HEARTBEAT  c->s 41   member, every 1 s in the lobby; carries LAN addr; answered with ROOM.
//   START      c->s 35   host only: closes the room to joins; everyone gets ROOM state=STARTED.
//   LEAVE      c->s 35   member leaves (send 2-3 times, best effort; no reply).
//   RELAY_BIND c->s 35   member binds its current address to the relay; answered with RELAY_OK.
//   RELAY_OK   s->c 27
//   RELAY_DATA c<->s 24 + payload (0..1200): room, from slot, to slot, seq, MAC, payload.
//   LIST       c->s 38   build + disc: the listed rooms this game could join. Answered with ROOMS.
//   ROOMS      s->c 97   up to 12 listed rooms (code, players), the fullest first, and how many there are.
//   OTHERS     s->c 17   right after ROOMS: players in open public rooms of another build and/or disc, which this
//                        game can't join (so it can say why Quick Match finds nobody). Older games ignore it.
//   ABOUT      c->s 50   the room's host says what it runs (About: version, online protocol, disc). No reply; sent again
//                        now and then in the lobby.
//   ROOM_ABOUT s->c 30   right before ERROR INCOMPATIBLE: what that room's host runs (so the game can say what to fix).
//   LIST_ALL   c->s 110  LIST, for the rooms this game can't join too. Answered with ROOMS_ALL alone.
//   ROOMS_ALL  s->c 291  up to 12 open public rooms, the ones this game can join first: code, players, what the host
//                        runs, and whether the build and the disc are this game's.
//   IDENT      c->s 96   a member says who plays: its game's id between the peers (Hello.id), the name it chose and, a
//                        registered player, the pass its launcher got (pass.h). Answered with NAMES; sent every 2 s in
//                        the lobby.
//   NAMES      s->c 144  who plays in the room, by those ids: the name, and whether the server knows it as a registered
//                        player's. Sent to everyone when it changes. What the players tell each other proves nothing.
//   LIST_HOSTS c->s 110  LIST_ALL's request again, for the hosts' names. Answered with HOSTS alone.
//   HOSTS      s->c 279  the host of each room of ROOMS_ALL (the same rooms, found by their code), as NAMES says it.
//   HISTORY    maps server->s 54   the rooms that changed since the last one it had, private ones too. Never from a game:
//                        its MAC is made with the key of pass.h, which no game has; anything else gets no answer.
//   HISTORY_PAGE s->maps server    those rooms, as many as one datagram holds: see "history" below.
//   REJOIN     c->s 43   a player whose game was closed or lost its connection takes its seat back in a started room whose
//                        referee keeps seats (REF_KEEP). Answered with JOINED: the same seat, a new key.
//   SYNC_DATA  c<->s 24 + payload (0..1200): as RELAY_DATA (the same seq), between the two players of a REF_SYNC and while
//                        it lasts: a piece of the match for the one who lacks it, or that one's word on what is missing.
//                        The server never looks inside; it has a rate of its own, so nobody's inputs wait for it.
//   BATTLE     c->s 108  what is played in a started room, for the project's own statistics: its map, its type of battle and
//                        whether it still runs. From one player, every 10 s and when it changes; no answer. It also keeps
//                        the room of a match that sends the server nothing else.
//   BATTLES    maps server->s 54   as HISTORY: the battles that changed since the last one it had.
//   BATTLES_PAGE s->maps server    those battles: see "history" below.
//   PLACES     maps server->s 54   as HISTORY: from which countries people played, and how far they are from this server.
//   PLACES_PAGE s->maps server     totals of a month, with nothing of a room or a player: see "history" below.
//   HOST_CAN   s->c 19   answers the host's ABOUT: what this server does for a room's host (HostCan).
//   KICK       c->s 39   host only: puts the player with this id (IDENT) out of the room, which it can't enter again: neither
//                        its address nor, if it is registered, its account. Sent again until KICKED.
//   KICKED     s->c 22   that player is out. The player itself hears ERROR KICKED, at once and whenever it asks again.
//   SEATS      c->s 43   the room's host says how many players it takes and who has its map's bases (Seats). No reply; when it
//                        changes, and again now and then in the lobby. QUICK then finds only rooms with a base for one more.
//   LIST_SEATS c->s 110  LIST_ALL's request again, for that. Answered with ROOMS_SEATS alone.
//   ROOMS_SEATS s->c 111 the Seats of each room of ROOMS_ALL, as HOSTS.
//   LIST_FAR   c->s 110  LIST_ALL's request again, for how far the hosts are. Answered with ROOMS_FAR alone.
//   ROOMS_FAR  s->c 111  how far the host of each room of ROOMS_ALL is from who asks (Far), as HOSTS; and the host's country, only
//                        where the host asked for it (TELL).
//   TELL       c->s 36   what a member lets the others know (Tells): whether it plays on a PC or on a phone, which NAMES and HOSTS
//                        then say of it, and whether its country may be seen in the list. No reply; sent again with IDENT.
//   LIST/ROOMS and FIND mode PUBLIC came later at the same VERSION: an older server drops them (no reply).
//   OTHERS came later still: an older server never sends it.
//   ABOUT, ROOM_ABOUT, LIST_ALL and ROOMS_ALL came last, at the same VERSION too: an older server drops them (ask with
//   LIST as well until ROOMS_ALL comes), and an older game's room has no About (proto 0).
//   IDENT, NAMES, LIST_HOSTS and HOSTS came after those, at the same VERSION: without an answer everyone is a guest.
//   HISTORY and HISTORY_PAGE too: no game sends or gets them.
//   REJOIN and REF_KEEP as well: an older server drops them (ask with the short REF_OPEN then), an older game never asks.
//   BATTLE, BATTLES and BATTLES_PAGE too: an older server drops them, and an older game's matches have no battles.
//   REF_TIMED_INPUTS too: a server before it grants REF_KEEP alone, and the inputs then go without their frames.
//   SEATS, LIST_SEATS and ROOMS_SEATS too: an older server drops them, and an older game's room has no Seats (all 0).
//   REF_OWN_TICK came later: an older server drops a REF_OPEN with it (ask without it then), an older game never asks.
//   PLACES and PLACES_PAGE too: no game sends or gets them.
//   LIST_FAR, ROOMS_FAR and TELL too: an older server drops them, and an older game never tells. It is not known then how far a
//   host is, nor what anybody plays on.
//   HOST_CAN, KICK and KICKED came last: an older server never says HOST_CAN (don't offer it then), an older game drops it.
//
// TICKET, COOKIE, MEMBER KEY
//   ticket: random nonzero u64 the game picks per search. Every server reply echoes it; ignore
//     replies with a different ticket (stops off-path spoofing of server replies).
//   cookie: stateless address check (anti-amplification, RFC 9000 s8.1). Send 0 the first time;
//     the server answers COOKIE (never larger than the request), resend with it. JOINED, ROOM and
//     RELAY_OK always carry a fresh cookie; use the latest one. Valid 30-60 s.
//   key: 16 random bytes per member from JOINED. HEARTBEAT/START/LEAVE/RELAY_BIND/RELAY_DATA
//     carry mac = SipHash-2-4(key, whole packet with the mac field set to 0) (see packet_mac()).
//
// FLOW
//   1. FIND every 500 ms (same ticket) until JOINED; then ROOM follows. JOIN by code accepts lower
//      case. QUICK joins the fullest open public room (QUICK_SLOTS members at most) with the same build+disc, else creates one
//      (you are host). CREATE makes a private room; share JOINED.code. Errors: see ErrorCode.
//      PUBLIC is CREATE, but LIST shows the room (QUICK rooms show too).
//   2. Lobby: HEARTBEAT every 1 s. ROOM is pushed on every change and answers each heartbeat; keep
//      the highest rev. Members are slot-indexed; flags & MEMBER_PRESENT marks used slots. Punch every
//      present peer at pub and (if nonzero) lan, using JOINED.nonce in the game's own PUNCH packet.
//      Member silent 10 s = removed (ERROR NOT_MEMBER to it). Host gone before START = ERROR
//      ROOM_CLOSED to everyone. Lobby lives at most 30 min.
//   3. Host sends START (retry 500 ms until ROOM state=STARTED; needs >= 2 members). Everyone starts
//      on ROOM state=STARTED. After START the server only relays; heartbeats still get ROOM.
//   4. Relay (fallback per pair, same server port): RELAY_BIND (retry until RELAY_OK), then re-bind
//      every 15 s as keepalive / after a NAT change. Recommended: every member binds at START, so
//      any pair can fall back. RELAY_DATA {room, from = your slot, to, seq, mac(your key)}: server
//      forwards only if both slots are bound members of the room, the sender's address is its bound
//      address, the MAC is valid and seq is new; it rewrites mac with the RECIPIENT's key, so the
//      receiver verifies with its own key and reads `from`. seq: per member, start anywhere, +1 per
//      RELAY_DATA sent, never reset (64-packet replay window). Room is dropped 60 s after the last
//      relay/bind/heartbeat once started.
//   5. ERROR NOT_MEMBER or ROOM_CLOSED at any time: the room is gone, back to the menu.
//   6. Back to a seat (a room with REF_KEEP): a game that still runs only binds again (RELAY_BIND) and goes on with REF_IN
//      from the frame it is at. One that was closed sends REJOIN with the ticket, room, slot and key it had saved and a
//      random nonzero nonce, every 500 ms (same nonce) until JOINED; it saves the new key, binds, and its RELAY_DATA seq
//      and its inputs' counter start again. The key it had is good for another REJOIN until the new one is first used.
//      ERROR NOT_MEMBER: no seat there any more.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace tbm {

const uint32_t MAGIC = 0x534D4254; // "TBMS" as little-endian bytes
const uint8_t VERSION = 3;             // 3: rooms of 6 (ROOM grew); 2 lives on at port 7846
const int DEFAULT_PORT = 7847;
const int MAX_DATAGRAM = 1400;     // larger datagrams are dropped
const int MAX_RELAY_PAYLOAD = 1200;
const int ROOM_SLOTS = 6;          // members per room, slot 0 = host
const int QUICK_SLOTS = 6;         // a Quick Match (public) room stops at 6, like a room by code
const int CODE_LEN = 5;
// Room code alphabet: no 0/O, 1/I. 32 symbols, so 5 chars = 2^25 codes.
static const char CODE_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

enum Type : uint8_t {
    T_PING = 1,
    T_PONG,
    T_COOKIE,
    T_FIND,
    T_JOINED,
    T_ERROR,
    T_HEARTBEAT,
    T_ROOM,
    T_START,
    T_LEAVE,
    T_RELAY_BIND,
    T_RELAY_OK,
    T_RELAY_DATA,
    T_LIST,
    T_ROOMS,
    T_OTHERS,
    T_ABOUT,
    T_ROOM_ABOUT,
    T_LIST_ALL,
    T_ROOMS_ALL,
    T_IDENT,
    T_NAMES,
    T_LIST_HOSTS,
    T_HOSTS,
    T_HISTORY,
    T_HISTORY_PAGE,
    T_REJOIN,
    T_SYNC_DATA,
    T_BATTLE,
    T_BATTLES,
    T_BATTLES_PAGE,
    T_HOST_CAN,
    T_KICK,
    T_KICKED,
    T_SEATS,
    T_ROOMS_SEATS,
    T_LIST_SEATS,
    T_PLACES,
    T_PLACES_PAGE,
    T_LIST_FAR,
    T_ROOMS_FAR,
    T_TELL,
};

enum Mode : uint8_t { MODE_QUICK = 1, MODE_CREATE, MODE_JOIN, MODE_PUBLIC };
const int LIST_ROOMS = 12;        // rooms in one ROOMS reply
const int NAME_LEN = 16;          // a player's name: up to 15 printable ASCII characters, zero-filled
const int PASS_BYTES = 41;        // pass.h
enum RoomState : uint8_t { ROOM_LOBBY = 1, ROOM_STARTED };
enum MemberFlags : uint8_t { MEMBER_PRESENT = 1 };
enum NameFlags : uint8_t { NAME_KNOWN = 1, NAME_REGISTERED = 2, NAME_PC = 4, NAME_PHONE = 8 }; // KNOWN: it said who plays
enum Device : uint8_t { DEVICE_NOT_KNOWN = 0, DEVICE_PC, DEVICE_PHONE };
inline Device device_of(uint8_t name_flags) { return name_flags & NAME_PHONE ? DEVICE_PHONE : name_flags & NAME_PC ? DEVICE_PC : DEVICE_NOT_KNOWN; }

enum ErrorCode : uint8_t {
    ERR_BAD_VERSION = 1, // protocol version differs: update the game
    ERR_NO_SUCH_ROOM,    // code unknown or expired
    ERR_ROOM_FULL,
    ERR_ROOM_STARTED,    // host already pressed start
    ERR_INCOMPATIBLE,    // build or disc fingerprint differs from the room's
    ERR_BUSY,            // server tables full, try later
    ERR_LIMIT,           // too many members from this IP, or too many wrong codes: wait a minute
    ERR_ROOM_CLOSED,     // host left / timed out, or lobby expired
    ERR_NOT_MEMBER,      // you are not (or no longer) in that room
    ERR_NOT_HOST,        // START from a non-host
    ERR_NEED_PLAYERS,    // START with fewer than 2 members
    ERR_LOBBY_EXPIRED,   // the lobby never started in time: sent just before ERR_ROOM_CLOSED (older games skip it)
    ERR_KICKED,          // the host put you out of that room (KICK), for good
};

#pragma pack(push, 1)
struct Header {
    uint32_t magic;
    uint8_t version;
    uint8_t type;
};
struct Addr4 {
    uint32_t ip;   // network byte order
    uint16_t port; // network byte order
};
struct Ping {      // PING and PONG
    Header h;
    uint64_t token;
};
struct Cookie {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
};
struct Find {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint8_t mode;
    char code[CODE_LEN]; // MODE_JOIN only
    uint64_t build;      // fingerprint of the game's version and build (must match the room's)
    uint64_t disc;       // disc fingerprint (must match the room's)
    Addr4 lan;           // the game's LAN address; only private ranges are passed on
};
struct Joined {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    char code[CODE_LEN];
    uint8_t key[16];   // your member key (MACs)
    uint8_t nonce[16]; // per-room nonce for game-to-game punching
};
struct Error {
    Header h;
    uint64_t ticket;
    uint8_t code;      // ErrorCode
};
struct Heartbeat {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    Addr4 lan;
    uint64_t mac;
};
struct MemberReq {     // START, LEAVE, RELAY_BIND
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint64_t mac;
};
struct Rejoin {        // REJOIN: a MemberReq that carries a nonce; the MAC is made with the key of the last JOINED
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint64_t nonce;    // random, not 0: the same in every retry of one return
    uint64_t mac;
};
struct MemberInfo {
    uint8_t flags;     // MemberFlags
    Addr4 pub;         // as seen by the server (reflected NAT mapping)
    Addr4 lan;         // as reported by the member (0 if none / not private)
};
struct Room {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint16_t rev;      // bumps on every change; keep the highest (wraps, compare as int16)
    uint8_t state;     // RoomState
    uint8_t you;       // your slot
    char code[CODE_LEN];
    MemberInfo m[ROOM_SLOTS];
};
struct RelayOk {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
};
struct RelayData {
    Header h;
    uint32_t room;
    uint8_t from;
    uint8_t to;
    uint32_t seq;
    uint64_t mac;
    // payload follows (0..MAX_RELAY_PAYLOAD bytes)
};
struct List {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint64_t build;
    uint64_t disc;
};
struct ListedRoom {
    char code[CODE_LEN];
    uint8_t players;
};
struct Rooms {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint16_t total;    // listed rooms the game could join (more than count: not all fit)
    uint8_t count;     // entries used in r
    ListedRoom r[LIST_ROOMS];
};
struct Others {        // players waiting in open public rooms (as ROOMS counts them) this game can't join, 255 at most
    Header h;
    uint64_t ticket;
    uint8_t build;     // another game build, the same disc: another version of the game
    uint8_t disc;      // the same build, another disc: another disc image (custom levels do not count)
    uint8_t both;      // build and disc differ: the other region's disc (USA / Europe), or another version
};

const int BETA_BITS = 5, PROTO_BITS = 16 - BETA_BITS;
struct About {         // what a game runs, for people: the fingerprints alone decide who can play together
    uint8_t version[3]; // the launcher's version (0.15.0); 0.0.0 = not known (a game started without the launcher)
    uint16_t proto : PROTO_BITS; // the game's online protocol (PROTO, game/online/netplay.cpp); 0 = nothing is known (an older game)
    uint16_t beta : BETA_BITS;   // the 3 of 0.20.0-beta3; 0 = no beta. Games before it read both as one number: a beta's is a larger one,
                                 // so they say that the host is newer; theirs says 0 for a beta too
    char disc[10];     // the disc's code ("SLUS-00869"), zero-filled
};
struct AboutReq {      // ABOUT: a MemberReq that carries it
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    About about;
    uint64_t mac;
};
enum HostCan : uint8_t { HOST_CAN_KICK = 1 };
struct HostCanDo {     // HOST_CAN
    Header h;
    uint64_t ticket;
    uint32_t room;
    uint8_t what;      // HostCan
};
struct KickReq {       // KICK: a MemberReq that carries it
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint32_t id;       // the player's, as its IDENT said it: a seat may be another's by the time this comes
    uint64_t mac;
};
struct Kicked {
    Header h;
    uint64_t ticket;
    uint32_t room;
    uint32_t id;
};
// The match's battle now, or its last one while the players are in the menus.
const int LEVEL_ID = 64;                    // the most characters of a custom level's id
const uint8_t MAP_CUSTOM = 0xFF;
enum BattleState : uint8_t {
    BATTLE_RUNS = 0,
    BATTLE_PLAYED,     // to its end
    BATTLE_CUT,        // left before
    BATTLE_NONE        // none yet: the rest says nothing
};
struct BattleSeen {
    uint8_t state;     // BattleState
    uint8_t type;      // as the game's records number it: 1 Death Match, 2 Capture, 3 Domination, 4 Bomb Ball
    uint8_t map;       // the game's map, or MAP_CUSTOM: `level` says which
    uint8_t players;   // people in it
    uint8_t computers; // teams the computer plays
    char level[LEVEL_ID]; // the custom level's id, zero-filled
};
struct BattleReq {     // BATTLE: a MemberReq that carries it
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint32_t begin;    // the match's frame it began at: what tells a battle from the next on the same map
    BattleSeen battle;
    uint64_t mac;
};
enum SameFlags : uint8_t { SAME_BUILD = 1, SAME_DISC = 2 }; // the room's fingerprints and the asking game's
struct RoomAbout {
    Header h;
    uint64_t ticket;
    uint8_t same;      // SameFlags
    About about;
};
struct ListAll {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint64_t build;
    uint64_t disc;
    uint8_t pad[72];   // 0: the answer may be at most 3x the request
};
struct AnyRoom {
    char code[CODE_LEN];
    uint8_t players;
    uint8_t same;      // SameFlags: both = this game can join
    About about;
};
struct RoomsAll {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint16_t total;    // open public rooms the game could join (not all may fit)
    uint16_t others;   // and those it can't
    uint8_t count;     // entries used in r
    AnyRoom r[LIST_ROOMS];
};

// Who has the bases of the map a room's host picked so far
struct Seats {
    uint8_t players;   // the most the room takes, on any map its host has; 0: it did not say
    uint8_t bases;     // of the map; 0: none picked
    uint8_t computers; // computer teams beside the players
};
struct SeatsReq {      // SEATS: a MemberReq that carries them
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    Seats seats;
    uint64_t mac;
};
struct SeatsOfRoom {
    char code[CODE_LEN];
    Seats seats;
};
struct RoomsSeats {
    Header h;
    uint64_t ticket;
    uint8_t count;     // entries used in r
    SeatsOfRoom r[LIST_ROOMS];
};

// How far a room's host is from who reads the list, by the countries of their addresses: a guess of the ping between the two
enum Far : uint8_t { FAR_NOT_KNOWN = 0, FAR_NEAR, FAR_MIDDLE, FAR_AWAY };
const int NEAR_KM = 3000, MIDDLE_KM = 7500; // up to the first (and the same country), up to the second, above it
struct FarRoom {
    char code[CODE_LEN];
    uint8_t how_far;   // Far
    char country[2];   // ISO 3166; two zeros: the host does not show it, or it is not known
};
struct RoomsFar {
    Header h;
    uint64_t ticket;
    uint8_t count;     // entries used in r
    FarRoom r[LIST_ROOMS];
};

struct Ident {         // IDENT: a MemberReq that carries it
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint32_t id;       // the game's own id, as the peers know it; not 0
    char name[NAME_LEN];
    uint8_t pass[PASS_BYTES]; // all 0: a guest
    uint64_t mac;
};
enum Tells : uint8_t { TELLS_PC = 1, TELLS_PHONE = 2, TELLS_COUNTRY = 4 };
struct Tell {          // TELL: a MemberReq that carries them
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint32_t room;
    uint8_t slot;
    uint8_t tells;     // Tells
    uint64_t mac;
};
struct NamedMember {
    uint32_t id;       // 0: nobody, or it did not say
    uint8_t flags;     // NameFlags
    char name[NAME_LEN];
};
struct Names {
    Header h;
    uint64_t ticket;
    uint32_t room;
    NamedMember m[ROOM_SLOTS];
};
struct NamedHost {
    char code[CODE_LEN];
    uint8_t flags;     // NameFlags
    char name[NAME_LEN];
};
struct Hosts {
    Header h;
    uint64_t ticket;
    uint8_t count;     // entries used in r
    NamedHost r[LIST_ROOMS];
};

// ---------------------------------------------------------------- history
// Who played and when, for the project's own panel (team-buddies-maps, app/Match/History.php reads these bytes). The
// server keeps the last rooms in memory, open and closed; the maps server asks every minute and keeps them. No room
// code (it would let its reader into an open room) and no address is in it. One restart of this server = one `boot`.
const int HISTORY_MAC = 16;      // HMAC-SHA256(the key of pass.h, everything before it), cut
const int HISTORY_PEOPLE = 16;   // in one room's record: with those who left before the start (the oldest go first)
enum HistoryEnd : uint8_t {      // why a room closed
    END_OPEN = 0,
    END_LEFT,                    // everyone left; before the start, the host did
    END_HOST_SILENT,             // before the start: the host's game went silent
    END_EXPIRED,                 // it never started in time
    END_SILENT,                  // started, then nothing came any more: with no referee, that says nothing of its length
    END_ADDRESS,                 // started with players who joined the host by address: the server saw neither them nor the end
};
enum HistoryGone : uint8_t {     // why a player left; the referee's reason is GONE_REFEREE + RefOutWhy
    GONE_NO = 0,
    GONE_LEFT,
    GONE_SILENT,
    GONE_CLOSED,                 // the room closed
    GONE_REFEREE = 16,
};
struct HistoryReq {
    Header h;
    uint64_t ticket;
    uint64_t cookie;
    uint64_t boot;               // of the last answer, 0 none: another than this one's = from the start
    uint64_t after;              // the last answer's upto
    uint8_t mac[HISTORY_MAC];
};
struct HistoryPage {
    Header h;
    uint64_t ticket;
    uint64_t boot;
    uint64_t upto;               // the next request's `after`
    uint32_t now;                // seconds since 1970, as all the times below
    uint8_t more;                // 1: ask again now
    uint8_t count;               // records that follow; then the MAC (HISTORY_MAC bytes)
};
struct HistoryRoom {             // a room as it is now: a later record of the same n takes its place
    uint32_t n;                  // its number in this boot, from 1
    uint32_t opened, started, ended; // 0: not yet
    uint8_t mode;                // Mode it was made with: QUICK, CREATE (private) or PUBLIC
    uint8_t end;                 // HistoryEnd
    uint8_t referee;             // the players of the referee's battle, 0: none was asked for
    About about;                 // what its host runs
    uint8_t people;              // HistoryPerson that follow
};
struct HistoryPerson {
    uint32_t account;            // a registered player's, 0: a guest
    uint8_t flags;               // NameFlags
    uint8_t gone;                // HistoryGone
    uint32_t came, left;         // left 0: still there
    char name[NAME_LEN];
};
// The battles played in those rooms, asked for apart (BATTLES is a HistoryReq and BATTLES_PAGE a HistoryPage, with places of
// their own for `after` and `upto`): a panel and a server of which only one knows them still agree on the rest.
struct HistoryBattle {           // a later record of the same n takes its place
    uint32_t n;                  // its number in this boot, from 1
    uint32_t room;               // HistoryRoom.n
    uint32_t started, seen;      // by this server's clock; seen: the last word of it, its end when it no longer runs
    BattleSeen battle;           // still "runs" in a room that ended: it was cut with it
};
// From which countries people played, to know where a second server would help (PLACES is a HistoryReq and PLACES_PAGE a
// HistoryPage, with places of their own too). These are totals: nothing in them says of which room, day or player they are,
// so that a country never stands beside a name of the records above. A player who was in a match counts once for that match,
// when they leave it or it ends.
const uint16_t PING_NEAR_MS = 80, PING_MIDDLE_MS = 150; // up to the first, up to the second, above it
const int PING_BANDS = 3;
struct HistoryPlace {            // a later record of the same month and country takes its place
    uint32_t month;              // 202612: December 2026, UTC
    char country[2];             // ISO 3166, two zeros: not known
    uint32_t players;
    uint32_t pings[PING_BANDS];  // of those players, how many had each ping. The others' is not known: no referee
    uint32_t ping_sum;           // of the pings known, ms: over their number it is the average
};

// ---------------------------------------------------------------- input referee
// A battle may ask the server to be its input referee. The messages below are the payload of RELAY_DATA sent to, or
// coming from, member REF_MEMBER (so the relay's MAC, replay window and limits apply; a server without a referee
// drops them and the game plays as before). The server owns the frame clock: every tick it takes one input per
// player (the oldest it holds), or repeats that player's last one (REF_REPEAT ticks, then "idle"), and sends the
// decided frames to every player. A game runs a frame only with its decided inputs. The server never looks inside
// an input. All numbers little-endian.
const uint8_t REF_MEMBER = 0xFE;
const int REF_PLAYERS = 6;
const int REF_INPUT = 6;         // bytes of one input
const int REF_IN_MAX = 8;        // inputs in one REF_IN (the newest and the ones before it)
const int REF_FRAMES_MAX = 12;   // decided frames in one REF_FRAME
// A game keeps the decided frames [need, need + REF_CLIENT_HOLD) it is sent and drops the rest (all versions so far).
// Not on the wire: a limit for the server, which sends at most REF_WIN (tbmatch.cpp) frames past a game's need.
const uint32_t REF_CLIENT_HOLD = 64;
const int REF_REPEAT = 15;       // ticks a missing input is replaced by the last one before the player is idle
// How long a frame of the game lasts. A game says it when it opens the referee (REF_OWN_TICK), and the server keeps that
// pace for the whole session. One that does not say it, 0.19 and before, gets REF_TICK_US, 59.94 frames a second.
const uint32_t REF_TICK_US = 16683;
const uint32_t REF_TICK_LEAST_US = 10000, REF_TICK_MOST_US = 40000;   // another one is malformed
enum RefType : uint8_t { REF_OPEN = 1, REF_OK, REF_IN, REF_FRAME, REF_BYE, REF_SEATS, REF_SYNC, REF_SYNC_STATE };
enum RefOpenFlags : uint8_t {
    REF_KEEP = 1,        // seats are kept, see RefSeats
    REF_TIMED_INPUTS = 2, // a game may say which frame each input is for (REF_TIMED)
    REF_OWN_TICK = 4     // the message is a RefOpenTick
};
enum RefInFlags : uint8_t {
    REF_LOADING = 1,     // the game is in a load: hold the clock
    REF_TIMED = 2,       // seq is a frame, see below
};
// Inputs with a frame (REF_TIMED, only when REF_OK granted REF_TIMED_INPUTS). A game with rollback has already used its own
// inputs when it sends them, so it says for which decided frames they are: RefIn.seq is then the frame of the newest input,
// and the `count` inputs are those of the frames seq-count+1 .. seq. The server takes an input for its frame and for no
// other, up to REF_TIMED_AHEAD frames ahead. A frame whose input is not here in time gets the player's newest input for a
// frame before it (REF_REPEAT times, then idle): one that comes late still counts from the next frame to decide on.
// RefFrame.queue says how far ahead the server holds inputs, so the game knows whether it is early enough: the frames from
// the next one to decide to the newest one it has an input for. A game may change between the two kinds from packet to
// packet (between battles it does); seq as a counter then goes on from where it was.
const uint32_t REF_TIMED_AHEAD = 64;
// OUT: you were dropped. VOTE: on a desync this server drops the players outside a strict majority (servers
// before it send 0: then a desync ends the match for everyone, as before)
enum RefFrameFlags : uint8_t { REF_RUNNING = 1, REF_HELD = 2, REF_OUT = 4, REF_FREE = 8, REF_VOTE = 16 };
enum RefOutWhy : uint8_t { // RefFrame.why with REF_OUT (servers before it send 0)
    REF_WHY_UNKNOWN = 0, REF_WHY_LEFT, REF_WHY_NEVER_CAME, REF_WHY_SILENT, REF_WHY_TOO_FAR, REF_WHY_BEHIND,
    REF_WHY_LOADING, REF_WHY_DESYNC
};
struct RefOpen {       // host -> server, before the battle starts; answered by REF_OK
    uint8_t type;
    uint8_t players;   // 2..6
};
struct RefOk {
    uint8_t type;
    uint8_t players;
    uint32_t tick_us;
};
struct RefOpenEx {     // REF_OPEN with flags; answered by RefOkEx. An older server drops it: ask again with RefOpen
    uint8_t type;
    uint8_t players;
    uint8_t flags;     // RefOpenFlags
};
struct RefOpenTick {   // REF_OPEN with REF_OWN_TICK; answered by RefOkEx
    RefOpenEx open;
    uint32_t tick_us;
};
struct RefOkEx {
    uint8_t type;
    uint8_t players;
    uint32_t tick_us;
    uint8_t flags;     // those the server grants
};
// With REF_KEEP a player who goes silent, falls behind or loads for too long is not out: its seat is kept until it says
// goodbye (REF_BYE, LEAVE) or the room ends. Meanwhile its input is "idle" in the decided frames, the same on every machine.
// The server holds the last frames (2 minutes, more at a slower pace): a game that comes back within them runs what it
// missed and plays again once it is level. While nobody is heard the clock stands; after 60 s with nobody who can go on, everyone is out.
enum SeatState : uint8_t {
    SEAT_HERE = 1,
    SEAT_AWAY,         // nothing comes from it
    SEAT_CATCHING,     // heard, and running the frames it missed: its inputs do not count yet
    SEAT_LOST,         // heard, but it needs the match from another player (REF_SYNC): the frames it lacks are no longer
                       // held, its game was closed, or it differs from the others' (a desync)
    SEAT_OUT,          // for good (REF_OUT)
};
struct RefSeats {      // server -> game, with REF_KEEP: at every change and once a second. For people, not for the game's rules
    uint8_t type;
    uint8_t players;
    uint8_t seat[REF_PLAYERS]; // SeatState, 0 past `players`
    uint32_t oldest;   // the first decided frame still held
    uint32_t next;     // the next frame to decide
};
// How a player in SEAT_LOST gets the match again. It says what it lacks with REF_SYNC_STATE, every 500 ms until REF_SYNC
// comes: a game that was closed first SYNC_START (what the match was started with), then, once it stands in the same battle,
// SYNC_MATCH (the match as it is); one that differs from the others SYNC_MATCH at once. The server picks who sends it: the
// player with the best connection of those who play. REF_SYNC goes to both, twice a second until it is over. They pass the
// thing in SYNC_DATA, in their own format. The sender takes the match after frame `after`; where it can't yet (no battle
// runs) it says SYNC_WAIT once a second; so does the receiver while it loads what came. At the end the receiver says SYNC_DONE, with the first decided frame it needs, and
// catches up; SYNC_FAILED from either one, 5 s without a piece or a sender who drops out: another player sends it.
// It is over with REF_SYNC on = 0, or when none came for 2 s.
// On a desync those outside the majority are SEAT_LOST; with no majority, those who differ from the first player who plays.
// The fourth time within 5 minutes the player is out (REF_WHY_DESYNC).
const uint32_t REF_NO_FRAME = 0xFFFFFFFF; // RefIn.need of a game that was closed and has no match yet
enum SyncKind : uint8_t { SYNC_START = 1, SYNC_MATCH };
enum SyncState : uint8_t { SYNC_WANT = 1, SYNC_WAIT, SYNC_DONE, SYNC_FAILED };
struct RefSync {       // server -> the two games
    uint8_t type;
    uint8_t kind;      // SyncKind
    uint8_t on;        // 1; 0 = this one is over
    uint8_t from, to;  // players
    uint8_t from_member, to_member; // the same as members, for SYNC_DATA
    uint32_t id;       // not 0
    uint32_t after;    // SYNC_MATCH: a decided frame
    uint16_t rate;     // KB/s (1024 bytes, headers too) the sender must stay under
};
struct RefSyncState {  // game -> server
    uint8_t type;
    uint8_t player;    // who says it
    uint8_t state;     // SyncState
    uint8_t kind;      // SyncKind
    uint32_t id;       // RefSync.id; 0 with SYNC_WANT
    uint32_t need;     // SYNC_DONE of a SYNC_MATCH
};
struct RefIn {         // game -> server: once per frame run, and as a keep-alive while it waits or loads
    uint8_t type;
    uint8_t player;    // 0..players-1
    uint8_t count;     // inputs that follow, 0..REF_IN_MAX: counters seq-count+1 .. seq
    uint8_t flags;
    uint32_t seq;      // counter of the newest input (the first one is 1); with REF_TIMED the frame it is for
    uint32_t need;     // first decided frame this game does not have yet
    uint32_t clock;    // sender's clock in ms, echoed in REF_FRAME
    uint16_t rtt;      // its round trip to the server in ms (0xFFFF = not known)
    uint32_t hash_frame;
    uint64_t hash;     // its state fingerprint at hash_frame (0 = none)
    // count x REF_INPUT bytes follow
};
struct RefDecided {    // one decided frame
    uint8_t gone;      // bit p: player p is out from this frame on (its input bytes are 0)
    uint8_t idle;      // bit p: no input from player p for too long: neutral pad (its input bytes are 0)
    uint8_t in[REF_PLAYERS][REF_INPUT];
};
struct RefFrame {      // server -> game
    uint8_t type;
    uint8_t count;     // decided frames that follow, 0..REF_FRAMES_MAX: frames first .. first+count-1
    uint8_t players;
    uint8_t flags;
    uint8_t queue;     // inputs of the receiver the server still holds; with REF_TIMED how far ahead they reach
    uint8_t why;       // RefOutWhy, with REF_OUT
    uint16_t hold;     // 0.1 ms between the server getting `echo` and sending this (0xFFFF = too long)
    uint32_t first;
    uint32_t next;     // the server's next frame to decide
    uint32_t echo;     // the newest RefIn.clock from the receiver
    uint16_t rtt[REF_PLAYERS];
    uint32_t hash_frame[REF_PLAYERS];
    uint64_t hash[REF_PLAYERS];
    // count x RefDecided follow
};
#pragma pack(pop)

static_assert(sizeof(Header) == 6, "wire size");
static_assert(sizeof(Ping) == 14, "wire size");
static_assert(sizeof(Cookie) == 22, "wire size");
static_assert(sizeof(Find) == 50, "wire size");
static_assert(sizeof(Joined) == 64, "wire size");
static_assert(sizeof(Error) == 15, "wire size");
static_assert(sizeof(Heartbeat) == 41, "wire size");
static_assert(sizeof(MemberReq) == 35, "wire size");
static_assert(sizeof(Rejoin) == 43 && sizeof(Joined) <= 3 * sizeof(Rejoin), "wire size, amplification");
static_assert(sizeof(RefOpenEx) == 3 && sizeof(RefOpenTick) == 7 && sizeof(RefOkEx) == 7 && sizeof(RefSeats) == 16, "wire size");
static_assert(sizeof(RefSync) == 17 && sizeof(RefSyncState) == 12, "wire size");
static_assert(sizeof(Room) == 113, "wire size");
static_assert(sizeof(RelayOk) == 27, "wire size");
static_assert(sizeof(RelayData) == 24, "wire size");
static_assert(sizeof(List) == 38, "wire size");
static_assert(sizeof(Rooms) == 97, "wire size");
static_assert(sizeof(Others) == 17, "wire size");
static_assert(sizeof(About) == 15, "wire size");
static_assert(sizeof(AboutReq) == 50, "wire size");
static_assert(sizeof(RoomAbout) == 30, "wire size");
static_assert(sizeof(HostCanDo) == 19 && sizeof(KickReq) == 39 && sizeof(Kicked) == 22, "wire size");
static_assert(sizeof(ListAll) == 110, "wire size");
static_assert(sizeof(RoomsAll) == 291, "wire size");
static_assert(sizeof(RoomsAll) <= 3 * sizeof(ListAll), "amplification");
static_assert(sizeof(RoomsFar) == 111 && sizeof(Tell) == 36, "wire size");
static_assert(sizeof(Ident) == 96, "wire size");
static_assert(sizeof(Names) == 144, "wire size");
static_assert(sizeof(Hosts) == 279, "wire size");
static_assert(sizeof(HistoryReq) == 54, "wire size");
static_assert(sizeof(HistoryPage) == 36, "wire size");
static_assert(sizeof(HistoryRoom) == 35, "wire size");
static_assert(sizeof(HistoryPerson) == 30, "wire size");
static_assert(sizeof(BattleReq) == 108, "wire size");
static_assert(sizeof(HistoryBattle) == 85, "wire size");
static_assert(sizeof(HistoryPlace) == 26, "wire size");
static_assert(sizeof(HistoryPage) + sizeof(HistoryRoom) + HISTORY_PEOPLE * sizeof(HistoryPerson) + HISTORY_MAC <= MAX_DATAGRAM,
              "one record always fits");
static_assert(sizeof(Names) <= 3 * sizeof(Ident) && sizeof(Hosts) <= 3 * sizeof(ListAll), "amplification");
static_assert(sizeof(RoomAbout) + sizeof(Error) <= 3 * sizeof(Find), "amplification"); // both answer one FIND
// ROOM answers HEARTBEAT and goes only to addresses that passed the cookie check
static_assert(sizeof(Joined) <= 3 * sizeof(Find) && sizeof(Room) <= 3 * sizeof(Heartbeat), "amplification");
static_assert(sizeof(Rooms) + sizeof(Others) <= 3 * sizeof(List), "amplification"); // both answer one LIST
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "tbmatch wire structs assume a little-endian host"
#endif

// SipHash-2-4 (64-bit output), written from the reference by Jean-Philippe Aumasson and
// Daniel J. Bernstein (https://github.com/veorq/SipHash, CC0 1.0 public domain dedication).
inline uint64_t sip_rotl(uint64_t x, int b) { return (x << b) | (x >> (64 - b)); }
inline uint64_t sip_load64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}
inline void sip_round(uint64_t& v0, uint64_t& v1, uint64_t& v2, uint64_t& v3) {
    v0 += v1; v1 = sip_rotl(v1, 13); v1 ^= v0; v0 = sip_rotl(v0, 32);
    v2 += v3; v3 = sip_rotl(v3, 16); v3 ^= v2;
    v0 += v3; v3 = sip_rotl(v3, 21); v3 ^= v0;
    v2 += v1; v1 = sip_rotl(v1, 17); v1 ^= v2; v2 = sip_rotl(v2, 32);
}
inline uint64_t siphash24(const uint8_t key[16], const void* data, size_t len) {
    const uint8_t* in = (const uint8_t*)data;
    uint64_t k0 = sip_load64(key), k1 = sip_load64(key + 8);
    uint64_t v0 = 0x736f6d6570736575ULL ^ k0, v1 = 0x646f72616e646f6dULL ^ k1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ k0, v3 = 0x7465646279746573ULL ^ k1;
    size_t end = len - (len % 8);
    for (size_t i = 0; i < end; i += 8) {
        uint64_t m = sip_load64(in + i);
        v3 ^= m;
        sip_round(v0, v1, v2, v3);
        sip_round(v0, v1, v2, v3);
        v0 ^= m;
    }
    uint64_t b = (uint64_t)len << 56;
    for (size_t i = 0; i < len % 8; i++) b |= (uint64_t)in[end + i] << (8 * i);
    v3 ^= b;
    sip_round(v0, v1, v2, v3);
    sip_round(v0, v1, v2, v3);
    v0 ^= b;
    v2 ^= 0xff;
    for (int i = 0; i < 4; i++) sip_round(v0, v1, v2, v3);
    return v0 ^ v1 ^ v2 ^ v3;
}

// MAC of a packet: zeroes the 8-byte mac field at mac_off IN PLACE, then hashes the whole packet.
// Sender: m = packet_mac(key, buf, n, off); memcpy(buf + off, &m, 8).
// Receiver: save the field, compute, compare with mac_equal().
inline uint64_t packet_mac(const uint8_t key[16], void* pkt, size_t n, size_t mac_off) {
    memset((uint8_t*)pkt + mac_off, 0, 8);
    return siphash24(key, pkt, n);
}
inline bool mac_equal(uint64_t a, uint64_t b) { // constant time
    uint64_t d = a ^ b;
    d |= d >> 32;
    d |= d >> 16;
    d |= d >> 8;
    return (d & 0xff) == 0;
}

// A name from the wire: printable ASCII, no space at either end nor two together, zero-filled; no brackets, which mark a
// guest ([GUEST]Name, put before it only where it is drawn)
inline void name_clean(char (&name)[NAME_LEN]) {
    char out[NAME_LEN] = {};
    int n = 0;
    for (int i = 0; i < NAME_LEN && name[i] && n < NAME_LEN - 1; i++) {
        const char c = name[i];
        if (c < ' ' || c > '~' || c == '[' || c == ']' || (c == ' ' && (!n || out[n - 1] == ' '))) continue;
        out[n++] = c;
    }
    while (n && out[n - 1] == ' ') out[--n] = 0;
    memcpy(name, out, sizeof out);
}

// ---------------------------------------------------------------- what a game runs, in words
// The launcher's room list and the game's refusals (a code, an address) say the same thing, from here.
inline About about_make(const char* version, uint16_t proto, const char* disc) { // version: "0.15.0", "0.20.0-beta3" ("" = not known)
    About a;
    memset(&a, 0, sizeof a);
    unsigned v[3] = {}, beta = 0;
    if (sscanf(version, "%u.%u.%u-beta%u", &v[0], &v[1], &v[2], &beta) >= 3 && v[0] < 256 && v[1] < 256 && v[2] < 256) {
        for (int i = 0; i < 3; i++) a.version[i] = (uint8_t)v[i];
        a.beta = beta < 1u << BETA_BITS ? beta : (1u << BETA_BITS) - 1;
    }
    a.proto = proto & ((1u << PROTO_BITS) - 1);
    for (size_t i = 0; i < sizeof a.disc && disc[i]; i++) a.disc[i] = disc[i];
    return a;
}
inline About about_clean(About a) { // from the wire: a disc code is capital letters, digits and '-'
    bool end = false;
    for (char& c : a.disc) {
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) end = true;
        if (end) c = 0;
    }
    return a;
}
inline std::string about_version(const About& a) { // "0.15.0", "0.20.0-beta3", "" = not known
    if (!a.version[0] && !a.version[1] && !a.version[2]) return "";
    return std::to_string(a.version[0]) + "." + std::to_string(a.version[1]) + "." + std::to_string(a.version[2]) +
           (a.beta ? "-beta" + std::to_string(a.beta) : "");
}
inline int about_order(const About& a, const About& b) { // above 0: a's version came after b's
    const int c = memcmp(a.version, b.version, sizeof a.version);
    const int definitive = 1 << BETA_BITS; // it comes after all of its betas
    return c ? c : (a.beta ? a.beta : definitive) - (b.beta ? b.beta : definitive);
}
inline bool about_newer(const About& a, const About& b) { // a's game came after b's, as far as the two say
    return a.proto != b.proto ? a.proto > b.proto : about_order(a, b) > 0;
}
inline std::string about_disc(const About& a) { // "USA disc (SLUS-00869)", "" = not known
    const std::string code(a.disc, strnlen(a.disc, sizeof a.disc));
    if (code.empty()) return "";
    const char* region = code.compare(0, 4, "SLUS") == 0 ? "USA " : code.compare(0, 4, "SCES") == 0 ? "European " : "";
    return region + ("disc (" + code + ")");
}
// what a player whom the host put out of its room is told (ERR_KICKED); the launcher knows it by these words
inline const char* const KICKED_WORDS = "The host kicked you out of this room: you can't come back to it.";
// Why `mine` can't join a room whose host runs `host`, and what to do about it; same: SameFlags
inline std::string about_mismatch(const About& mine, const About& host, uint8_t same) {
    if (!host.proto) { // a game from before About: 0.15.0 or older
        if (same & SAME_BUILD) return "The host's game data is not the same as yours: you both need the same numbers in the folders values, animations and models.";
        return "The host has an older version of the game: they need to update.";
    }
    std::string s;
    const std::string hd = about_disc(host), md = about_disc(mine), hv = about_version(host), mv = about_version(mine);
    const bool other_disc = !hd.empty() && !md.empty() && hd != md;
    if (other_disc) // the code of this one only where the region does not tell them apart
        s = "This room needs the " + hd + ": you have the " +
            (hd.substr(0, hd.find('(')) != md.substr(0, md.find('(')) ? md.substr(0, md.find(" (")) : md) + ".";
    const int c = about_order(host, mine);
    const bool versions = !hv.empty() && !mv.empty() && c != 0;
    if (host.proto != mine.proto || (versions && !other_disc && !(same & SAME_BUILD))) {
        const bool newer = about_newer(host, mine);
        if (!s.empty()) s += " ";
        if (versions && newer == (c > 0))
            s += newer ? "The host has version " + hv + ", you have " + mv + ": update to play together."
                       : "The host has version " + hv + ", older than yours (" + mv + "): they need to update.";
        else // a build between two releases, or one started without the launcher
            s += newer ? "The host has a newer build of the game: update to play together."
                       : "The host has an older build of the game: they need to update.";
    } else if (s.empty()) {
        s = same & SAME_BUILD ? "The host's game data is not the same as yours: you both need the same numbers in the folders values, animations and models."
                              : "The host has another build of the same version: you both need the released one.";
    }
    return s;
}

} // namespace tbm
