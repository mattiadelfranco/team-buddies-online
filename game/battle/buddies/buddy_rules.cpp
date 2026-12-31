// buddy_rules.cpp - see buddy_rules.h
//
// A kind of unit has a record of its moves (namespace moveset): for each category (jump, kick...) a chain of clips, and a
// clip says which frames of which animation it goes through. When a battle has been laid out, the kinds of Buddy the pack
// has animations for get a copy of that record in the port's memory, whose clips go through an animation made of the pack's. Its
// poses are in the battle's memory, so that who comes back to a match has them with the snapshot. The
// game's own records and frames stay as they are, and its code then does all the rest: it plays the move to its last
// frame, and reads the palms from it.
#include "buddy_rules.h"
#include "unit_routines.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "game/hd/buddies/buddy_pose.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/models/figures.h"
#include "game/data/animations.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/region.h"

namespace {

// ---------------------------------------------------------------- a file of finished frames
// Words of 32 bits, low byte first: MAGIC, how many moves; then for each move looks, category, parts, frames, and for each
// bone of each of its parts the frames, two words each (maths::bone_rest).

const u32 MAGIC = 0x314D4254;                   // "TBM1"
const int WORDS_A_FRAME = 2;
const u32 MOST_MOVES = 64;

// The bones of the game's skeleton that each part of a pack moves: a hand is a palm and its fingers, a foot its toes and
// its heel
const int NO_BONE = -1;
const int BONES_A_PART = BUDDY_PART_BONES;
const int BONES[BUDDY_PARTS][BONES_A_PART] = {{0, NO_BONE}, {5, 6}, {7, 8}, {4, 3}, {2, 1}};
const int SKELETON_BONES = (int)BUDDY_RULES_BONES;   // the last one, the eyes, stands still in every frame of the game

struct CountingMove {
    u32 looks = 0;                              // a bit for each of hd_buddy_look()'s
    u32 category = 0;                           // moveset::
    u32 frames = 0;
    std::vector<u32> bones[SKELETON_BONES];     // the frames of a bone; none: it moves as in the game
};
typedef std::vector<CountingMove> CountingMoves;

std::vector<u8> s_own_file;
CountingMoves s_own, s_session;
bool s_in_session = false;

// the category of the game's moves an animation takes the place of. Only those whose clips are whole moves: looking out and
// losing go through several clips one after the other, and standing and walking have none
int category_of(int move) {
    switch (move) {
    case BUDDY_JUMP: return moveset::JUMP;
    case BUDDY_KICK: return moveset::KICK;
    case BUDDY_IDLE: return moveset::IDLE;
    case BUDDY_VICTORY: return moveset::VICTORY;
    case BUDDY_ORDER: return moveset::ORDER;
    case BUDDY_CELEBRATE: return moveset::CELEBRATE;
    case BUDDY_BRAKE: return moveset::BRAKE;
    }
    return -1;
}

bool category_ok(u32 category) {
    for (int move = 0; move < BUDDY_MOVES; move++) if (category_of(move) == (int)category) return true;
    return false;
}

// ---------------------------------------------------------------- from an animation to frames

// a turn in the words' measure: 256 to a circle, the other way round
u32 packed_angle(double radians) {
    const double CIRCLE = 2 * 3.14159265358979;
    return (u32)std::lround(-radians * 256 / CIRCLE) & 0xFF;
}

u32 packed_place(double place) {
    const int LEAST = -4096, MOST = 4095;       // 13 bits with their sign
    return (u32)std::clamp((int)std::lround(place), LEAST, MOST) & 0x1FFF;
}

void put_together(const u32 (&turns)[3], const u32 (&places)[3], u32 (&words)[WORDS_A_FRAME]) {
    const u32 LOW_X_BITS = 6;
    words[0] = places[0] >> LOW_X_BITS << 24 | turns[0] << 16 | turns[1] << 8 | turns[2];
    words[1] = places[0] << 26 | places[1] << 13 | places[2];
}

// One of the game's animations: its angles have 4096 to a circle
void pack_pose(const animations::Pose& pose, u32 (&words)[WORDS_A_FRAME]) {
    const int STEP = 16;
    u32 turns[3], places[3];
    for (int i = 0; i < 3; i++) {
        turns[i] = (u32)-((pose.angles[i] + STEP / 2) / STEP) & 0xFF;
        places[i] = packed_place(pose.place[i]);
    }
    put_together(turns, places, words);
}

// A bone's pose as ENG 800B1778 takes it apart: bytes with the turns about x, y and z (ENG 800B0E84 makes the matrix, z
// after y after x), then three places of 13 bits
void pack_pose(const BuddyPlace& pose, u32 (&words)[WORDS_A_FRAME]) {
    const u32 turns[] = {packed_angle(std::atan2(pose.m[2][1], pose.m[2][2])), packed_angle(std::asin(std::clamp(-pose.m[2][0], -1.0, 1.0))),
                         packed_angle(std::atan2(pose.m[1][0], pose.m[0][0]))};
    const u32 places[] = {packed_place(pose.at[0]), packed_place(pose.at[1]), packed_place(pose.at[2])};
    put_together(turns, places, words);
}

CountingMove frames_of(const BuddyAnimation& animation) {
    CountingMove move;
    move.looks = animation.looks;
    move.category = (u32)category_of(animation.move);
    move.frames = (u32)buddy_rules_frames(animation);
    for (int part = 0; part < BUDDY_PARTS; part++) {
        if (animation.parts[part].empty()) continue;
        for (u32 frame = 0; frame < move.frames; frame++) {
            const float tick = animation.length * (float)frame / (float)(move.frames - 1);
            BuddyPlace poses[BONES_A_PART];
            buddy_pose_bones(animation, part, tick, poses);
            for (int i = 0; i < BONES_A_PART; i++) {
                if (BONES[part][i] == NO_BONE) continue;
                u32 words[WORDS_A_FRAME];
                pack_pose(poses[i], words);
                std::vector<u32>& bone = move.bones[BONES[part][i]];
                bone.insert(bone.end(), words, words + WORDS_A_FRAME);
            }
        }
    }
    return move;
}

// ---------------------------------------------------------------- writing and reading the file

void put_word(std::vector<u8>& file, u32 word) {
    for (int shift = 0; shift < 32; shift += 8) file.push_back((u8)(word >> shift));
}

std::vector<u8> write_file(const CountingMoves& moves) {
    std::vector<u8> file;
    put_word(file, MAGIC);
    put_word(file, (u32)moves.size());
    for (const CountingMove& move : moves) {
        u32 bones = 0;
        for (int bone = 0; bone < SKELETON_BONES; bone++) if (!move.bones[bone].empty()) bones |= 1u << bone;
        for (u32 word : {move.looks, move.category, bones, move.frames}) put_word(file, word);
        for (const std::vector<u32>& bone : move.bones) for (u32 word : bone) put_word(file, word);
    }
    return file;
}

// takes the words of a file one after the other; past its end `ended` is set and they are 0
struct Words {
    const std::vector<u8>& file;
    size_t at = 0;
    bool ended = false;
    u32 next() {
        if (file.size() - at < 4) {
            ended = true;
            return 0;
        }
        u32 word = 0;
        for (int shift = 0; shift < 32; shift += 8) word |= (u32)file[at++] << shift;
        return word;
    }
};

bool read_file(const std::vector<u8>& file, CountingMoves& out, std::string& err) {
    out.clear();
    Words words{file};
    const u32 ALL_BONES = (1u << SKELETON_BONES) - 1;
    err = "damaged";
    if (file.size() > BUDDY_RULES_MAX || words.next() != MAGIC) return false;
    const u32 count = words.next();
    if (!count || count > MOST_MOVES) return false;
    u32 frames = 0;
    for (u32 i = 0; i < count; i++) {
        CountingMove move;
        move.looks = words.next();
        move.category = words.next();
        const u32 bones = words.next();
        move.frames = words.next();
        if (!category_ok(move.category) || !bones || bones & ~ALL_BONES) return false;
        if (move.frames < 2 || move.frames > (u32)BUDDY_RULES_FRAMES) return false;
        frames += move.frames;
        if (frames > (u32)BUDDY_RULES_FRAMES) return false;
        for (int bone = 0; bone < SKELETON_BONES; bone++) {
            if (!(bones >> bone & 1)) continue;
            for (u32 k = 0; k < move.frames * WORDS_A_FRAME; k++) move.bones[bone].push_back(words.next());
        }
        if (words.ended) return false;
        out.push_back(std::move(move));
    }
    if (words.at != file.size()) return false;
    err.clear();
    return true;
}

// ---------------------------------------------------------------- into the battle

const u32 KINDS = ra(0x80119B00u);              // -> each kind of unit in the battle (namespace unit_type)
const u32 KIND_COUNT = ra(0x80119AF4u);
const u32 OUR_PLACE = figures::ANIMATION_PLACES - 1;   // of our animation among the battle's, the last. The game fills them from the first on
const u32 COPIES_BYTES = 0x2000;                // of BUDDY_RULES_STATE, at its end: the copies of the records
const u32 COPIES = BUDDY_RULES_STATE + BUDDY_RULES_STATE_BYTES - COPIES_BYTES;
const u32 FRAME_BYTES = 4 * WORDS_A_FRAME;       // of a bone, in BUDDY_RULES_STATE
static_assert(SKELETON_BONES * BUDDY_RULES_FRAMES * FRAME_BYTES <= BUDDY_RULES_STATE_BYTES - COPIES_BYTES, "a battle's frames fit before the copies");
u32 frame_at(u32 bone, u32 frame) { return BUDDY_RULES_STATE + (bone * (u32)BUDDY_RULES_FRAMES + frame) * FRAME_BYTES; }

// frames of ours in the battle: a move of the pack, and the game's clip its other bones are taken from
struct Strip {
    const CountingMove* move;
    u32 source;                                 // the game's animation
    u32 source_first, source_last;              // frames of it
    u32 first;                                  // ours
};

// a kind of unit whose clips of a category change
struct Change {
    u32 kind;
    u32 category;
    std::vector<int> strips;                    // for each clip of its chain; NO_ROOM: it stays the game's
};
const int NO_ROOM = -1;

class BattleMoves {
public:
    explicit BattleMoves(const CountingMoves& moves) : moves_(moves) {}

    void lay_out() {
        const u32 kinds = mem_read32(KIND_COUNT);
        for (u32 i = 0; i < kinds; i++) if (const u32 kind = mem_read32(KINDS + 4 * i)) plan_kind(kind);
        if (changes_.empty()) return;
        write_animation();
        for (size_t i = 0; i < changes_.size(); i++) {
            const bool same_kind = i && changes_[i - 1].kind == changes_[i].kind;
            if (!same_kind && !copy_record(changes_[i].kind)) break;
            change_chain(changes_[i]);
        }
        plog("buddies: %d moves that count in the rules, %u frames, in %u kinds of Buddy\n", (int)strips_.size(), frames_, copied_);
        if (left_out_) plog("buddies: no room for %d more, which stay the game's\n", left_out_);
    }

private:
    void plan_kind(u32 kind) {
        const int look = hd_buddy_look_of(unit_type::number(kind));
        const u32 record = unit_type::moves(kind);
        if (look < 0 || !record) return;
        for (u32 category = 0; category < moveset::CATEGORIES; category++) {
            std::vector<const CountingMove*> fit;
            for (const CountingMove& move : moves_)
                if (move.category == category && move.looks >> look & 1) fit.push_back(&move);
            if (!fit.empty()) plan_chain(kind, category, moveset::chain(record, category), fit);
        }
    }

    // The game takes a clip of a chain by its place there, so the chain keeps its length: the pack's animations go round in
    // it. What they do not move is the chain's first clip's in all of them, or each clip would need frames of its own
    void plan_chain(u32 kind, u32 category, u32 first_clip, const std::vector<const CountingMove*>& fit) {
        Change change{kind, category, {}};
        for (u32 clip_at = first_clip; clip_at; clip_at = clip::next(clip_at))
            change.strips.push_back(strip_for(*fit[change.strips.size() % fit.size()], first_clip));
        if (!change.strips.empty()) changes_.push_back(std::move(change));
    }

    int strip_for(const CountingMove& move, u32 clip_at) {
        const u32 source = figures::animation_at(clip::poses(clip_at));
        if (animations::numbered(source).bones() != SKELETON_BONES) return NO_ROOM; // no Buddy's skeleton
        const u32 first = (u32)clip::first(clip_at), last = (u32)clip::last(clip_at);
        for (size_t i = 0; i < strips_.size(); i++) {
            const Strip& strip = strips_[i];
            if (strip.move == &move && strip.source == source && strip.source_first == first && strip.source_last == last) return (int)i;
        }
        if (frames_ + move.frames > (u32)BUDDY_RULES_FRAMES) {
            left_out_++;
            return NO_ROOM;
        }
        strips_.push_back({&move, source, first, last, frames_});
        frames_ += move.frames;
        return (int)strips_.size() - 1;
    }

    void write_animation() {
        for (const Strip& strip : strips_)
            for (int bone = 0; bone < SKELETON_BONES; bone++)
                for (u32 frame = 0; frame < strip.move->frames; frame++) write_frame(strip, bone, frame);
        figures::put_animation(OUR_PLACE, BUDDY_RULES_ANIMATION);
    }

    void write_frame(const Strip& strip, int bone, u32 frame) {
        const u32 to = frame_at((u32)bone, strip.first + frame);
        const std::vector<u32>& ours = strip.move->bones[bone];
        // what the pack does not move goes through the game's clip in the same time
        const u32 source_frame = strip.source_first + frame * (strip.source_last - strip.source_first) / (strip.move->frames - 1);
        u32 theirs[WORDS_A_FRAME];
        pack_pose(animations::numbered(strip.source).pose((u32)bone, source_frame), theirs);
        for (u32 word = 0; word < WORDS_A_FRAME; word++)
            mem_write32(to + 4 * word, ours.empty() ? theirs[word] : ours[frame * WORDS_A_FRAME + word]);
    }

    // memory for a copy, 0: no more of it
    u32 take(u32 bytes) {
        if (copies_used_ + bytes > COPIES_BYTES) return 0;
        const u32 at = COPIES + copies_used_;
        copies_used_ += bytes;
        return at;
    }

    static void copy(u32 to, u32 from, u32 bytes) {
        for (u32 i = 0; i < bytes; i += 4) mem_write32(to + i, mem_read32(from + i));
    }

    bool copy_record(u32 kind) {
        const u32 record = take(moveset::SIZE);
        if (!record) return false;
        copy(record, unit_type::moves(kind), moveset::SIZE);
        unit_type::moves.set(kind, record);
        copied_++;
        return true;
    }

    // the chain again, clip by clip, in our copy of the kind's record
    void change_chain(const Change& change) {
        const u32 record = unit_type::moves(change.kind);
        const u32 clips = take((u32)change.strips.size() * clip::SIZE);
        if (!clips) return;
        u32 from = moveset::chain(record, change.category);
        for (size_t i = 0; i < change.strips.size(); i++) {
            const u32 to = clips + (u32)i * clip::SIZE;
            const bool is_last = i + 1 == change.strips.size();
            copy(to, from, clip::SIZE);
            from = clip::next(from);
            clip::next.set(to, is_last ? 0 : to + clip::SIZE);
            if (change.strips[i] == NO_ROOM) continue;
            const Strip& strip = strips_[(size_t)change.strips[i]];
            clip::first.set(to, (s16)strip.first);
            clip::last.set(to, (s16)(strip.first + strip.move->frames - 1));
            clip::poses.set(to, OUR_PLACE);
        }
        moveset::chain.set(record, change.category, clips);
        moveset::chain_end.set(record, change.category, clips + (u32)(change.strips.size() - 1) * clip::SIZE);
    }

    const CountingMoves& moves_;
    std::vector<Strip> strips_;
    std::vector<Change> changes_;
    u32 frames_ = 0;
    u32 copies_used_ = 0;
    u32 copied_ = 0;                            // kinds
    int left_out_ = 0;
};

} // namespace

maths::BoneRest buddy_rules_pose(u32 bone, u32 frame) {
    const u32 at = frame_at(bone, std::min(frame, (u32)BUDDY_RULES_FRAMES - 1));
    return figures::pose_of_file(mem_read32(at), mem_read32(at + 4));
}

bool buddy_rules_move(int move) { return category_of(move) >= 0; }

int buddy_rules_frames(const BuddyAnimation& animation) {
    return std::max(2, (int)std::lround(animation.length));
}

void buddy_rules_own(const BuddyPack& pack) {
    s_own.clear();
    s_own_file.clear();
    for (const BuddyAnimation& animation : pack.animations) if (animation.counts) s_own.push_back(frames_of(animation));
    if (s_own.empty()) return;
    s_own_file = write_file(s_own);
    plog("buddies: %zu of the pack's animations count in the rules\n", s_own.size());
}

const std::vector<u8>& buddy_rules_file() { return s_own_file; }

bool buddy_rules_ok(const std::vector<u8>& file, std::string& err) {
    CountingMoves moves;
    return read_file(file, moves, err);
}

void buddy_rules_session(const std::vector<u8>* file) {
    s_session.clear();
    s_in_session = file != nullptr;
    std::string err;
    if (file && !file->empty() && !read_file(*file, s_session, err)) s_session.clear();
}

// ENG 800A4568, a battle has been laid out: its kinds of unit, their moves and their animations are known
void buddy_rules_battle() {
    // what an earlier battle left, so that every machine of a session has the same bytes there
    for (u32 i = 0; i < BUDDY_RULES_STATE_BYTES; i += 4) mem_write32(BUDDY_RULES_STATE + i, 0);
    const CountingMoves& moves = s_in_session ? s_session : s_own;
    if (moves.empty()) return;
    if (figures::animation_at(OUR_PLACE) != animations::NONE) {
        plog("buddies: this battle has too many animations: its moves stay the game's\n");
        return;
    }
    BattleMoves(moves).lay_out();
}
