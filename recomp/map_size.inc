    // --- the loader (ENG 800A7FBC) and what it calls: the map's edges, the objects' places, the half-tile map
    {"ENG", 0x800A8080u, "0x8u", "(MAP_BW)"},   // the playable area's far block: 800AB26C(0, 0, W/8, H/8)
    {"ENG", 0x800A8088u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x800A822Cu, "- 16384u", "+ (0u-MAP_HX)"},   // an object's x = 64 * file - half the map
    {"ENG", 0x800A8258u, "+ 16384u", "+ (MAP_HZ)"},   // z = half the map - 64 * file
    {"ENG", 0x800A8354u, "- 16384u", "+ (0u-MAP_HX)"},   // a placed vehicle or turret
    {"ENG", 0x800A836Cu, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800A89E8u, "<< 7", "* (MAP_W*2u)"},   // water and lava: the half-tile map's rows
    {"ENG", 0x800A8A10u, "<< 6", "* (MAP_W)"},   // a row of corners (the addu after makes it W + 1)
    {"ENG", 0x800A8A4Cu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A8A8Cu, "< 128)", "< (s32)(MAP_H*2u))"},
    {"ENG", 0x800A8A94u, "<< 7", "* (MAP_W*2u)"},
    {"ENG", 0x800A8A9Cu, "< 128)", "< (s32)(MAP_W*2u))"},
    {"ENG", 0x800A8B00u, "+ 16384u", "+ (MAP_W*MAP_H*4u)"},   // the .PTH's eight lists follow its cells
    // --- the corners' light (800A8BE0)
    {"ENG", 0x800A8C68u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A8C9Cu, "<< 10", "* (MAP_TROW)"},
    {"ENG", 0x800A8CB4u, "< 64)", "< (s32)(MAP_W))"},
    {"ENG", 0x800A8CBCu, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800A8D50u, "+ 1024u", "+ (MAP_TROW)"},
    {"ENG", 0x800A8E50u, "< 65)", "< (s32)(MAP_H+1u))"},
    {"ENG", 0x800A8E64u, "< 65)", "< (s32)(MAP_W+1u))"},
    // --- the blocks' view test (800A75EC): where the first block is
    {"ENG", 0x800A7680u, "0xFFFFC000u", "(0u-MAP_HZ)"},
    {"ENG", 0x800A76ACu, "0xFFFFC000u", "(0u-MAP_HX)"},
    // --- a tile's corners marked (800A79F4), a pad's tiles (800A7AB0)
    {"ENG", 0x800A7A00u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800A7A0Cu, "+ 16895u", "+ (MAP_HX+511u)"},
    {"ENG", 0x800A7A14u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800A7A20u, "+ 16895u", "+ (MAP_HZ+511u)"},
    {"ENG", 0x800A7A30u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A7A5Cu, "+ 522u", "+ (MAP_VROW+2u)"},
    {"ENG", 0x800A7A8Cu, "+ 522u", "+ (MAP_VROW+2u)"},
    {"ENG", 0x800A7AA4u, "+ 522u", "+ (MAP_VROW+2u)"},
    {"ENG", 0x800A7A68u, "+ 530u", "+ (MAP_VROW+10u)"},
    {"ENG", 0x800A7A98u, "+ 530u", "+ (MAP_VROW+10u)"},
    {"ENG", 0x800A7AACu, "+ 530u", "+ (MAP_VROW+10u)"},
    {"ENG", 0x800A7AB8u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800A7AC4u, "+ 16895u", "+ (MAP_HX+511u)"},
    {"ENG", 0x800A7AD0u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800A7ADCu, "+ 16895u", "+ (MAP_HZ+511u)"},
    // --- lava bubbles (800A9034): a block's place
    {"ENG", 0x800A9130u, "- 16384u", "+ (0u-MAP_HX)"},
    {"ENG", 0x800A913Cu, "- 16384u", "+ (0u-MAP_HZ)"},
    // --- the tiles' flags from the corners (800A955C, 800A96A0)
    {"ENG", 0x800A9568u, "0x40u", "(MAP_H)"},
    {"ENG", 0x800A9570u, "0x40u", "(MAP_H)"},
    {"ENG", 0x800A9598u, "0x40u", "(MAP_W)"},
    {"ENG", 0x800A959Cu, "+ 1024u", "+ (MAP_TROW)"},
    {"ENG", 0x800A95A8u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A95B0u, "+ 64u", "+ (MAP_W)"},
    {"ENG", 0x800A95E8u, "+ 532u", "+ (MAP_VROW+12u)"},
    {"ENG", 0x800A9614u, "+ 524u", "+ (MAP_VROW+4u)"},
    {"ENG", 0x800A96A0u, "0x40u", "(MAP_H)"},
    {"ENG", 0x800A96B8u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800A96CCu, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800A96C8u, "0x40u", "(MAP_W)"},
    {"ENG", 0x800A96D0u, "+ 1024u", "+ (MAP_TROW)"},
    // --- a tile under a point (800A9794, 800A9858)
    {"ENG", 0x800A97A0u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800A97ACu, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800A97C8u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A9858u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800A985Cu, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800A988Cu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800A98C4u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800A98D0u, "+ 528u", "+ (MAP_VROW+8u)"},
    // --- the corners' normals (800A99B4)
    {"ENG", 0x800A9A48u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800A9A50u, "+ 1024u", "+ (MAP_TROW)"},
    {"ENG", 0x800A9A6Cu, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800A9A70u, "+ 528u", "+ (MAP_VROW+8u)"},
    {"ENG", 0x800A9E18u, "<< 10", "* (MAP_TROW)"},
    {"ENG", 0x800A9E30u, "< 64)", "< (s32)(MAP_W))"},
    {"ENG", 0x800A9E38u, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800A9ECCu, "+ 1024u", "+ (MAP_TROW)"},
    {"ENG", 0x800AA024u, "0x41u", "(MAP_W+1u)"},
    {"ENG", 0x800AA040u, "0x41u", "(MAP_H+1u)"},
    {"ENG", 0x800AA0C0u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AA114u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800AA118u, "+ 528u", "+ (MAP_VROW+8u)"},
    // --- each block's lowest and highest corner (800AA4B0)
    {"ENG", 0x800AA4BCu, "0x8u", "(MAP_BH)"},
    {"ENG", 0x800AA4F8u, "0x8u", "(MAP_BW)"},
    {"ENG", 0x800AA4FCu, "+ 4160u", "+ (MAP_VROW*8u)"},
    {"ENG", 0x800AA524u, "+ 520u", "+ (MAP_VROW)"},
    // --- the ground drawn block by block (800AAE94)
    {"ENG", 0x800AAFE8u, "0xFFFFC000u", "(0u-MAP_HZ)"},
    {"ENG", 0x800AB038u, "0xFFFFC000u", "(0u-MAP_HX)"},
    {"ENG", 0x800AB044u, "+ 4160u", "+ (MAP_VROW*8u)"},
    {"ENG", 0x800AB054u, "+ 8192u", "+ (MAP_TROW*8u)"},
    {"ENG", 0x800AB0A4u, "0x41u", "(MAP_W+1u)"},
    {"ENG", 0x800AB0ECu, "0x41u", "(MAP_W+1u)"},
    {"ENG", 0x800AB170u, "+ 4160u", "+ (MAP_VROW*8u)"},
    // --- the playable area's edges (800AB26C)
    {"ENG", 0x800AB27Cu, "- 16384u", "+ (0u-MAP_HX)"},
    {"ENG", 0x800AB290u, "- 16384u", "+ (0u-MAP_HX)"},
    {"ENG", 0x800AB2A4u, "- 16384u", "+ (0u-MAP_HZ)"},
    {"ENG", 0x800AB2B8u, "- 16384u", "+ (0u-MAP_HZ)"},
    {"ENG", 0x800AB2BCu, "- 16128u", "+ (0u-MAP_HX+256u)"},
    {"ENG", 0x800AB2C4u, "- 16128u", "+ (0u-MAP_HZ+256u)"},
    {"ENG", 0x800AB2CCu, "- 16640u", "+ (0u-MAP_HX-256u)"},
    {"ENG", 0x800AB2D4u, "- 16640u", "+ (0u-MAP_HZ-256u)"},
    // --- the height under a point (800AB6B0, 800ACABC)
    {"ENG", 0x800AB6B8u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800AB6C0u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800AB6F8u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AB73Cu, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800AB740u, "+ 528u", "+ (MAP_VROW+8u)"},
    {"ENG", 0x800ACADCu, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800ACAE4u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800ACB1Cu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800ACB7Cu, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800ACBD8u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800ACC24u, "+ 528u", "+ (MAP_VROW+8u)"},
    // --- is a point on the map (800ABCBC), a point held on it (800ABE48)
    {"ENG", 0x800ABCC4u, "+ 16383u", "+ (MAP_HX-1u)"},
    {"ENG", 0x800ABCCCu, "0x7FFFu", "(MAP_HX*2u-1u)"},
    {"ENG", 0x800ABCE0u, "< -16383)", "< (s32)(0u-MAP_HZ+1u))"},
    {"ENG", 0x800ABCE8u, "< 16384)", "< (s32)(MAP_HZ))"},
    {"ENG", 0x800ABE50u, "< -16128)", "< (s32)(0u-MAP_HX+256u))"},
    {"ENG", 0x800ABE58u, "0xFFFFC100u", "(0u-MAP_HX+256u)"},
    {"ENG", 0x800ABE5Cu, "< 16129)", "< (s32)(MAP_HX-255u))"},
    {"ENG", 0x800ABE64u, "0x3F00u", "(MAP_HX-256u)"},
    {"ENG", 0x800ABE74u, "< -16128)", "< (s32)(0u-MAP_HZ+256u))"},
    {"ENG", 0x800ABE7Cu, "< 16129)", "< (s32)(MAP_HZ-255u))"},
    {"ENG", 0x800ABE80u, "0xFFFFC100u", "(0u-MAP_HZ+256u)"},
    {"ENG", 0x800ABE90u, "0x3F00u", "(MAP_HZ-256u)"},
    // --- craters (800ABEA0, 800AC1F0)
    {"ENG", 0x800ABEACu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800ABF14u, "< 64)", "< (s32)(MAP_W))"},
    {"ENG", 0x800ABF20u, "0x3Fu", "(MAP_W-1u)"},
    {"ENG", 0x800ABF24u, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800ABF30u, "0x3Fu", "(MAP_H-1u)"},
    {"ENG", 0x800ABF44u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC008u, "+ 64u", "+ (MAP_W)"},
    {"ENG", 0x800AC020u, "< 64)", "< (s32)(MAP_W))"},
    {"ENG", 0x800AC02Cu, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800AC060u, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800AC108u, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800AC13Cu, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800AC034u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC068u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC0A0u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC0D8u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC110u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC144u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC17Cu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC1B4u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC0B8u, "- 1024u", "+ (0u-MAP_TROW)"},
    {"ENG", 0x800AC194u, "- 1024u", "+ (0u-MAP_TROW)"},
    {"ENG", 0x800AC0F0u, "- 1040u", "+ (0u-MAP_TROW-16u)"},
    {"ENG", 0x800AC1CCu, "- 1040u", "+ (0u-MAP_TROW-16u)"},
    {"ENG", 0x800AC26Cu, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800AC270u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800AC300u, "< 65)", "< (s32)(MAP_W+1u))"},
    {"ENG", 0x800AC308u, "0x40u", "(MAP_W)"},
    {"ENG", 0x800AC324u, "< 65)", "< (s32)(MAP_H+1u))"},
    {"ENG", 0x800AC32Cu, "0x40u", "(MAP_H)"},
    {"ENG", 0x800AC380u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC3F8u, "<< 6", "* (MAP_W)"},
    {"ENG", 0x800AC5D0u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800AC5F8u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800AC664u, "< 64)", "< (s32)(MAP_W))"},
    {"ENG", 0x800AC670u, "0x3Fu", "(MAP_W-1u)"},
    {"ENG", 0x800AC67Cu, "< 64)", "< (s32)(MAP_H))"},
    {"ENG", 0x800AC688u, "0x3Fu", "(MAP_H-1u)"},
    // --- the ground's kind under a point (800AC6C4)
    {"ENG", 0x800AC6CCu, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x800AC6D8u, "+ 16639u", "+ (MAP_HX+255u)"},
    {"ENG", 0x800AC6E4u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x800AC6F0u, "+ 16639u", "+ (MAP_HZ+255u)"},
    {"ENG", 0x800AC6F8u, "0x80u", "(MAP_W*2u)"},
    {"ENG", 0x800AC708u, "< 128)", "< (s32)(MAP_H*2u))"},
    {"ENG", 0x800AC714u, "<< 7", "* (MAP_W*2u)"},
    // --- one block drawn (800B1F84)
    {"ENG", 0x800B200Cu, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800B2050u, "+ 520u", "+ (MAP_VROW)"},
    {"ENG", 0x800B2070u, "+ 1024u", "+ (MAP_TROW)"},
    {"ENG", 0x800B208Cu, "+ 2048u", "+ (MAP_TROW*2u)"},
    // --- is the block under a point in view (8008E7E8), the objects' sectors (8006C3B8...): the point's block
    {"ENG", 0x8008E7F0u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8008E7FCu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8008E808u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8008E814u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    // --- map size: p-eng-bounds begin
    // ENG 800721EC, script command with a rectangle in half-tiles (x0, z0, x1, z1 as words), turned to world in place:
    // z is mirrored with 127 - hz (v1 keeps the 127 for both z), then half-tile * 256 - half the map
    {"ENG", 0x80072208u, "0x7Fu", "(MAP_H * 2u - 1u)"},
    {"ENG", 0x80072218u, "16384u", "MAP_HX"},   // x0
    {"ENG", 0x80072234u, "16384u", "MAP_HZ"},   // z0
    {"ENG", 0x80072244u, "16384u", "MAP_HX"},   // x1
    {"ENG", 0x80072254u, "16384u", "MAP_HZ"},   // z1
    // ENG 8005D96C, the half-tiles of an object's place and of the point `dist` ahead of it, for the zone lookup
    // 80082C28: (world + half the map) >> 8, with + 255 for a negative sum. Zones are not mirrored in z.
    {"ENG", 0x8005D984u, "16384u", "MAP_HX"},             // x
    {"ENG", 0x8005D9A0u, "16639u", "(MAP_HX + 255u)"},
    {"ENG", 0x8005D9ACu, "16384u", "MAP_HZ"},             // z
    {"ENG", 0x8005D9B8u, "16639u", "(MAP_HZ + 255u)"},
    {"ENG", 0x8005D9D4u, "16384u", "MAP_HX"},             // x ahead (x + sin * dist)
    {"ENG", 0x8005D9E4u, "16639u", "(MAP_HX + 255u)"},
    {"ENG", 0x8005D9FCu, "16384u", "MAP_HZ"},             // z ahead (z + cos * dist)
    {"ENG", 0x8005DA0Cu, "16639u", "(MAP_HZ + 255u)"},
    // ENG 800782C4, is the object standing in a zone (80082B88): the same conversion
    {"ENG", 0x8007835Cu, "16384u", "MAP_HX"},             // x
    {"ENG", 0x80078368u, "16639u", "(MAP_HX + 255u)"},
    {"ENG", 0x80078374u, "16384u", "MAP_HZ"},             // z
    {"ENG", 0x80078380u, "16639u", "(MAP_HZ + 255u)"},
    // ENG 80068A24, a free spot beside an object, three directions: the spot counts only inside the map,
    // abs(x) <= half the map and abs(z) <= half the map (x is tested first in each pair, z second)
    {"ENG", 0x80068E84u, "16385", "(s32)(MAP_HX + 1u)"},
    {"ENG", 0x80068EB0u, "16385", "(s32)(MAP_HZ + 1u)"},
    {"ENG", 0x80068F38u, "16385", "(s32)(MAP_HX + 1u)"},
    {"ENG", 0x80068F60u, "16385", "(s32)(MAP_HZ + 1u)"},
    {"ENG", 0x80068FE4u, "16385", "(s32)(MAP_HX + 1u)"},
    {"ENG", 0x8006900Cu, "16385", "(s32)(MAP_HZ + 1u)"},
    // ENG 8008AFC8, a blip of the radar (called by 8008B7E0 for every unit): the unit's place less the player's is cut
    // to 16 bits; on a bigger map two points can be more than 32767 apart, and the wrapped difference could put a far
    // unit on the radar
    {"ENG", 0x8008B044u, "c->r[6] - c->r[2]", "map_d16(c->r[6] - c->r[2])"},   // x
    {"ENG", 0x8008B060u, "c->r[4] - c->r[2]", "map_d16(c->r[4] - c->r[2])"},   // z
    // --- map size: p-eng-bounds end
    // ENG 80071AEC, 80071EFC, 800720B8, script commands with a point in half-tiles: x = hx * 256 - half the map,
    // z = half the map - hz * 256
    {"ENG", 0x80071B44u, "16384u", "MAP_HX"},
    {"ENG", 0x80071B54u, "0x4000u", "MAP_HZ"},
    {"ENG", 0x80071F2Cu, "16384u", "MAP_HX"},
    {"ENG", 0x80071F40u, "0x4000u", "MAP_HZ"},
    {"ENG", 0x800720F8u, "16384u", "MAP_HX"},
    {"ENG", 0x80072104u, "0x4000u", "MAP_HZ"},
    // ENG 80082D08, a zone's half-tiles (not mirrored) marked with 800A79F4: x * 256 - half the map, and for z
    // (z << 24) + 0xC0000000, which an sra 16 turns into z * 256 - 16384
    {"ENG", 0x80082D70u, "16384u", "MAP_HX"},
    {"ENG", 0x80082D7Cu, "0xC0000000u", "((0u - MAP_HZ) << 16)"},
    // ENG 80082FB8, the middle of the side a zone faces; 800830C4, a zone's centre
    {"ENG", 0x80082FE0u, "16128u", "(MAP_HX - 256u)"},   // x1 * 256 + 256
    {"ENG", 0x80083000u, "16256u", "(MAP_HZ - 128u)"},   // (z0 + z1) * 128 + 128
    {"ENG", 0x8008301Cu, "16384u", "MAP_HX"},            // x0 * 256
    {"ENG", 0x8008303Cu, "16256u", "(MAP_HZ - 128u)"},   // (z0 + z1) * 128 + 128
    {"ENG", 0x8008305Cu, "16256u", "(MAP_HX - 128u)"},   // (x0 + x1) * 128 + 128
    {"ENG", 0x80083074u, "16128u", "(MAP_HZ - 256u)"},   // z1 * 256 + 256
    {"ENG", 0x8008308Cu, "16256u", "(MAP_HX - 128u)"},   // (x0 + x1) * 128 + 128
    {"ENG", 0x800830A0u, "16384u", "MAP_HZ"},            // z0 * 256
    {"ENG", 0x800830D8u, "16256u", "(MAP_HX - 128u)"},   // centre x
    {"ENG", 0x800830F4u, "16256u", "(MAP_HZ - 128u)"},   // centre z
    // --- map size: p-game begin
    // Crate zone cells (PLD s3, s13): a u16 index = hz*2W + hx; world = (h - W or H)*256 + 128.
    {"GAME", 0x800E4ACCu, "& 0x7Fu", "% (MAP_W * 2u)"},   // special crate: hx = index % 2W
    {"GAME", 0x800E4AD0u, "64u", "MAP_W"},   // x = (hx - W)*256 + 128
    {"GAME", 0x800E4AE0u, ">> 7", "/ (MAP_W * 2u)"},   // hz = index / 2W
    {"GAME", 0x800E4AE4u, "64u", "MAP_H"},   // z = (hz - H)*256 + 128
    {"GAME", 0x800E9DA0u, "& 0x7Fu", "% (MAP_W * 2u)"},   // zone centre: hx = index % 2W
    {"GAME", 0x800E9DA4u, "64u", "MAP_W"},   // x = (hx - W)*256 + 128
    {"GAME", 0x800E9DD4u, ">> 7", "/ (MAP_W * 2u)"},   // hz = index / 2W
    {"GAME", 0x800E9DD8u, "64u", "MAP_H"},   // z = (hz - H)*256 + 128
    {"GAME", 0x800E9F50u, "& 0x7Fu", "% (MAP_W * 2u)"},   // crate dropped in a zone: hx = index % 2W
    {"GAME", 0x800E9F54u, "64u", "MAP_W"},   // x = (hx - W)*256 + 128
    {"GAME", 0x800E9F64u, ">> 7", "/ (MAP_W * 2u)"},   // hz = index / 2W
    {"GAME", 0x800E9F68u, "64u", "MAP_H"},   // z = (hz - H)*256 + 128
    // World -> half-tile: (x + W*256) / 256, with the +255 of a negative sum.
    {"GAME", 0x800E6A18u, "16384u", "MAP_HX"},   // crate lands: hx
    {"GAME", 0x800E6A24u, "16639u", "(MAP_HX + 255u)"},
    {"GAME", 0x800E6A30u, "16384u", "MAP_HZ"},   // hz
    {"GAME", 0x800E6A3Cu, "16639u", "(MAP_HZ + 255u)"},
    {"GAME", 0x800EC82Cu, "16384u", "MAP_HX"},   // sensor zones of a position: hx
    {"GAME", 0x800EC838u, "16639u", "(MAP_HX + 255u)"},
    {"GAME", 0x800EC844u, "16384u", "MAP_HZ"},   // hz
    {"GAME", 0x800EC850u, "16639u", "(MAP_HZ + 255u)"},
    // Mission script: half-tiles from the corner, z mirrored (two mirrors: H*256 - 256*hz and 256*(2H-1 - hz) - H*256).
    {"GAME", 0x800ED270u, "0x7Fu", "(MAP_H * 2u - 1u)"},   // sensor zone: z0 = 2H-1 - h - z
    {"GAME", 0x800ED360u, "16384u", "MAP_HX"},   // zones centre x
    {"GAME", 0x800ED368u, "16384u", "MAP_HZ"},   // zones centre z
    {"GAME", 0x800EDFBCu, "16384u", "MAP_HX"},   // unit brought in: x
    {"GAME", 0x800EDFCCu, "0x4000u", "MAP_HZ"},   // z = H*256 - 256*hz
    {"GAME", 0x800EE070u, "16384u", "MAP_HX"},   // marker: x
    {"GAME", 0x800EE084u, "0x4000u", "MAP_HZ"},   // z = H*256 - 256*hz
    {"GAME", 0x800EE1F8u, "16384u", "MAP_HX"},   // object: x
    {"GAME", 0x800EE208u, "0x7Fu", "(MAP_H * 2u - 1u)"},   // z = 256*(2H-1 - hz) - H*256
    {"GAME", 0x800EE214u, "16384u", "MAP_HZ"},
    {"GAME", 0x800EE280u, "0x7Fu", "(MAP_H * 2u - 1u)"},   // prop: z mirror (used at 800EE2B8)
    {"GAME", 0x800EE2A4u, "16384u", "MAP_HX"},   // prop x
    {"GAME", 0x800EE2C0u, "16384u", "MAP_HZ"},   // prop z
    {"GAME", 0x800EE43Cu, "16384u", "MAP_HX"},   // vehicle: x
    {"GAME", 0x800EE44Cu, "0x4000u", "MAP_HZ"},   // z = H*256 - 256*hz
    {"GAME", 0x800EE528u, "16384u", "MAP_HX"},   // nearest crate zone to a half-tile: x
    {"GAME", 0x800EE530u, "0x7Fu", "(MAP_H * 2u - 1u)"},   // z = 256*(2H-1 - hz) - H*256
    {"GAME", 0x800EE53Cu, "16384u", "MAP_HZ"},
    // Crates stay 256 units inside the map (tick 800E7008, thrown 800E7A4C).
    {"GAME", 0x800E753Cu, "-16128", "-(s32)(MAP_HX - 256u)"},   // crate x >= -(half - 256)
    {"GAME", 0x800E7544u, "0xFFFFC100u", "(256u - MAP_HX)"},
    {"GAME", 0x800E7548u, "16129", "(s32)(MAP_HX - 255u)"},   // crate x <= half - 256
    {"GAME", 0x800E7550u, "0x3F00u", "(MAP_HX - 256u)"},
    {"GAME", 0x800E7560u, "-16128", "-(s32)(MAP_HZ - 256u)"},   // crate z >= -(half - 256)
    {"GAME", 0x800E7568u, "0xFFFFC100u", "(256u - MAP_HZ)"},
    {"GAME", 0x800E756Cu, "16129", "(s32)(MAP_HZ - 255u)"},   // crate z <= half - 256
    {"GAME", 0x800E7574u, "0x3F00u", "(MAP_HZ - 256u)"},
    {"GAME", 0x800E8548u, "-16128", "-(s32)(MAP_HX - 256u)"},   // crate x >= -(half - 256)
    {"GAME", 0x800E8550u, "0xFFFFC100u", "(256u - MAP_HX)"},
    {"GAME", 0x800E8554u, "16129", "(s32)(MAP_HX - 255u)"},   // crate x <= half - 256
    {"GAME", 0x800E855Cu, "0x3F00u", "(MAP_HX - 256u)"},
    {"GAME", 0x800E856Cu, "-16128", "-(s32)(MAP_HZ - 256u)"},   // crate z >= -(half - 256)
    {"GAME", 0x800E8574u, "0xFFFFC100u", "(256u - MAP_HZ)"},
    {"GAME", 0x800E8578u, "16129", "(s32)(MAP_HZ - 255u)"},   // crate z <= half - 256
    {"GAME", 0x800E8580u, "0x3F00u", "(MAP_HZ - 256u)"},
    // Weapons: a target and two projectiles kept inside the map.
    {"GAME", 0x8010B0E0u, "-16384", "-(s32)(MAP_HX)"},   // target x clamped to the map
    {"GAME", 0x8010B0E8u, "16385", "(s32)(MAP_HX + 1u)"},
    {"GAME", 0x8010B0F0u, "0x4000u", "MAP_HX"},
    {"GAME", 0x8010B0FCu, "0xFFFFC000u", "(0u - MAP_HX)"},
    {"GAME", 0x8010B10Cu, "-16384", "-(s32)(MAP_HZ)"},   // target z clamped to the map
    {"GAME", 0x8010B114u, "16385", "(s32)(MAP_HZ + 1u)"},
    {"GAME", 0x8010B11Cu, "0x4000u", "MAP_HZ"},
    {"GAME", 0x8010B128u, "0xFFFFC000u", "(0u - MAP_HZ)"},
    {"GAME", 0x8010C7ECu, "16384", "(s32)(MAP_HX)"},   // steps while |x| < half the map
    {"GAME", 0x8010C80Cu, "16384", "(s32)(MAP_HZ)"},   // and |z|
    {"GAME", 0x8010D888u, "16385", "(s32)(MAP_HX + 1u)"},   // projectile dies when |x| > half the map
    {"GAME", 0x8010D8A8u, "16385", "(s32)(MAP_HZ + 1u)"},   // or |z|
    // --- map size: p-game end
    // the objects' sectors of 8 x 8 tiles (ENG 8006C32C-8006EC54): a table of (W/8) x (H/8) of them
    {"ENG", 0x8006C428u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C4BCu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C55Cu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C62Cu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C670u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C6B8u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C79Cu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C86Cu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C8B0u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C8F8u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C9D4u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006E108u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006E6A4u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8008225Cu, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x800990B0u, "+ 10752u", "+ (MAP_BIG ? MAP_SECT_BIG - 0x800B0000u : 10752u)"},
    {"ENG", 0x8006C3C0u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006C3CCu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006C3D8u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006C3E4u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006C3F0u, "c->r[2] & 0xFFF8u", "(MAP_BIG ? (u32)((s32)c->r[6] >> 12) * MAP_BW : (c->r[2] & 0xFFF8u))"},
    {"ENG", 0x8006C3F8u, "< 64)", "< (s32)(MAP_NS))"},
    {"ENG", 0x8006C43Cu, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006C448u, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006C454u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006C460u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006C468u, "< 8)", "< (s32)(MAP_BW))"},
    {"ENG", 0x8006C474u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006C47Cu, "< 8)", "< (s32)(MAP_BH))"},
    {"ENG", 0x8006C48Cu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C494u, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C49Cu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C500u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006C50Cu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006C518u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006C524u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006C52Cu, "0x8u", "(MAP_BW)"},
    {"ENG", 0x8006C534u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x8006C53Cu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C580u, "+ 16128u", "+ (MAP_HX-256u)"},
    {"ENG", 0x8006C58Cu, "+ 20223u", "+ (MAP_HX+3839u)"},
    {"ENG", 0x8006C598u, "+ 16128u", "+ (MAP_HZ-256u)"},
    {"ENG", 0x8006C5A4u, "+ 20223u", "+ (MAP_HZ+3839u)"},
    {"ENG", 0x8006C5A8u, "+ 16640u", "+ (MAP_HX+256u)"},
    {"ENG", 0x8006C5B4u, "+ 20735u", "+ (MAP_HX+4351u)"},
    {"ENG", 0x8006C5B8u, "+ 16640u", "+ (MAP_HZ+256u)"},
    {"ENG", 0x8006C5C4u, "+ 20735u", "+ (MAP_HZ+4351u)"},
    {"ENG", 0x8006C604u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006C64Cu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C68Cu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C654u, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C69Cu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C740u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006C74Cu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006C758u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006C764u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006C76Cu, "0x8u", "(MAP_BW)"},
    {"ENG", 0x8006C774u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x8006C77Cu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C7C0u, "+ 16128u", "+ (MAP_HX-256u)"},
    {"ENG", 0x8006C7CCu, "+ 20223u", "+ (MAP_HX+3839u)"},
    {"ENG", 0x8006C7D8u, "+ 16128u", "+ (MAP_HZ-256u)"},
    {"ENG", 0x8006C7E4u, "+ 20223u", "+ (MAP_HZ+3839u)"},
    {"ENG", 0x8006C7E8u, "+ 16640u", "+ (MAP_HX+256u)"},
    {"ENG", 0x8006C7F4u, "+ 20735u", "+ (MAP_HX+4351u)"},
    {"ENG", 0x8006C7F8u, "+ 16640u", "+ (MAP_HZ+256u)"},
    {"ENG", 0x8006C804u, "+ 20735u", "+ (MAP_HZ+4351u)"},
    {"ENG", 0x8006C844u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006C88Cu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C8CCu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C894u, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C8DCu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006C950u, ">> 3", "/ (MAP_BW)"},
    {"ENG", 0x8006C954u, "& 0x7u", "% (MAP_BW)"},
    {"ENG", 0x8006C970u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006C984u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006C9A4u, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006C9BCu, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006DF50u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006DF5Cu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006DF6Cu, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006DF78u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006DF84u, "- 16384u", "+ (0u-MAP_HX)"},
    {"ENG", 0x8006DF90u, "- 16384u", "+ (0u-MAP_HZ)"},
    {"ENG", 0x8006DFD0u, "- 12288u", "+ (4096u-MAP_HX)"},
    {"ENG", 0x8006DFD8u, "- 16385u", "+ (0u-MAP_HX-1u)"},
    {"ENG", 0x8006DFF0u, "- 12288u", "+ (4096u-MAP_HZ)"},
    {"ENG", 0x8006DFFCu, "- 16385u", "+ (0u-MAP_HZ-1u)"},
    {"ENG", 0x8006E0B0u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006E0BCu, "+ 20479u", "+ (MAP_HX+4095u)"},
    {"ENG", 0x8006E0C4u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006E0D0u, "+ 20479u", "+ (MAP_HZ+4095u)"},
    {"ENG", 0x8006E0D8u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x8006E0E0u, "0x8u", "(MAP_BW)"},
    {"ENG", 0x8006E0E8u, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006E600u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006E610u, "+ 16384u", "+ (MAP_HX)"},
    {"ENG", 0x8006E620u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006E630u, "+ 16384u", "+ (MAP_HZ)"},
    {"ENG", 0x8006E63Cu, "0x8u", "(MAP_BW)"},
    {"ENG", 0x8006E650u, "0x8u", "(MAP_BW)"},
    {"ENG", 0x8006E65Cu, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006E660u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x8006E670u, "0x8u", "(MAP_BH)"},
    {"ENG", 0x8006E67Cu, "0x7u", "(MAP_BH-1u)"},
    {"ENG", 0x8006E678u, "<< 3", "* (MAP_BW)"},
    {"ENG", 0x8006E68Cu, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8006E374u, nullptr, "if (MAP_BIG) { c->r[5] = map_ray_seen(c->r[4]) ? 0u : 1u; goto L_8006E3B8; }"},   // a ray tests a sector once
    // the mask of the blocks in view: a bit a block, rows of W/8 bits
    {"ENG", 0x800A7664u, "c->r[2] + 84u", "(MAP_BIG ? MAP_VIS : c->r[2] + 84u)"},
    {"ENG", 0x800A7668u, "0x2u", "(MAP_BIG ? map_vis_words() : 0x2u)"},
    {"ENG", 0x800A7690u, "0x4u", "(MAP_BIG ? map_vis_rows(mem_read32(c->r[29] + 24u)) : 0x4u)"},
    {"ENG", 0x800A76A8u, "0x8u", "(MAP_BW)"},
    {"ENG", 0x800AAFECu, "c->r[2] + 116u", "(MAP_BIG ? MAP_VIS : c->r[2] + 116u)"},
    {"ENG", 0x800AAFF0u, "0x1u", "(MAP_BIG ? map_vis_words() - 1u : 0x1u)"},
    {"ENG", 0x800AB030u, "0x3u", "(MAP_BIG ? map_vis_rows(c->r[19]) - 1u : 0x3u)"},
    {"ENG", 0x800AB034u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x800AB1D4u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x800A5A0Cu, "mem_read32((c->r[17] + 124u))", "(MAP_BIG ? map_vis_any() : mem_read32((c->r[17] + 124u)))"},
    {"ENG", 0x800A5A1Cu, "mem_read32((c->r[17] + 128u))", "(MAP_BIG ? 0u : mem_read32((c->r[17] + 128u)))"},
    {"ENG", 0x800A9068u, nullptr, "if (MAP_BIG) { c->r[18] = map_vis_count(); c->r[17] = c->r[16] = 0u; }"},   // how many blocks are in view
    {"ENG", 0x800A9128u, "& 0x7u", "% (MAP_BW)"},
    {"ENG", 0x800A9134u, ">> 3", "/ (MAP_BW)"},
    {"ENG", 0x800990B4u, "c->r[5] + 116u", "(MAP_BIG ? MAP_VIS : c->r[5] + 116u)"},
    {"ENG", 0x800990B8u, "0x1u", "(MAP_BIG ? map_vis_words() - 1u : 0x1u)"},
    {"ENG", 0x800990CCu, "0x3u", "(MAP_BIG ? 32u / MAP_BW - 1u : 0x3u)"},
    {"ENG", 0x800990D4u, "0x7u", "(MAP_BW-1u)"},
    {"ENG", 0x8009912Cu, "0x7u", "(MAP_BW-1u)"},
    // the tile of an animation, z * 64 + x in the game (ENG 800967D4): z * W + x
    {"ENG", 0x800967E0u, "0x40u", "(MAP_H)"},
    {"ENG", 0x8009684Cu, "<< 6", "* (MAP_W)"},
    {"ENG", 0x80096850u, "c->r[2] | c->r[5]", "(MAP_BIG ? c->r[2] + c->r[5] : c->r[2] | c->r[5])"},
    {"ENG", 0x800968C0u, "0xFFFFFFC0u", "(MAP_BIG ? 0xFFFFFFFFu : 0xFFFFFFC0u)"},
    {"ENG", 0x80096930u, "& 0x3Fu", "% (MAP_W)"},
    {"ENG", 0x80096934u, "& 0x3Fu", "% (MAP_W)"},
    {"ENG", 0x80096944u, ">> 6", "/ (MAP_W)"},
    {"ENG", 0x80096954u, ">> 6", "/ (MAP_W)"},
    {"ENG", 0x800A7B1Cu, "& 0x3Fu", "% (MAP_W)"},
    // the mask of the blocks of all the views (800C0444): added to, emptied, given back
    {"ENG", 0x800A5A5Cu, nullptr, "if (MAP_BIG) map_vis_union();"},
    {"ENG", 0x800A2F24u, nullptr, "if (MAP_BIG) map_vis_clear();"},
    {"ENG", 0x800A33C4u, nullptr, "if (MAP_BIG) map_vis_restore();"},
    // a block in view picked at random (ENG 800A9034)
    {"ENG", 0x800A90CCu, nullptr, "if (MAP_BIG) { c->r[6] = map_vis_nth(c->r[3]); goto L_800A9128; }"},
