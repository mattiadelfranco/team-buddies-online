// distances.h - how far two countries are, roughly: from the capital of one to the capital of the other. It is for saying whether a
// player is near or far, never where they are.
//
// The capitals' places are those of Natural Earth (public domain, https://www.naturalearthdata.com), in whole degrees.
#pragma once
#include "countries.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace countries {

struct Capital {
    char country[3];
    short north, east; // degrees
};
const Capital CAPITALS[] = { // in the order of their letters
    {"AD", 43, 2}, {"AE", 24, 54}, {"AF", 35, 69}, {"AG", 17, -62}, {"AI", 18, -63}, {"AL", 41, 20}, {"AM", 40, 45},
    {"AO", -9, 13}, {"AQ", -78, 167}, {"AR", -35, -58}, {"AS", -14, -171}, {"AT", 48, 16}, {"AU", -35, 149},
    {"AW", 13, -70}, {"AX", 60, 20}, {"AZ", 40, 50}, {"BA", 44, 18}, {"BB", 13, -60}, {"BD", 24, 90}, {"BE", 51, 4},
    {"BF", 12, -2}, {"BG", 43, 23}, {"BH", 26, 51}, {"BI", -3, 29}, {"BJ", 6, 3}, {"BL", 18, -63}, {"BM", 32, -65},
    {"BN", 5, 115}, {"BO", -16, -68}, {"BQ", 12, -68}, {"BR", -16, -48}, {"BS", 25, -77}, {"BT", 27, 90},
    {"BW", -25, 26}, {"BY", 54, 28}, {"BZ", 17, -89}, {"CA", 45, -76}, {"CC", -12, 97}, {"CD", -4, 15}, {"CF", 4, 19},
    {"CG", -4, 15}, {"CH", 47, 7}, {"CI", 5, -4}, {"CK", -21, -160}, {"CL", -33, -71}, {"CM", 4, 12}, {"CN", 40, 116},
    {"CO", 5, -74}, {"CR", 10, -84}, {"CU", 23, -82}, {"CV", 15, -24}, {"CW", 12, -69}, {"CX", -10, 106},
    {"CY", 35, 33}, {"CZ", 50, 14}, {"DE", 53, 13}, {"DJ", 12, 43}, {"DK", 56, 13}, {"DM", 15, -61}, {"DO", 18, -70},
    {"DZ", 37, 3}, {"EC", 0, -79}, {"EE", 59, 25}, {"EG", 30, 31}, {"EH", 26, -10}, {"ER", 15, 39}, {"ES", 40, -4},
    {"ET", 9, 39}, {"FI", 60, 25}, {"FJ", -18, 178}, {"FK", -52, -58}, {"FM", 7, 158}, {"FO", 62, -7}, {"FR", 49, 2},
    {"GA", 0, 9}, {"GB", 52, 0}, {"GD", 12, -62}, {"GE", 42, 45}, {"GF", 5, -52}, {"GG", 49, -3}, {"GH", 6, 0},
    {"GI", 36, -5}, {"GL", 64, -52}, {"GM", 13, -17}, {"GN", 10, -14}, {"GP", 16, -62}, {"GQ", 4, 9}, {"GR", 38, 24},
    {"GS", -54, -37}, {"GT", 15, -91}, {"GU", 13, 145}, {"GW", 12, -16}, {"GY", 7, -58}, {"HK", 22, 114},
    {"HN", 14, -87}, {"HR", 46, 16}, {"HT", 19, -72}, {"HU", 48, 19}, {"ID", -6, 107}, {"IE", 53, -6}, {"IL", 32, 35},
    {"IM", 54, -4}, {"IN", 29, 77}, {"IO", -7, 72}, {"IQ", 33, 44}, {"IR", 36, 51}, {"IS", 64, -22}, {"IT", 42, 12},
    {"JE", 49, -2}, {"JM", 18, -77}, {"JO", 32, 36}, {"JP", 36, 140}, {"KE", -1, 37}, {"KG", 43, 75}, {"KH", 12, 105},
    {"KI", 1, 173}, {"KM", -12, 43}, {"KN", 17, -63}, {"KP", 39, 126}, {"KR", 38, 127}, {"KW", 29, 48}, {"KY", 19, -81},
    {"KZ", 51, 71}, {"LA", 18, 103}, {"LB", 34, 36}, {"LC", 14, -61}, {"LI", 47, 10}, {"LK", 7, 80}, {"LR", 6, -11},
    {"LS", -29, 27}, {"LT", 55, 25}, {"LU", 50, 6}, {"LV", 57, 24}, {"LY", 33, 13}, {"MA", 34, -7}, {"MC", 44, 7},
    {"MD", 47, 29}, {"ME", 42, 19}, {"MF", 18, -63}, {"MG", -19, 48}, {"MH", 7, 171}, {"MK", 42, 21}, {"ML", 13, -8},
    {"MM", 20, 96}, {"MN", 48, 107}, {"MO", 22, 114}, {"MP", 15, 146}, {"MQ", 15, -61}, {"MR", 18, -16},
    {"MS", 17, -62}, {"MT", 36, 15}, {"MU", -20, 57}, {"MV", 4, 73}, {"MW", -14, 34}, {"MX", 19, -99}, {"MY", 3, 102},
    {"MZ", -26, 33}, {"NA", -23, 17}, {"NC", -22, 166}, {"NE", 14, 2}, {"NF", -29, 168}, {"NG", 9, 8}, {"NI", 12, -86},
    {"NL", 52, 5}, {"NO", 60, 11}, {"NP", 28, 85}, {"NR", -1, 167}, {"NU", -19, -170}, {"NZ", -41, 175}, {"OM", 24, 59},
    {"PA", 9, -80}, {"PE", -12, -77}, {"PF", -18, -150}, {"PG", -9, 147}, {"PH", 15, 121}, {"PK", 34, 73},
    {"PL", 52, 21}, {"PM", 47, -56}, {"PN", -25, -130}, {"PR", 18, -66}, {"PS", 32, 34}, {"PT", 39, -9}, {"PW", 7, 135},
    {"PY", -25, -58}, {"QA", 25, 52}, {"RE", -21, 55}, {"RO", 44, 26}, {"RS", 45, 20}, {"RU", 56, 38}, {"RW", -2, 30},
    {"SA", 25, 47}, {"SB", -9, 160}, {"SC", -5, 55}, {"SD", 16, 33}, {"SE", 59, 18}, {"SG", 1, 104}, {"SH", -16, -6},
    {"SI", 46, 15}, {"SJ", 78, 16}, {"SK", 48, 17}, {"SL", 8, -13}, {"SM", 44, 12}, {"SN", 15, -17}, {"SO", 2, 45},
    {"SR", 6, -55}, {"SS", 4, 31}, {"ST", 0, 7}, {"SV", 14, -89}, {"SX", 18, -63}, {"SY", 34, 36}, {"SZ", -26, 31},
    {"TC", 21, -71}, {"TD", 12, 15}, {"TF", -49, 70}, {"TG", 6, 1}, {"TH", 14, 101}, {"TJ", 39, 69}, {"TK", -9, -172},
    {"TL", -9, 126}, {"TM", 38, 58}, {"TN", 37, 10}, {"TO", -21, -175}, {"TR", 40, 33}, {"TT", 11, -62},
    {"TV", -9, 179}, {"TW", 25, 122}, {"TZ", -7, 39}, {"UA", 50, 31}, {"UG", 0, 33}, {"US", 39, -77}, {"UY", -35, -56},
    {"UZ", 41, 69}, {"VA", 42, 12}, {"VC", 13, -61}, {"VE", 11, -67}, {"VG", 18, -65}, {"VI", 18, -65}, {"VN", 21, 106},
    {"VU", -18, 168}, {"WF", -13, -176}, {"WS", -14, -172}, {"XK", 43, 21}, {"YE", 15, 44}, {"YT", -13, 45},
    {"ZA", -34, 18}, {"ZM", -15, 28}, {"ZW", -18, 31},
};

inline const Capital* capital(Code c) { // nullptr: not known
    const auto before = [](const Capital& a, const Code& b) { return memcmp(a.country, b.letter, sizeof b.letter) < 0; };
    const Capital* found = std::lower_bound(std::begin(CAPITALS), std::end(CAPITALS), c, before);
    return found != std::end(CAPITALS) && !memcmp(found->country, c.letter, sizeof c.letter) ? found : nullptr;
}

// In km, over the ground; -1: one of the two is not known.
inline int distance(Code a, Code b) {
    const Capital *from = capital(a), *to = capital(b);
    if (!from || !to) return -1;
    const double radians = std::acos(-1.0) / 180, earth = 6371;
    const double north = from->north * radians, other_north = to->north * radians, east = (to->east - from->east) * radians;
    const double cosine = std::sin(north) * std::sin(other_north) + std::cos(north) * std::cos(other_north) * std::cos(east);
    return (int)std::lround(earth * std::acos(std::clamp(cosine, -1.0, 1.0)));
}

} // namespace countries
