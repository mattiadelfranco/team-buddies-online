// account_page.h - who plays: the player's account of the whole launcher (Discord, community.h) or a guest's name. The
// card at the bottom of the navigation, the Account page, and the question the Online page asks once before its rooms.
#pragma once
#include "ui.h"
#include <string>

struct AccountApp {
    Rc page;                       // the content's x and width, the window down to the bottom bar
    void (*header)(const wchar_t*, const wchar_t*) = nullptr;
    void (*fit)(std::wstring, Rc, Font, unsigned) = nullptr;                    // a text cut to its box
    void (*save)() = nullptr;      // the settings changed
    void (*buddy)(float x, float y, float w, unsigned c, bool on, bool dim) = nullptr;
};
enum AccountKind { ACC_NONE, ACC_GUEST, ACC_NAMELESS, ACC_PLAYER }; // NAMELESS: signed in, no nickname yet
AccountKind account_kind();
void account_keep(const AccountApp& a);       // a registered nickname goes to the settings, where the game reads it
std::string account_name();                   // the nickname; a guest's without [GUEST]

// a player's name as everyone sees it: a registered one with a tick, a guest's after [GUEST]; its width
float player_name(const std::string& name, bool registered, Rc r, Font f, u32 c);

bool account_card(const AccountApp& a, Rc r, bool selected); // the navigation's card; true: clicked
void account_draw(const AccountApp& a);       // the Account page
void account_ask(const AccountApp& a);        // the Online page, until somebody plays
void account_dialog(const AccountApp& a);     // over the page
bool account_modal();
bool account_typing();
void account_char(wchar_t c);
void account_enter(const AccountApp& a);
void account_leave();
void account_shots(const std::wstring& dir, void (*frame)(), int& page); // test harness
