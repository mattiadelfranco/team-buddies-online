// battle_music.cpp - see battle_music.h. How loud the music is, the sound chip still decides (spu.cpp).
#include "battle_music.h"
#include "menu_music.h"
#include "game/battle/sounds/heard.h"
#include "game/console/psx.h"
#include "game/data/disc_songs.h"
#include "game/online/snapshot.h"
#include "shared/mp3.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

namespace {

struct Request {                                     // what the battle asked for
    char file[16];
    u32 number;
    music::Times times;
};

// A song's values are read some at a time, for they come from a file
struct Piece {
    static constexpr size_t VALUES = 2048;
    s16 left[VALUES] = {}, right[VALUES] = {};
    size_t next = VALUES;                            // which of them is heard next, VALUES: another piece has to be read
};

struct Player {
    Request asked{};
    bool is_paused = false;
    DiscSong of_disc;                                // one of these two is open, or there is no music
    Mp3 of_level;                                    // the level's music.mp3, which goes on from its beginning by itself
    u64 place = 0;                                   // so many values of the disc's song were read,
    u64 rest_left = 0;                               // and after its end so many are silent before it begins again
    Piece piece;
    double part = 0;                                 // how much of the way from the value before to the next one is behind
    s16 before[2] = {}, next[2] = {};                // for the left ear and the right

    bool has_song() const { return of_level.is_open() || of_disc.rate(); }
    int rate() const { return of_level.is_open() ? of_level.rate() : of_disc.rate(); }
};
std::unique_ptr<Player> s_player;                    // none: nothing was asked for

// ---------------------------------------------------------------- which song it is

// The songs of battles: a level can have another of them, or one of its own. All others are the same everywhere
constexpr char SONGS_OF_BATTLES[] = "TEAMBUDG";

bool open_song_of_level(Player& player, const tbmap::Map& level) {
    if (level.song.empty()) return false;
    if (player.of_level.open(level.song)) return true;
    plog("music: %s: its music.mp3 can't be read, the game's song plays\n", level.name.c_str());
    return false;
}

void open_song(Player& player) {
    u32 number = player.asked.number;
    const tbmap::Map* const level = std::string(player.asked.file) == SONGS_OF_BATTLES ? cd_level_picked() : nullptr;
    if (level && open_song_of_level(player, *level)) return;
    if (level && level->music >= 0) number = (u32)level->music;
    if (!player.of_disc.open(player.asked.file, number)) plog("music: there is no song %u of %s\n", number, player.asked.file);
}

// ---------------------------------------------------------------- its values

// The console's drive looked only now and then whether a song was over, and then had to find its beginning: between the two
// there were 5 to 8 seconds without a sound. The music is meant to be heard with them
constexpr u64 SECONDS_OF_REST = 6;

void read_of_disc(Player& player, Piece& piece) {
    size_t got = 0;
    if (!player.rest_left) {
        got = player.of_disc.read(piece.left, piece.right, Piece::VALUES);
        player.place += got;
        if (got < Piece::VALUES) player.rest_left = SECONDS_OF_REST * (u64)player.of_disc.rate();
    }
    const size_t silent = Piece::VALUES - got;
    std::fill_n(piece.left + got, silent, (s16)0);
    std::fill_n(piece.right + got, silent, (s16)0);
    if (!silent || player.asked.times == music::ONCE) return;
    player.rest_left -= std::min<u64>(player.rest_left, silent);
    if (player.rest_left) return;
    player.of_disc.go_to(0);
    player.place = 0;
}

void read_piece(Player& player) {
    Piece& piece = player.piece;
    if (player.of_level.is_open()) player.of_level.read(piece.left, piece.right, Piece::VALUES);
    else read_of_disc(player, piece);
    piece.next = 0;
}

void go_on_by_one(Player& player) {
    if (player.piece.next == Piece::VALUES) read_piece(player);
    player.before[0] = player.next[0];
    player.before[1] = player.next[1];
    player.next[0] = player.piece.left[player.piece.next];
    player.next[1] = player.piece.right[player.piece.next];
    player.piece.next++;
}

}  // namespace

void battle_music_add(s32* both, int count) {
    if (!s_player || s_player->is_paused || !s_player->has_song()) return;
    Player& player = *s_player;
    const double step = (double)player.rate() / SPU_RATE;
    for (int i = 0; i < count; i++) {
        for (int ear = 0; ear < 2; ear++)
            both[2 * i + ear] += (s32)(player.before[ear] + (player.next[ear] - player.before[ear]) * player.part);
        for (player.part += step; player.part >= 1; player.part--) go_on_by_one(player);
    }
}

// ---------------------------------------------------------------- what a battle asks for (heard.h)

void music::play(const char* file, u32 number, Times times) {
    s_player = std::make_unique<Player>();
    Request& asked = s_player->asked;
    snprintf(asked.file, sizeof asked.file, "%s", file);
    asked.number = number;
    asked.times = times;
    open_song(*s_player);
}

void music::stop() { s_player.reset(); }

void music::silence_menus() { menu_music_silence(); }

void music::pause() {
    if (s_player) s_player->is_paused = true;
}

bool music::go_on() {
    if (!s_player || !s_player->is_paused) return false;
    s_player->is_paused = false;
    return true;
}

// SYS 8003EA50 (): the pause's menu lets the music go on. The menus' own is still the CD's -> whether it was a battle's
bool music_goes_on(CPU*) { return music::go_on(); }

// SYS 8003E9CC (): the game stops the music, that of the CD and a battle's
void music_stops(CPU*) { music::stop(); }

// ---------------------------------------------------------------- the snapshot (snapshot.h)

// The disc's song goes on where it was. The level's own begins again, after the piece that was read of it
void battle_music_snap(Snap& s) {
    s.section("MUSI");
    bool is_asked = s_player != nullptr;
    s.value(is_asked);
    if (s.loading) s_player = is_asked ? std::make_unique<Player>() : nullptr;
    if (!is_asked) return;
    Player& player = *s_player;
    s.value(player.asked);
    s.value(player.is_paused);
    s.value(player.place);
    s.value(player.rest_left);
    s.value(player.piece);
    s.value(player.part);
    s.value(player.before);
    s.value(player.next);
    if (!s.loading || !s.ok) return;
    open_song(player);
    if (player.of_disc.rate()) player.of_disc.go_to(player.place);
}
