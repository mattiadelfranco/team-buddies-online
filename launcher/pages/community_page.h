// community_page.h - the launcher's Community page: Get maps (what players shared), a map's own page, Downloaded, Share yours (sharing
// and the author's account) and the questions they ask. What it needs from app.cpp comes in CommunityApp; what it knows
// comes from community.h.
#pragma once
#include "launcher/ui/ui.h"
#include <string>
#include <vector>

struct CommunityMap {              // a level in maps/ the game can read
    std::string id;
    std::wstring file, name, detail;
    int base = -1;
    bool host = false;             // a copy from a host
};
struct CommunityApp {
    Rc page;                       // the content's x and width, the window down to the bottom bar
    std::vector<CommunityMap> maps;
    bool can_play = false;
    std::wstring (*map_name)(int) = nullptr;
    const wchar_t* (*base_type)(int) = nullptr;                     // the battle type of one of the game's maps
    void (*header)(const wchar_t*, const wchar_t*) = nullptr;
    void (*fit)(std::wstring, Rc, Font, unsigned) = nullptr;        // a text cut to its box
    bool (*pictures)(Rc, int base, const std::string& id, float radius) = nullptr; // id "": the game's map's
    void (*play)(const std::string& id) = nullptr;
    void (*make)() = nullptr;                                       // to the Maps page
    void (*update_game)() = nullptr;                                // for a map that needs a newer version
    void (*remove)(const std::wstring& file, const std::wstring& name) = nullptr;
};
void community_draw(const CommunityApp& a);
void community_dialog(const CommunityApp& a); // over the page
void community_open(const std::string& share); // the page is about to show: Share yours, asking about this map; "" Get maps
bool community_modal();                       // a question is open
void community_char(wchar_t c);               // a typed character
void community_enter();
bool community_typing();                      // the search box takes the keys
void community_leave();                       // another page was opened
void community_timer();                       // TIMER_COMMUNITY
void community_shots(const std::wstring& dir, void (*frame)()); // test harness
const int TIMER_COMMUNITY = 41;
