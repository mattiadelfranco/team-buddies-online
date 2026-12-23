// account_page.cpp - see account_page.h.
#include "account_page.h"
#include "community.h"
#include "plat.h"
#include "../runtime/settings.h"
#include <algorithm>
#include <cmath>

namespace {
using community::View;
enum { ID_ACC = 23000, ID_ACC_CARD, ID_ACC_SIGN, ID_ACC_CANCEL, ID_ACC_FIELD, ID_ACC_SAVE, ID_ACC_GUEST, ID_ACC_OUT, ID_ACC_DELETE, ID_ACC_YES, ID_ACC_NO };

std::string s_text;            // the name being typed
bool s_typing, s_read, s_delete;

void read_name() {             // the box starts with the name there is, or the one Discord knows
    if (s_read) return;
    s_read = true;
    const View v = community::view();
    s_text = v.signed_in ? settings_nickname(v.nick.empty() ? plat::to_utf8(v.who) : v.nick) : g_settings.nickname;
}
void name_box(Rc r, bool on = true) {
    using namespace ui;
    if (on && clicked(ID_ACC_FIELD, r)) { s_typing = true; request_frame(); }
    fill(r, col::surface_highest, 8);
    if (s_typing && on) stroke(r, col::primary, 8, 2);
    const bool typed = !s_text.empty() || s_typing;
    text(typed ? plat::from_utf8(s_text) + (s_typing && on ? L"|" : L"") : L"Type a name", {r.x + 14, r.y, r.w - 28, r.h}, F_BODY,
         typed ? col::on_surface : col::on_surface_variant);
}
bool name_ok() { return settings_nickname(s_text).size() >= 3; }
void save_guest(const AccountApp& a) {
    g_settings.nickname = settings_nickname(s_text);
    g_settings.guest = true;
    a.save();
    s_typing = false;
    ui::request_frame();
}
void sign_button(Rc r, bool hero, const View& v) {
    using namespace ui;
    if (v.signing_in) {
        if (button_outlined(ID_ACC_CANCEL, r, L"Cancel")) community::sign_in_cancel();
    } else if (hero ? button_filled(ID_ACC_SIGN, r, L"Sign in with Discord") : button_tonal(ID_ACC_SIGN, r, L"Sign in with Discord")) {
        s_typing = s_read = false;
        community::sign_in();
    }
}
void tick(float x, float y, u32 c) { // a small registered mark, its centre
    ui::circle(x, y, 7, c);
    ui::line(x - 3, y, x - 0.8f, y + 2.6f, col::surface, 1.6f);
    ui::line(x - 0.8f, y + 2.6f, x + 3.4f, y - 2.6f, col::surface, 1.6f);
}
void nickname_card(const AccountApp& a, Rc c, const View& v) { // a registered player's: the first one, or another
    using namespace ui;
    const bool first = v.nick.empty();
    fill(c, col::surface_container, 16);
    text(L"NICKNAME", {c.x + 24, c.y + 20, 300, 18}, F_LABEL_SMALL, col::tertiary);
    text(first ? L"Pick the name the other players see. It's yours alone: nobody else can take it."
               : L"The name the other players see, online and on your maps. You can change it once a month.",
         {c.x + 24, c.y + 42, c.w - 48, 22}, F_BODY, col::on_surface_variant);
    const Rc b = {c.x + 24, c.y + 76, 260, 44};
    name_box(b, !v.nick_busy);
    const bool changed = settings_nickname(s_text) != v.nick;
    if (button_filled(ID_ACC_SAVE, {b.r() + 12, b.y + 2, 110, 40}, v.nick_busy ? L"Saving\u2026" : first ? L"Use it" : L"Change", 0,
                      name_ok() && changed && !v.nick_busy)) {
        s_typing = false;
        community::set_nick(settings_nickname(s_text));
    }
    text(v.nick_error.empty() ? std::wstring(L"3 to 15 letters, digits, spaces, - _ or .") : v.nick_error, {c.x + 24, c.y + 126, c.w - 48, 20}, F_BODY_SMALL,
         v.nick_error.empty() ? col::on_surface_variant : col::error);
}
} // namespace

AccountKind account_kind() {
    const View v = community::view();
    if (v.signed_in) return v.nick.empty() && (v.nick_known || g_settings.nickname.empty()) ? ACC_NAMELESS : ACC_PLAYER;
    return g_settings.guest && !g_settings.nickname.empty() ? ACC_GUEST : ACC_NONE;
}
std::string account_name() {
    const View v = community::view();
    return v.signed_in && !v.nick.empty() ? v.nick : g_settings.nickname; // not said yet: the one kept from the last time
}
void account_keep(const AccountApp& a) {
    const View v = community::view();
    if (!v.signed_in || v.nick.empty() || (g_settings.nickname == v.nick && !g_settings.guest)) return;
    g_settings.nickname = v.nick; // the game takes it from there
    g_settings.guest = false;     // signed out, a guest picks a name again
    a.save();
}

float player_name(const std::string& name, bool registered, Rc r, Font f, u32 c) {
    using namespace ui;
    const std::wstring n = plat::from_utf8(name);
    if (!registered) {
        const float gw = text_width(L"[GUEST]", f);
        text(L"[GUEST]", {r.x, r.y, std::min(gw + 2, r.w), r.h}, f, col::outline);
        text(n, {r.x + gw, r.y, std::max(0.0f, r.w - gw), r.h}, f, c);
        return std::min(r.w, gw + text_width(n, f));
    }
    const float w = std::min(text_width(n, f), r.w - 20);
    text(n, {r.x, r.y, w + 1, r.h}, f, c);
    tick(r.x + w + 13, r.y + r.h / 2 + 0.5f, col::success);
    return w + 20;
}

bool account_card(const AccountApp& a, Rc r, bool selected) {
    using namespace ui;
    const View v = community::view();
    const AccountKind k = account_kind();
    fill(r, selected ? col::secondary_container : col::surface_high, 14);
    state_layer(r, ID_ACC_CARD, col::on_surface, 14);
    a.buddy(r.x + 17, r.y + 11, 20, k == ACC_PLAYER ? col::primary : col::tertiary, k == ACC_PLAYER || k == ACC_GUEST, false);
    const Rc top = {r.x + 52, r.y + 8, r.w - 62, 20}, low = {top.x, r.y + 28, top.w, 18};
    const u32 ink = selected ? col::on_secondary_container : col::on_surface, ink2 = col::on_surface_variant;
    if (k == ACC_PLAYER || k == ACC_GUEST) player_name(account_name(), k == ACC_PLAYER, top, F_LABEL, ink);
    else text(k == ACC_NAMELESS ? L"Pick a nickname" : L"Sign in", top, F_LABEL, ink);
    text(v.signing_in ? L"Go on in your browser" : k == ACC_PLAYER ? L"Registered player" : k == ACC_GUEST ? L"Guest  \u00B7  Sign in" :
         k == ACC_NAMELESS ? L"To play online" : L"Or play as a guest", low, F_BODY_SMALL, ink2);
    return clicked(ID_ACC_CARD, r);
}

void account_draw(const AccountApp& a) {
    using namespace ui;
    read_name();
    const View v = community::view();
    const float x = a.page.x, w = a.page.w;
    a.header(L"Account", v.signed_in ? L"One account for playing online and for the maps you share." : L"Play with a name that is only yours.");
    if (v.signed_in) {
        nickname_card(a, {x, 122, w, 162}, v);
        const Rc c = {x, 296, w, 96};
        fill(c, col::surface_container, 16);
        text(L"DISCORD", {c.x + 24, c.y + 20, 300, 18}, F_LABEL_SMALL, col::tertiary);
        const bool idle = v.job == community::NONE;
        const float dw = text_width(L"Delete account", F_LABEL) + 32, ow = text_width(L"Sign out", F_LABEL) + 48;
        a.fit(L"Signed in as " + v.who, {c.x + 24, c.y + 46, w - 48 - dw - ow - 20, 22}, F_BODY, col::on_surface);
        if (button_text(ID_ACC_DELETE, {c.r() - 16 - dw, c.y + 36, dw, 40}, L"Delete account", 0, idle)) s_delete = true;
        if (button_tonal(ID_ACC_OUT, {c.r() - 24 - dw - ow, c.y + 36, ow, 40}, L"Sign out", 0, idle)) { s_read = false; community::sign_out(); }
        return;
    }
    const Rc c = {x, 122, w, 178};
    fill(c, col::surface_container, 16);
    text(v.signing_in ? L"Go on in your browser" : L"Sign in with your Discord account", {c.x + 24, c.y + 20, c.w - 48, 28}, F_TITLE_LARGE, col::on_surface);
    text(v.signing_in ? L"Discord asks whether Team Buddies Online may know your name and email. When it's done, come back here."
                      : L"Pick a nickname nobody else can take, show up as a registered player in the rooms, and share your maps. Your email stays "
                        L"private, and you can delete the account whenever you want.",
         {c.x + 24, c.y + 54, c.w - 48, 50}, F_BODY, col::on_surface_variant, A_LEFT, true);
    sign_button({c.x + 24, c.b() - 60, v.signing_in ? 110.0f : 210.0f, 40}, true, v);
    const Rc g = {x, 312, w, 146};
    fill(g, col::surface_container, 16);
    text(L"GUEST NAME", {g.x + 24, g.y + 20, 300, 18}, F_LABEL_SMALL, col::tertiary);
    name_box({g.x + 24, g.y + 48, 260, 44});
    if (button_tonal(ID_ACC_GUEST, {g.x + 296, g.y + 50, 90, 40}, L"Save", 0, name_ok() && (!g_settings.guest || settings_nickname(s_text) != g_settings.nickname))) save_guest(a);
    text(L"The others see you as", {g.x + 24, g.y + 104, 150, 20}, F_BODY_SMALL, col::on_surface_variant);
    player_name(settings_nickname(s_text).empty() ? "Name" : settings_nickname(s_text), false, {g.x + 28 + text_width(L"The others see you as", F_BODY_SMALL), g.y + 104, 400, 20}, F_LABEL, col::on_surface);
}

void account_ask(const AccountApp& a) {
    using namespace ui;
    read_name();
    const View v = community::view();
    const float x = a.page.x, w = a.page.w;
    if (v.signed_in) { // no nickname yet
        a.header(L"Online", L"One last thing before you play.");
        nickname_card(a, {x, 122, w, 162}, v);
        return;
    }
    a.header(L"Online", L"Who's playing? You're asked only once: you can change it later from your name, down on the left.");
    const float gap = 16, cw = (w - gap) / 2, h = 316;
    const Rc l = {x, 138, cw, h}, r = {x + cw + gap, 138, cw, h};
    fill(l, col::surface_container, 16);
    stroke(l, col::primary, 16, 1.5f);
    fill(r, col::surface_container, 16);
    a.buddy(l.x + 34, l.y + 26, 34, col::primary, true, false);
    a.buddy(r.x + 34, r.y + 26, 34, col::tertiary, true, false);
    text(v.signing_in ? L"Go on in your browser" : L"Registered player", {l.x + 92, l.y + 34, l.w - 110, 30}, F_TITLE_LARGE, col::on_surface);
    text(L"Guest", {r.x + 92, r.y + 34, r.w - 110, 30}, F_TITLE_LARGE, col::on_surface);
    const float ty = l.y + 92;
    text(v.signing_in ? L"When Discord is done, come back here to pick your nickname."
                      : L"Your nickname is yours alone, and a tick next to it tells the others that it's really you. You can share your maps too.",
         {l.x + 24, ty, l.w - 48, 76}, F_BODY, col::on_surface_variant, A_LEFT, true);
    text(L"Pick a name and play, without an account. The others see [GUEST] before it.", {r.x + 24, ty, r.w - 48, 50}, F_BODY, col::on_surface_variant, A_LEFT, true);
    player_name("Mattia", true, {l.x + 24, l.b() - 98, 200, 22}, F_TITLE, col::on_surface);
    sign_button({l.x + 24, l.b() - 64, l.w - 48, 44}, true, v);
    name_box({r.x + 24, r.b() - 148, r.w - 48, 44});
    const std::string n = settings_nickname(s_text);
    player_name(n.empty() ? "Name" : n, false, {r.x + 24, r.b() - 96, r.w - 48, 22}, F_TITLE, n.empty() ? col::outline : col::on_surface);
    if (button_tonal(ID_ACC_GUEST, {r.x + 24, r.b() - 64, r.w - 48, 44}, L"Play as a guest", 0, name_ok())) save_guest(a);
}

bool account_modal() { return s_delete; }
void account_dialog(const AccountApp& a) {
    using namespace ui;
    const std::wstring body = L"Your nickname, your email and every map you shared are deleted from the server. The maps on this computer stay. This can't be undone.";
    const float pad = 24, dw = 520, nw = dw - 2 * pad, bh = text_height(body, F_BODY, nw), dh = pad + 44 + bh + 24 + 40 + pad;
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2), dw, dh};
    fill({0, 0, W, H}, 0x80000000);
    fill(d, col::surface_high, 28);
    text(L"Delete your account?", {d.x + pad, d.y + pad, nw, 30}, F_TITLE_LARGE, col::on_surface);
    text(body, {d.x + pad, d.y + pad + 44, nw, bh}, F_BODY, col::on_surface_variant, A_LEFT, true);
    const float by = d.b() - pad - 40;
    if (button_filled(ID_ACC_YES, {d.r() - pad - 130, by, 130, 40}, L"Delete it all")) { s_delete = s_read = false; community::delete_account(); request_frame(); }
    if (button_text(ID_ACC_NO, {d.r() - pad - 130 - 8 - 90, by, 90, 40}, L"Cancel") || in.escape) { s_delete = false; request_frame(); }
}

bool account_typing() { return s_typing; }
void account_char(wchar_t c) {
    if (!s_typing || account_modal()) return;
    if (c == L'\b') { if (!s_text.empty()) s_text.pop_back(); }
    else if (((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || c == L' ' || c == L'-' || c == L'_' || c == L'.') &&
             (int)s_text.size() < NICKNAME_MAX && !(c == L' ' && s_text.empty())) s_text += (char)c;
    plat::redraw();
}
void account_enter(const AccountApp& a) {
    if (!s_typing || !name_ok()) return;
    const View v = community::view();
    if (!v.signed_in) save_guest(a);
    else if (!v.nick_busy && settings_nickname(s_text) != v.nick) { s_typing = false; community::set_nick(settings_nickname(s_text)); }
}
void account_leave() { s_typing = s_read = false; }

void account_shots(const std::wstring& dir, void (*frame)(), int& page) {
    const std::string had = g_settings.nickname;
    const bool guest = g_settings.guest;
    View v;
    v.asked = true;
    const auto shot = [&](const wchar_t* name) { community::feed(v); ui::snapshot(dir + L"launcher_account_" + name + L".png", frame, 2); };
    g_settings.nickname.clear();
    g_settings.guest = false;
    page = 3;
    shot(L"ask");
    s_text = "Lucky Luca";
    s_typing = true;
    shot(L"ask_guest");
    v.signing_in = true;
    s_typing = false;
    shot(L"ask_browser");
    v.signing_in = false;
    v.signed_in = true;
    v.who = L"Mattia";
    s_text = "Mattia";
    s_typing = true;
    shot(L"nickname");
    v.nick_error = L"Someone already has this nickname. Try another one.";
    shot(L"nickname_taken");
    v.nick_error.clear();
    s_typing = false;
    v.nick = "Mattia";
    page = 7;
    shot(L"registered");
    v = View();
    g_settings.nickname = s_text = "Lucky Luca";
    g_settings.guest = true;
    shot(L"guest");
    g_settings.nickname = had;
    g_settings.guest = guest;
    s_read = false;
    community::feed(View());
}
