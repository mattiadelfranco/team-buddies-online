// account_page.cpp - see account_page.h.
#include "account_page.h"
#include "launcher/services/community.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/look.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
using community::View;
enum { ID_ACC = 23000, ID_ACC_CARD, ID_ACC_SIGN, ID_ACC_CANCEL, ID_ACC_FIELD, ID_ACC_SAVE, ID_ACC_GUEST, ID_ACC_OUT, ID_ACC_DELETE, ID_ACC_YES, ID_ACC_NO };

std::string s_text;            // the name being typed
bool s_read, s_delete;

void read_name() {             // the box starts with the name there is, or the one Discord knows
    if (s_read) return;
    s_read = true;
    const View v = community::view();
    s_text = v.signed_in ? settings_nickname(v.nick.empty() ? plat::to_utf8(v.who) : v.nick) : g_settings.nickname;
}
bool name_ok() { return settings_nickname(s_text).size() >= 3; }
void save_guest(const AccountApp& a) {
    g_settings.nickname = settings_nickname(s_text);
    g_settings.guest = true;
    a.save();
    ui::type_in(0);
    ui::request_frame();
}
void name_box(const AccountApp& a, Rc r, bool on = true) { // Enter in it is the button beside it
    using namespace ui;
    Field name;
    name.most = NICKNAME_MAX;
    name.alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -_.";
    name.enabled = on;
    name.hint = T(L"Type a name");
    name.left = name.right = 14;
    name.ink = 0xFF1C1406;
    name.hint_ink = 0xFF6E5C36;
    if (!(text_field(ID_ACC_FIELD, r, s_text, name) & ENTERED) || !name_ok()) return;
    const View v = community::view();
    if (!v.signed_in) save_guest(a);
    else if (!v.nick_busy && settings_nickname(s_text) != v.nick) { type_in(0); community::set_nick(settings_nickname(s_text)); }
}
void sign_button(Rc r, bool hero, const View& v) {
    using namespace ui;
    if (v.signing_in) {
        if (button_outlined(ID_ACC_CANCEL, r, T(L"Cancel"))) community::sign_in_cancel();
    } else if (hero ? button_filled(ID_ACC_SIGN, r, T(L"Sign in with Discord")) : button_tonal(ID_ACC_SIGN, r, T(L"Sign in with Discord"))) {
        s_read = false;
        ui::type_in(0);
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
    look::board(c);
    text(T(L"Nickname"), {c.x + 24, c.y + 14, 300, 26}, F_HEAD, col::on_surface);
    text(first ? T(L"Pick the name the other players see. It's yours alone: nobody else can take it.")
               : T(L"The name the other players see, online and on your maps. You can change it once a month."),
         {c.x + 24, c.y + 42, c.w - 48, 22}, F_BODY, col::on_surface_variant);
    const Rc b = {c.x + 24, c.y + 76, 260, 44};
    name_box(a, b, !v.nick_busy);
    const bool changed = settings_nickname(s_text) != v.nick;
    if (button_filled(ID_ACC_SAVE, {b.r() + 12, b.y + 2, 110, 40}, v.nick_busy ? T(L"Saving\u2026") : first ? T(L"Use it") : T(L"Change"), 0,
                      name_ok() && changed && !v.nick_busy)) {
        type_in(0);
        community::set_nick(settings_nickname(s_text));
    }
    text(v.nick_error.empty() ? std::wstring(T(L"3 to 15 letters, digits, spaces, - _ or .")) : v.nick_error, {c.x + 24, c.y + 126, c.w - 48, 20}, F_BODY_SMALL,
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
        text(L"[GUEST]", {r.x, r.y, std::min(gw + 2, r.w), r.h}, f, col::on_surface_variant);
        text(n, {r.x + gw, r.y, std::max(0.0f, r.w - gw), r.h}, f, c);
        return std::min(r.w, gw + text_width(n, f));
    }
    const float w = std::min(text_width(n, f), r.w - 20);
    text(n, {r.x, r.y, w + 1, r.h}, f, c);
    tick(r.x + w + 13, r.y + r.h / 2 + 0.5f, col::success);
    return w + 20;
}

namespace {
// How the others will see the guest whose name is in the box. Nothing while the box is empty: a name that nobody typed
// reads as somebody who is already in
void guest_preview(float x, float y, float w) {
    using namespace ui;
    const std::string name = settings_nickname(s_text);
    if (name.empty()) return;
    const float said = text_width(T(L"The others see you as"), F_BODY_SMALL) + 4;
    text(T(L"The others see you as"), {x, y, said, 20}, F_BODY_SMALL, col::on_surface_variant);
    player_name(name, false, {x + said, y, std::max(0.0f, w - said), 20}, F_LABEL, col::on_surface);
}

// One thing that a way of playing gives, in its card of the question: a dot and its words, on as many lines as they take
const float POINT_INDENT = 18, POINT_GAP = 8;

float point_height(const wchar_t* words, float w) { return ui::text_height(words, F_BODY, w - POINT_INDENT) + POINT_GAP; }

float points_height(std::initializer_list<const wchar_t*> all, float w) {
    float h = 0;
    for (const wchar_t* words : all) h += point_height(words, w);
    return h;
}

void points(std::initializer_list<const wchar_t*> all, float x, float y, float w) {
    using namespace ui;
    for (const wchar_t* words : all) {
        circle(x + 5, y + 11, 3, col::on_surface_variant);
        text(words, {x + POINT_INDENT, y, w - POINT_INDENT, point_height(words, w)}, F_BODY, col::on_surface_variant, A_LEFT, true);
        y += point_height(words, w);
    }
}
} // namespace

bool account_card(Rc r, bool selected) {
    using namespace ui;
    const View v = community::view();
    const AccountKind k = account_kind();
    if (selected) look::use_ground();
    else {
        fill({r.x, r.y, r.w - 12, r.h}, 0x26FFFFFF, 12);
        state_layer({r.x, r.y, r.w - 12, r.h}, ID_ACC_CARD, col::on_surface, 12);
    }
    look::buddy(k == ACC_PLAYER ? 0 : k == ACC_GUEST ? 1 : -1, {r.x + 6, r.y + 4, 40, 46});
    const Rc top = {r.x + 52, r.y + 8, r.w - 62, 20}, low = {top.x, r.y + 28, top.w, 18};
    const u32 ink = col::on_surface, ink2 = col::on_surface_variant;
    if (k == ACC_PLAYER || k == ACC_GUEST) player_name(account_name(), k == ACC_PLAYER, top, F_LABEL, ink);
    else text(k == ACC_NAMELESS ? T(L"Pick a nickname") : T(L"Sign in"), top, F_LABEL, ink);
    text(v.signing_in ? T(L"Go on in your browser") : k == ACC_PLAYER ? T(L"Registered player") : k == ACC_GUEST ? T(L"Guest  \u00B7  Sign in") :
         k == ACC_NAMELESS ? T(L"To play online") : T(L"Or play as a guest"), low, F_BODY_SMALL, ink2);
    look::use_night();
    return clicked(ID_ACC_CARD, r);
}

void account_draw(const AccountApp& a) {
    using namespace ui;
    read_name();
    const View v = community::view();
    const float x = a.page.x, w = a.page.w;
    a.header(T(L"Account"), v.signed_in ? T(L"One account for playing online and for the maps you share.") : T(L"Play with a name that is only yours."));
    if (v.signed_in) {
        nickname_card(a, {x, frame::top(), w, 162}, v);
        const Rc c = {x, frame::top() + 174, w, 96};
        look::board(c);
        text(L"Discord", {c.x + 24, c.y + 14, 300, 26}, F_HEAD, col::on_surface);
        const bool idle = v.job == community::NONE;
        const float dw = text_width(T(L"Delete account"), F_LABEL) + 32, ow = text_width(T(L"Sign out"), F_LABEL) + 48;
        a.fit(TF(L"Signed in as {0}", {v.who}), {c.x + 24, c.y + 46, w - 48 - dw - ow - 20, 22}, F_BODY, col::on_surface);
        if (button_text(ID_ACC_DELETE, {c.r() - 16 - dw, c.y + 36, dw, 40}, T(L"Delete account"), 0, idle)) s_delete = true;
        if (button_tonal(ID_ACC_OUT, {c.r() - 24 - dw - ow, c.y + 36, ow, 40}, T(L"Sign out"), 0, idle)) { s_read = false; community::sign_out(); }
        return;
    }
    const Rc c = {x, frame::top(), w, 178};
    look::board(c);
    text(v.signing_in ? T(L"Go on in your browser") : T(L"Sign in with your Discord account"), {c.x + 24, c.y + 20, c.w - 48, 28}, F_TITLE_LARGE, col::on_surface);
    text(v.signing_in ? T(L"Discord asks whether Team Buddies Online may know your name and email. When it's done, come back here.")
                      : T(L"Pick a nickname nobody else can take, show up as a registered player in the rooms, and share your maps. Your email stays "
                        L"private, and you can delete the account whenever you want."),
         {c.x + 24, c.y + 54, c.w - 48, 50}, F_BODY, col::on_surface_variant, A_LEFT, true);
    sign_button({c.x + 24, c.b() - 60, v.signing_in ? 110.0f : 210.0f, 40}, true, v);
    const Rc g = {x, frame::top() + 190, w, 146};
    look::board(g);
    text(T(L"Guest name"), {g.x + 24, g.y + 14, 300, 26}, F_HEAD, col::on_surface);
    name_box(a, {g.x + 24, g.y + 48, 260, 44});
    if (button_tonal(ID_ACC_GUEST, {g.x + 296, g.y + 50, 90, 40}, T(L"Save"), 0, name_ok() && (!g_settings.guest || settings_nickname(s_text) != g_settings.nickname))) save_guest(a);
    guest_preview(g.x + 24, g.y + 104, g.w - 48);
}

void account_ask(const AccountApp& a) {
    using namespace ui;
    read_name();
    const View v = community::view();
    const float x = a.page.x, w = a.page.w;
    if (v.signed_in) { // no nickname yet
        a.header(T(L"Online"), T(L"One last thing before you play."));
        nickname_card(a, {x, frame::top(), w, 162}, v);
        return;
    }
    // Nobody is in yet, and the page says so. Each card is a way to play: what it gives, then the one thing to do for it
    a.header(T(L"Online"), T(L"You're not signed in yet. Choose how to play: you can change it later from your name, down on the left."));
    const auto with_account = {T(L"A nickname that is yours alone"), T(L"A tick by your name shows the others it's really you"), T(L"You can share your maps")};
    const auto as_guest = {T(L"No account: type a name and play"), T(L"The others see [GUEST] before your name"), T(L"Sharing maps needs an account")};
    const float gap = 16, cw = (w - gap) / 2, inner = cw - 48;
    const float head = 92, button = 44, below = 20;                  // the Buddy and the title; the card's button; under it
    const float name_rows = 12 + 44 + 8 + 20 + 12;                   // the guest's box for the name and how the others see it
    const float said = v.signing_in ? 56 : points_height(with_account, inner);
    const float h = head + std::max(said + 12.0f, points_height(as_guest, inner) + name_rows) + button + below;
    const Rc l = {x, frame::top() + 16, cw, h}, r = {x + cw + gap, frame::top() + 16, cw, h};
    look::board(l);
    look::board(r);
    look::buddy(0, {l.x + 16, l.y + 8, 68, 80});
    look::buddy(1, {r.x + 16, r.y + 8, 68, 80});
    text(v.signing_in ? T(L"Go on in your browser") : T(L"With an account"), {l.x + 92, l.y + 34, l.w - 110, 30}, F_TITLE_LARGE, col::on_surface);
    text(T(L"As a guest"), {r.x + 92, r.y + 34, r.w - 110, 30}, F_TITLE_LARGE, col::on_surface);
    const float ty = l.y + head, by = l.b() - below - button;
    if (v.signing_in) text(T(L"When Discord is done, come back here to pick your nickname."), {l.x + 24, ty, inner, said}, F_BODY, col::on_surface_variant, A_LEFT, true);
    else points(with_account, l.x + 24, ty, inner);
    points(as_guest, r.x + 24, ty, inner);
    sign_button({l.x + 24, by, inner, button}, true, v);
    name_box(a, {r.x + 24, by - 84, inner, 44});
    if (name_ok()) guest_preview(r.x + 24, by - 32, inner);
    else text(T(L"Type at least 3 characters"), {r.x + 24, by - 32, inner, 20}, F_BODY_SMALL, col::on_surface_variant); // why the button is off
    if (button_tonal(ID_ACC_GUEST, {r.x + 24, by, inner, button}, T(L"Play as a guest"), 0, name_ok())) save_guest(a);
}

bool account_modal() { return s_delete; }
void account_dialog(const AccountApp& a) {
    using namespace ui;
    const std::wstring body = T(L"Your nickname, your email and every map you shared are deleted from the server. The maps on this computer stay. This can't be undone.");
    const float pad = 24, dw = 520, nw = dw - 2 * pad, bh = text_height(body, F_BODY, nw), dh = pad + 44 + bh + 24 + 40 + pad;
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2), dw, dh};
    look::scrim();
    look::board(d, 20);
    text(T(L"Delete your account?"), {d.x + pad, d.y + pad, nw, 30}, F_TITLE_LARGE, col::on_surface);
    text(body, {d.x + pad, d.y + pad + 44, nw, bh}, F_BODY, col::on_surface_variant, A_LEFT, true);
    const float by = d.b() - pad - 40;
    if (button_filled(ID_ACC_YES, {d.r() - pad - 130, by, 130, 40}, T(L"Delete it all"))) { s_delete = s_read = false; community::delete_account(); request_frame(); }
    if (button_text(ID_ACC_NO, {d.r() - pad - 130 - 8 - 90, by, 90, 40}, T(L"Cancel")) || in.escape) { s_delete = false; request_frame(); }
}

void account_leave() { s_read = false; }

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
    ui::type_in(ID_ACC_FIELD);
    shot(L"ask_guest");
    ui::pad_in_use(true); // chosen with a controller: the on-screen keyboard
    ui::select(ID_ACC_FIELD);
    ui::move(ui::MV_CHOOSE);
    ui::snapshot(dir + L"launcher_keyboard_name.png", frame, 3);
    ui::mouse_in_use();
    v.signing_in = true;
    ui::type_in(0);
    shot(L"ask_browser");
    v.signing_in = false;
    v.signed_in = true;
    v.who = L"Mattia";
    s_text = "Mattia";
    ui::type_in(ID_ACC_FIELD);
    shot(L"nickname");
    v.nick_error = L"Someone already has this nickname. Try another one.";
    shot(L"nickname_taken");
    v.nick_error.clear();
    ui::type_in(0);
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
