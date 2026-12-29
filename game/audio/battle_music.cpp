// battle_music.cpp - see battle_music.h.
#include "battle_music.h"
#include "game/battle/sounds/heard.h"
#include "game/battle/sounds/sound_routines.h"
#include "game/console/psx.h"
#include "game/data/custom_levels.h"
#include "game/data/disc_songs.h"
#include "game/data/own_sounds.h"
#include "game/online/snapshot.h"
#include "shared/mp3.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cstdio>
#include <iterator>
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
    Mp3 ours;                                        // one of these two is open, or there is no music: the port's song or the level's,
    DiscSong of_disc;                                // or what the disc has, which is only sung once
    u64 place = 0;                                   // so many values of it were read
    Piece piece;
    float loudness = 1;                              // of the song, beside what its file has
    double part = 0;                                 // how much of the way from the value before to the next one is behind
    s16 before[2] = {}, next[2] = {};                // for the left ear and the right

    bool has_song() const { return ours.is_open() || of_disc.rate(); }
    int rate() const { return ours.is_open() ? ours.rate() : of_disc.rate(); }
};
std::unique_ptr<Player> s_player;                    // none: nothing was asked for

// ---------------------------------------------------------------- which song it is

// The songs of battles: a level can have another of them, or one of its own. All others are the same everywhere
constexpr char SONGS_OF_BATTLES[] = "TEAMBUDG";

bool open_song_of_level(Player& player, const tbmap::Map& level) {
    if (level.song.empty()) return false;
    if (player.ours.open(level.song)) return true;
    plog("music: %s: its music.mp3 can't be read, the game's song plays\n", level.name.c_str());
    return false;
}

void open_song(Player& player) {
    std::string file = player.asked.file;
    u32 number = player.asked.number;
    const tbmap::Map* const level = file == SONGS_OF_BATTLES || file == own_sounds::SONG_OF_MAP ? custom_levels::picked() : nullptr;
    if (level && open_song_of_level(player, *level)) return;
    if (level && level->music >= 0) {
        file = SONGS_OF_BATTLES;
        number = (u32)level->music;
    }
    constexpr float AS_LOUD_AS_THE_DISCS = 1.5f;     // our songs are 1 to 6 dB softer than those they stand for, some 3.5 on average
    if (player.ours.open(own_sounds::song_in_place_of(file, number))) {
        player.loudness = AS_LOUD_AS_THE_DISCS;
        return;
    }
    if (!player.of_disc.open(file, number)) plog("music: there is no song %u of %s\n", number, file.c_str());
}

// ---------------------------------------------------------------- its values

void read_piece(Player& player) {
    Piece& piece = player.piece;
    piece.next = 0;
    if (player.ours.is_open() && player.asked.times == music::AGAIN_AND_AGAIN) {
        player.ours.read(piece.left, piece.right, Piece::VALUES);   // on from its beginning, without a pause
        player.place = player.ours.place();
        return;
    }
    const size_t got = player.ours.is_open() ? player.ours.read_once(piece.left, piece.right, Piece::VALUES)
                                             : player.of_disc.read(piece.left, piece.right, Piece::VALUES);
    player.place += got;
    std::fill(piece.left + got, std::end(piece.left), (s16)0);
    std::fill(piece.right + got, std::end(piece.right), (s16)0);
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
    if (!s_player || !s_player->has_song()) return;
    Player& player = *s_player;
    const double step = (double)player.rate() / SOUND_RATE;
    for (int i = 0; i < count; i++) {
        for (int ear = 0; ear < 2; ear++)
            both[2 * i + ear] += (s32)((player.before[ear] + (player.next[ear] - player.before[ear]) * player.part) * player.loudness);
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

// SYS 8003E9CC ()
void music_stops(CPU*) { music::stop(); }

// ---------------------------------------------------------------- the snapshot (snapshot.h)

// The song goes on where it was
void battle_music_snap(Snap& s) {
    s.section("MUSI");
    bool is_asked = s_player != nullptr;
    s.value(is_asked);
    if (s.loading) s_player = is_asked ? std::make_unique<Player>() : nullptr;
    if (!is_asked) return;
    Player& player = *s_player;
    s.value(player.asked);
    s.value(player.place);
    s.value(player.piece);
    s.value(player.part);
    s.value(player.before);
    s.value(player.next);
    if (!s.loading || !s.ok) return;
    open_song(player);
    if (player.ours.is_open()) player.ours.go_to(player.place);
    else if (player.of_disc.rate()) player.of_disc.go_to(player.place);
}
