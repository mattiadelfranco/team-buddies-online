// scene_check_packets.cpp - test harness: the port's faces beside the packets of the game's (scene_check_packets.h)
#include "scene_check_packets.h"
#include <cmath>

namespace {

// ---------------------------------------------------------------- a packet, as the console's graphics unit takes it
constexpr u32 POLYGON = 0x20000000, POLYGON_KIND = 0xE0000000;
constexpr u32 IS_SHADED = 0x10000000, HAS_FOURTH = 0x08000000, HAS_PICTURE = 0x04000000;
constexpr u32 IS_SEE_THROUGH = 0x02000000;       // a glow or a shade beside the thing: not of its model
constexpr u32 CHOOSES_PAGE = 0xE1000000, COMMAND = 0xFF000000;
constexpr u16 PAGE_NUMBER = 0x1FF;               // without how the colours are to be mixed

struct PacketFace {
    u32 corner_count = 0;                        // 0: the packet is of something else
    bool has_picture = false;
    s16 across[4] = {}, down[4] = {};
    u8 picture_x[4] = {}, picture_y[4] = {};
    u16 palette = 0, page = 0;
};

u32 end_of_packet(u32 packet) { return packet + 4 + (mem_read32(packet) >> 24) * 4; }

// The game marks in the bit below the sign, which the graphics unit does not look at, that a dot is beyond the picture
s16 dot_without_mark(u16 dot) {
    constexpr u32 SIGN = 0x8000, MARK = 0x4000;
    return (s16)((dot & ~MARK) | (dot & SIGN ? MARK : 0));
}

PacketFace face_in(u32 packet) {
    PacketFace face;
    u32 at = packet + 4;
    if ((mem_read32(at) & COMMAND) == CHOOSES_PAGE) at += 4;
    const u32 command = mem_read32(at);
    if ((command & POLYGON_KIND) != POLYGON || command & IS_SEE_THROUGH) return face;
    face.corner_count = command & HAS_FOURTH ? 4 : 3;
    face.has_picture = command & HAS_PICTURE;
    at += 4;
    for (u32 which = 0; which < face.corner_count; which++) {
        if (which && command & IS_SHADED) at += 4;      // each corner has a colour before it, the first one the command's own
        face.across[which] = dot_without_mark(mem_read16(at));
        face.down[which] = dot_without_mark(mem_read16(at + 2));
        at += 4;
        if (!face.has_picture) continue;
        face.picture_x[which] = mem_read8(at);
        face.picture_y[which] = mem_read8(at + 1);
        if (which == 0) face.palette = mem_read16(at + 2);
        if (which == 1) face.page = mem_read16(at + 2) & PAGE_NUMBER;
        at += 4;
    }
    return face;
}

// ---------------------------------------------------------------- the same face of the port's
bool has_same_picture(const scene::MeshFace& face, const scene::Look& look, const PacketFace& drawn) {
    if (face.corner_count != drawn.corner_count || face.has_picture != drawn.has_picture) return false;
    if (!face.has_picture) return true;
    if (look.picture_palette != drawn.palette || look.picture_page != drawn.page) return false;
    for (u32 which = 0; which < face.corner_count; which++) {
        if ((u8)(face.picture[which].x + look.picture_x) != drawn.picture_x[which]) return false;
        if ((u8)(face.picture[which].y + look.picture_y) != drawn.picture_y[which]) return false;
    }
    return true;
}

// How far, in dots, the corner furthest from the game's is; what the rounding of the game's own numbers explains is taken off
double apart(const scene::MeshFace& face, const scene::PlacedMesh& mesh, const SceneCamera& camera, const PacketFace& drawn) {
    constexpr double ROUNDED_DOT = 2;            // dots: cut to a whole one across and down, after a matrix of 12 bits
    constexpr double ROUNDED_PLACE = 3;          // units: its place is rounded more than once on the way
    double furthest = 0;
    for (u32 which = 0; which < face.corner_count; which++) {
        const shots::Vector& corner = mesh.mesh.corners[face.corners[which]].at;
        const double own[4] = {(double)corner.x, (double)corner.y, (double)corner.z, 1};
        double world[4] = {0, 0, 0, 1}, seen[3] = {};
        for (u32 row = 0; row < 3; row++)
            for (u32 column = 0; column < 4; column++) world[row] += mesh.place.m[row][column] * own[column];
        for (u32 row = 0; row < 3; row++)
            for (u32 column = 0; column < 4; column++) seen[row] += camera.m[row][column] * world[column];
        constexpr double ONE = 4096;
        const double ahead = seen[2] * ONE;
        if (ahead < camera.reach / 2) continue;  // the console's geometry unit divides by no less
        const double distance = std::hypot(seen[0] / seen[2] - drawn.across[which], seen[1] / seen[2] - drawn.down[which]);
        furthest = std::max(furthest, distance - ROUNDED_DOT - ROUNDED_PLACE * camera.reach * camera.wide / ahead);
    }
    return furthest;
}

struct Nearest { const scene::MeshFace* face = nullptr; double apart = 1e9; };
Nearest nearest_face(const std::vector<scene::PlacedMesh>& meshes, const SceneCamera& camera, const PacketFace& drawn) {
    Nearest nearest;
    for (const scene::PlacedMesh& mesh : meshes) {
        for (const scene::MeshFace& face : mesh.mesh.faces) {
            if (!has_same_picture(face, mesh.look, drawn)) continue;
            const double distance = apart(face, mesh, camera, drawn);
            if (distance < nearest.apart) nearest = {&face, distance};
        }
    }
    return nearest;
}

} // namespace

FacesCompared compare_packets(u32 first_packet, u32 end_of_packets, const std::vector<scene::PlacedMesh>& meshes, const SceneCamera& camera) {
    FacesCompared compared;
    for (u32 packet = first_packet; packet < end_of_packets; packet = end_of_packet(packet)) {
        const PacketFace drawn = face_in(packet);
        if (!drawn.corner_count) continue;
        const Nearest nearest = nearest_face(meshes, camera, drawn);
        if (nearest.face && nearest.apart <= 0) {
            compared.alike++;
            continue;
        }
        char text[160];
        snprintf(text, sizeof text, "%u corners, dot %d %d, picture %u %u in page %X with palette %X; %s %.2f dots away", drawn.corner_count, drawn.across[0],
                 drawn.down[0], drawn.picture_x[0], drawn.picture_y[0], drawn.page, drawn.palette, nearest.face ? "the nearest is" : "none has that picture,",
                 nearest.face ? nearest.apart : 0.0);
        compared.missing.push_back(text);
    }
    return compared;
}
