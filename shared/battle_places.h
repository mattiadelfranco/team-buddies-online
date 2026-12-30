// battle_places.h - who has the bases of a battle's map. The players come first, computer teams take what they leave. The
// launcher offers no more than this, and the game asks again when a battle starts.
#pragma once
#include <algorithm>

namespace battle_places {

const int TOO_MANY = -1;     // more players than bases: the battle can't start

// The Bomb Ball maps of the game are played by as many teams as they have bases, never fewer
inline bool always_full(int map) { return map == 34 || map == 42 || map == 43 || map == 44; }

// The computer teams beside so many players, of those asked for; TOO_MANY when not even the players have a base each
inline int computers(int asked, int players, int bases, bool full) {
    const int left = bases - players;
    if (left < 0) return TOO_MANY;
    return full ? left : std::clamp(asked, 0, left);
}

} // namespace battle_places
