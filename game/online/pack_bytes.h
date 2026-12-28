// pack_bytes.h - bytes made smaller and back again, for a battle's snapshot (snapshot.h): most of the console's
// memory is zeros or repeats itself. No library: the port takes no dependency for it.
//
// Packed bytes: "TBPK", the unpacked length (u64), a check of all that follows (u64), then parts until that length is
// reached. A part is a byte whose high four bits count bytes to take as they are and whose low four bits count bytes
// to copy from what was already unpacked (4 more than the number); a count of 15 goes on in the bytes that follow,
// each adding up to 255. Then the bytes taken as they are, then how far back the copy begins (u16, 1 to 65535). The
// bytes end where the length is reached: after a part's bytes taken as they are, with nothing of its copy written, or
// after a copy. Numbers are low byte first, as on every machine the port runs on.
#pragma once
#include "game/console/psx.h"
#include <vector>

std::vector<u8> pack_bytes(const std::vector<u8>& plain);
// False when the bytes are not packed bytes, are cut short, were damaged on the way (the check finds a changed bit),
// or would unpack to more than `most` bytes. They may come from another machine: nothing in them is trusted, and
// `plain` is never longer than `most`. The check is against damage, not against someone who writes the bytes on purpose.
bool unpack_bytes(const std::vector<u8>& packed, std::vector<u8>& plain, size_t most);
