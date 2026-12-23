// pass_check.cpp - server/pass.h against known answers. g++ -std=c++17 tools/tests/pass_check.cpp -o /tmp/pass_check && /tmp/pass_check
#include "../../server/pass.h"
#include <cstdio>
#include <string>

static int s_bad;
static void is(bool ok, const char* what) { printf("%s %s\n", ok ? "ok   " : "WRONG", what); s_bad += !ok; }
static std::string hex(const uint8_t* p, size_t n) {
    std::string s;
    char b[3];
    for (size_t i = 0; i < n; i++) { snprintf(b, sizeof b, "%02x", p[i]); s += b; }
    return s;
}

int main() {
    uint8_t out[32], key[32], p[tbm::PASS_BYTES];
    pass::Sha256 a;
    a.add("abc", 3);
    a.end(out);
    is(hex(out, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of abc");
    is(pass::read_key("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f\n", key) && key[31] == 31, "a key");
    is(!pass::read_key("0001", key) && pass::read_key("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", key), "a short key");
    // the maps server's own test makes the same bytes (tests/Feature/PlayerTest.php): Mario, account 7, until 1695734532
    const std::string made = "0104db1265070000004d6172696f0000000000000000000000f9ca54908a116c4ce481df6821014c70";
    for (int i = 0; i < tbm::PASS_BYTES; i++) p[i] = (uint8_t)std::stoi(made.substr(2 * (size_t)i, 2), nullptr, 16);
    char name[tbm::NAME_LEN];
    is(pass::open(key, p, 1695734531, name) && std::string(name) == "Mario", "a good pass");
    is(!pass::open(key, p, 1695734532, name), "out of date");
    bool any = false;
    for (int i = 0; i < tbm::PASS_BYTES * 8; i++) {
        p[i / 8] ^= (uint8_t)(1 << i % 8);
        any |= pass::open(key, p, 0, name);
        p[i / 8] ^= (uint8_t)(1 << i % 8);
    }
    is(!any, "no changed bit passes");
    key[0] ^= 1;
    is(!pass::open(key, p, 0, name), "another key");
    char odd[tbm::NAME_LEN] = {' ', '[', 'G', ']', 'a', 1, 'b', ' ', ' ', 'c', (char)0xE9, 'd', 'e', 'f', 'g', 'h'};
    tbm::name_clean(odd);
    is(std::string(odd) == "Gab cdefgh", "a guest's name cleaned");
    return s_bad != 0;
}
