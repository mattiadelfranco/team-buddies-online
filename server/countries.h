// countries.h - the country an IPv4 address is of, looked up on this machine alone: no address is sent to anybody.
//
// The list is a text file, one range of addresses in each line, in order: first,last,CC (the addresses as whole numbers, the
// country as its two capital letters of ISO 3166). install.sh gets user-country-ipv4-num.csv of
// https://github.com/sapics/ip-location-db, which is in the public domain (PDDL 1.0) and made anew every day.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace countries {

struct Code { // two letters, or two zeros: not known
    char letter[2] = {};
};

class List {
    struct Range {
        uint32_t first, last;
        Code country;
    };
    std::vector<Range> ranges;

public:
    // False when the file can't be read or has a line that is not as above: the list is then empty, and knows no country.
    bool load(const char* path) {
        ranges.clear();
        FILE* f = fopen(path, "re");
        if (!f) return false;
        bool good = true;
        char line[64];
        while (good && fgets(line, sizeof line, f)) {
            unsigned first, last;
            Code c;
            int end = 0;
            good = sscanf(line, "%u,%u,%c%c%n", &first, &last, &c.letter[0], &c.letter[1], &end) == 4 &&
                   (line[end] == '\n' || line[end] == '\r' || !line[end]) && first <= last &&
                   (ranges.empty() || ranges.back().last < first);
            for (char x : c.letter) good = good && x >= 'A' && x <= 'Z';
            if (good) ranges.push_back({first, last, c});
        }
        fclose(f);
        if (!good) ranges.clear();
        return !ranges.empty();
    }
    size_t size() const { return ranges.size(); }

    Code of(uint32_t ip) const { // host order
        auto after = std::upper_bound(ranges.begin(), ranges.end(), ip, [](uint32_t x, const Range& r) { return x < r.first; });
        if (after == ranges.begin() || (after - 1)->last < ip) return {};
        return (after - 1)->country;
    }
};

} // namespace countries
