// community_page.cpp - see community_page.h.
#include "community_page.h"
#include "launcher/services/community.h"
#include "launcher/services/map_needs.h"
#include "launcher/ui/look.h"
#include "launcher/ui/plat.h"
#include "shared/tbmap.h"
#include "launcher/ui/words.h"
#include <algorithm>
#include <cmath>
#include <cwchar>

namespace {
using community::Entry;
using community::Mine;
using community::View;

enum { ID_CM = 20000, ID_CM_TAB, ID_CM_SEARCH, ID_CM_MODE, ID_CM_SORT, ID_CM_MORE, ID_CM_AGAIN, ID_CM_BACK, ID_CM_GET, ID_CM_REPORT,
       ID_CM_SIGN, ID_CM_NO, ID_CM_YES, ID_CM_WHY, ID_CM_BAR, ID_CM_CLEAR, ID_CM_GRAPHICS, ID_CM_MAKE, ID_CM_MINE,
       ID_CM_ROW = 21000 }; // + 4 * row: its button, a second one, the row

// the choices of the battle type's list: 0 all of them, then each of tbmap::BATTLE_TYPES
const int MODE_CHOICES = 1 + tbmap::BATTLE_TYPE_COUNT;
std::string mode_key(int choice) { return choice ? tbmap::BATTLE_TYPES[choice - 1].key : ""; }
std::vector<std::wstring> mode_names() {
    std::vector<std::wstring> names = {T(L"All modes")};
    for (const tbmap::BattleType& type : tbmap::BATTLE_TYPES) names.push_back(said(type.title));
    return names;
}
const std::vector<const wchar_t*> kGraphics = {N_(L"All graphics"), N_(L"SD graphics"), N_(L"HD graphics")};
const char* const kGraphicsKeys[] = {"", "sd", "hd"};
const std::vector<const wchar_t*> kSorts = {N_(L"Newest"), N_(L"Most downloaded")};
const std::vector<const wchar_t*> kReasons = {N_(L"It doesn't work"), N_(L"It uses someone else's pictures or music"), N_(L"It's offensive"), N_(L"Something else")};
const char* const kReasonKeys[] = {"broken", "copyright", "offensive", "other"};

int s_tab;                     // 0 Get maps, 1 Downloaded, 2 Share yours
std::string s_share;           // the map whose Share was pressed in Maps, until its question can be asked
std::string s_open;            // the map whose page is open, by the server's id; "" the list
std::string s_text;            // the search box
bool s_typing;
bool s_here;                   // the page was drawn since it was opened
community::Ask s_asked;
float s_scroll, s_mine_scroll, s_got_scroll;
enum Dialog { D_NONE, D_REPORT, D_REPLACE, D_WITHDRAW, D_REMOVE };
Dialog s_dialog;               // the page's own questions (a level ready to be sent, or checked, asks by itself)
int s_reason;
std::string s_about;           // what the question is about: a map's id
std::wstring s_about_file;     // D_REMOVE: its file in maps/
std::wstring s_about_name;

void search(const std::string& mode, const char* graphics, bool popular) {
    s_asked.text = s_text;
    s_asked.mode = mode;
    s_asked.graphics = graphics;
    s_asked.popular = popular;
    s_scroll = 0;
    community::list(s_asked);
}

std::wstring modes(const CommunityApp& a, const Entry& e) {
    std::wstring s;
    for (const tbmap::BattleType& type : tbmap::BATTLE_TYPES)
        if (std::find(e.modes.begin(), e.modes.end(), type.key) != e.modes.end()) s += (s.empty() ? L"" : L", ") + said(type.title);
    return s.empty() && e.base >= 0 ? a.base_type(e.base) : s;
}
std::wstring count(int n, const wchar_t* one, const wchar_t* more) { return std::to_wstring(n) + (n == 1 ? one : more); }
std::wstring size_of(long long n) {
    wchar_t b[32];
    if (n < 1 << 20) swprintf(b, 32, L"%lld KB", (n + 1023) / 1024);
    else swprintf(b, 32, L"%.1f MB", (double)n / 1048576.0);
    return b;
}
const CommunityMap* local(const CommunityApp& a, const std::string& key) {
    for (const CommunityMap& m : a.maps) if (m.id == key) return &m;
    return nullptr;
}

// what the button of a map of the catalogue does
enum Act { A_GET, A_PLAY, A_UPDATE };
Act act_of(const CommunityApp& a, const Entry& e) {
    if (!local(a, e.key)) return A_GET;
    const std::string g = community::got(e.key);
    return g.empty() || g == e.package || e.barred ? A_PLAY : A_UPDATE; // one that was got before still plays
}
void act(const CommunityApp& a, const Entry& e, Act what) {
    if (what == A_PLAY) a.play(e.key);
    else community::get(e, L"");
}
// why it can't be got here, or "": in a line, and with what to do
std::wstring barred_line(const Entry& e) {
    if (e.barred == community::BY_AUTHOR) return T(L"Made with 0.19: its author has to update it");
    if (e.barred != community::BY_VERSION) return L"";
    const std::wstring needs = map_needs::in_words(e.needs);
    return needs.empty() ? T(L"It needs a newer version") : TF(L"It needs version {0}", {needs});
}
std::wstring barred_note(const Entry& e) {
    if (e.barred == community::BY_AUTHOR) return T(L"This map was made with 0.19. You can get it here as soon as its author updates it for 0.20.");
    const std::wstring needs = map_needs::in_words(e.needs);
    return needs.empty() ? T(L"This map uses something that your version doesn't have yet. Update the game to play it.")
                         : TF(L"This map uses something that your version doesn't have yet. Update the game to {0} to play it.", {needs});
}
void bar(Rc r, const View& v) {
    using namespace ui;
    const float share = v.total > 0 ? (float)std::min(1.0, (double)v.done / (double)v.total) : 0;
    look::bar(r, 0, share);
    request_frame();
}
// the button, or how far the map's download is; r: its right end and middle line
float act_button(const CommunityApp& a, const View& v, const Entry& e, int id, Rc r, bool big) {
    using namespace ui;
    if (v.job == community::GETTING && v.job_key == e.key) {
        const Rc b = {r.r() - 104, r.y, 104, r.h};
        text(T(L"Getting it"), {b.x, b.y + b.h / 2 - 18, b.w, 18}, F_BODY_SMALL, col::on_surface_variant);
        bar({b.x, b.y + b.h / 2 + 6, b.w, 4}, v);
        return b.w;
    }
    const Act what = act_of(a, e);
    if (what == A_GET && e.barred == community::BY_AUTHOR) return 0; // nothing that the player can do: the line and the note say why
    if (what == A_GET && e.barred == community::BY_VERSION) {
        const wchar_t* label = T(L"Update to play it");
        const float w = text_width(label, F_LABEL) + 26 + 48;
        if (button_tonal(id, {big ? r.x : r.r() - w, r.y, w, r.h}, label, ic::sync)) a.update_game();
        return w;
    }
    const wchar_t* label = what == A_PLAY ? T(L"Play") : what == A_UPDATE ? T(L"Update") : big ? T(L"Get this map") : T(L"Get");
    const wchar_t glyph = what == A_PLAY ? ic::play : ic::download;
    const float w = text_width(label, F_LABEL) + 26 + 48;
    const Rc b = {big ? r.x : r.r() - w, r.y, w, r.h};
    const bool on = what == A_PLAY ? a.can_play : v.job == community::NONE;
    if (what == A_UPDATE || big ? button_filled(id, b, label, glyph, on) : button_tonal(id, b, label, glyph, on)) act(a, e, what);
    return w;
}

void head(float x, float y, wchar_t glyph, const std::wstring& s) {
    ui::icon(glyph, {x, y, 24, 24}, col::on_surface, F_ICON_LARGE);
    ui::text(s, {x + 32, y, 500, 24}, F_HEAD, col::on_surface);
}

void picture(const CommunityApp& a, Rc r, int base, const std::string& id, const std::wstring& name) {
    using namespace ui;
    if (a.pictures(r, base, id, 8)) return;
    fill(r, col::surface_high, 8);
    text(name.substr(0, 1), r, F_TITLE_LARGE, col::on_surface_variant, A_CENTER);
}

// a card in the middle of the page: what there is to say instead of a list
void nothing(Rc r, const std::wstring& title, const std::wstring& sub) {
    using namespace ui;
    look::board(r);
    text(title, {r.x, r.y + 20, r.w, 26}, F_HEAD, col::on_surface, A_CENTER);
    text(sub, {r.x + 24, r.y + 50, r.w - 48, 44}, F_BODY, col::on_surface_variant, A_CENTER, true);
    look::use_ground();
}

void note(Rc r, const std::wstring& s) {
    using namespace ui;
    look::board(r, 12);
    icon(ic::info, {r.x + 16, r.y, 20, r.h - 5}, col::tertiary);
    text(s, {r.x + 48, r.y, r.w - 60, r.h - 5}, F_BODY_SMALL, col::on_surface);
    look::use_ground();
}

void chip(float right, float mid, const std::wstring& s, u32 back, u32 ink, float& w) {
    using namespace ui;
    w = text_width(s, F_LABEL_SMALL) + 20;
    fill({right - w, mid - 12, w, 24}, back, 12);
    text(s, {right - w, mid - 12, w, 24}, F_LABEL_SMALL, ink, A_CENTER);
}
// what the map was drawn for: SD, the game's own graphics, or HD; returns its width
float graphics_chip(float right, float mid, bool hd) {
    float w = 0;
    if (hd) chip(right, mid, L"HD", col::tertiary_container, col::on_tertiary_container, w);
    else chip(right, mid, L"SD", col::surface_highest, col::on_surface_variant, w);
    return w;
}

void explore(const CommunityApp& a, const View& v) {
    using namespace ui;
    const float x = a.page.x, w = a.page.w, bottom = a.page.b();
    float y = 122;
    if (const int waiting = community::waiting_for_update()) { // the player's own: they are updated in Share yours
        const std::wstring says = waiting == 1 ? T(L"One of your maps can't be downloaded with 0.20 until you update it.")
                                               : TF(L"{0} of your maps can't be downloaded with 0.20 until you update them.", {std::to_wstring(waiting)});
        note({x, y, w, 49}, says);
        look::use_board();
        const wchar_t* label = T(L"See your maps");
        const float bw = text_width(label, F_LABEL) + 32;
        if (button_text(ID_CM_MINE, {x + w - bw - 12, y + 4, bw, 36}, label)) { s_tab = 2; community::refresh_mine(); request_frame(); }
        look::use_ground();
        y += 60;
    }
    int mode = 0, graphics = 0, sort = s_asked.popular ? 1 : 0;
    for (int i = 0; i < MODE_CHOICES; i++) if (s_asked.mode == mode_key(i)) mode = i;
    for (int i = 0; i < 3; i++) if (s_asked.graphics == kGraphicsKeys[i]) graphics = i;
    const float sort_w = 172, mode_w = 136, graphics_w = 140;
    const Rc box = {x, y, w - sort_w - mode_w - graphics_w - 36, 44};
    const auto again = [&] { search(mode_key(mode), kGraphicsKeys[graphics], sort == 1); };
    if (clicked(ID_CM_SEARCH, box)) { s_typing = true; request_frame(); } // the next frame has the keys come here
    else if (in.pressed && !hovered(box)) s_typing = false;
    look::use_board();
    look::field(box, s_typing);
    const bool typed = !s_text.empty() || s_typing;
    icon(ic::search, {box.x + 10, box.y, 24, box.h}, col::on_surface_variant);
    text(typed ? plat::from_utf8(s_text) + (s_typing ? L"|" : L"") : T(L"Name or author"), {box.x + 40, box.y, box.w - 40 - (s_text.empty() ? 8 : 44), box.h}, F_BODY,
         typed ? col::on_surface : col::on_surface_variant);
    if (!s_text.empty() && icon_button(ID_CM_CLEAR, {box.r() - 44, box.y, 44, 44}, ic::close)) {
        s_text.clear();
        again();
    }
    if (dropdown(ID_CM_MODE, {box.r() + 12, y, mode_w, 44}, mode_names(), mode)) again();
    if (dropdown(ID_CM_GRAPHICS, {box.r() + 24 + mode_w, y, graphics_w, 44}, TV(kGraphics), graphics)) again();
    if (dropdown(ID_CM_SORT, {box.r() + 36 + mode_w + graphics_w, y, sort_w, 44}, TV(kSorts), sort)) again();
    y += 58;
    look::use_ground();
    if (v.maps.empty()) {
        const Rc r = {x, y, w, 110};
        if (!v.error.empty()) {
            nothing(r, T(L"No maps to show"), v.error);
            if (button_tonal(ID_CM_AGAIN, {x + w / 2 - 70, y + 124, 140, 40}, T(L"Try again"), ic::sync)) community::list(s_asked);
        } else if (v.loading || !v.asked) text(T(L"Asking the maps server\u2026"), {x, y, w, 40}, F_BODY, col::on_surface_variant);
        else if (s_asked.text.empty() && s_asked.mode.empty() && s_asked.graphics.empty()) nothing(r, T(L"No maps yet"), T(L"Be the first: send one of yours from Share yours."));
        else nothing(r, T(L"No map like that"), T(L"Try another name, all modes or all graphics."));
        return;
    }
    const Rc view = {x, y, w, bottom - y - 12};
    const float row_h = 88, total = row_h * (float)v.maps.size() + (v.more ? 52 : 0);
    if (hovered(view)) s_scroll -= in.wheel * 60;
    s_scroll = std::clamp(s_scroll, 0.0f, std::max(0.0f, total - view.h));
    push_clip(view);
    for (size_t i = 0; i < v.maps.size(); i++) {
        const Entry& e = v.maps[i];
        const Rc r = {x, view.y + row_h * (float)i - s_scroll, w, row_h - 8};
        if (r.b() < view.y || r.y > view.b()) continue;
        const int id = ID_CM_ROW + 4 * (int)i;
        look::board(r);
        const float bw = act_button(a, v, e, id, {r.r() - 176, r.y + 20, 160, 40}, false);
        const Rc open = {r.x, r.y, r.w - bw - 28, r.h}; // the rest of the row opens the map's page
        state_layer(open, id + 2, col::on_surface, 12);
        const float ph = r.h - 20, tx = r.x + 12 + ph * 4 / 3 + 18, tw = open.r() - tx - 8 - graphics_chip(open.r() - 4, r.y + r.h / 2 - 2, e.hd);
        const bool here = local(a, e.key) != nullptr;
        picture(a, {r.x + 12, r.y + 10, ph * 4 / 3, ph}, e.base, here ? e.key : "", e.name);
        a.fit(e.name, {tx, r.y + 5, tw, 24}, F_TITLE, col::on_surface);
        a.fit(modes(a, e) + T(L"  \u00B7  by ") + e.author, {tx, r.y + 29, tw, 19}, F_BODY_SMALL, col::on_surface_variant);
        const std::wstring about = (e.base >= 0 ? TF(L"Based on {0}", {a.map_name(e.base)}) + L"  \u00B7  " : L"") + count(e.downloads, T(L" download"), T(L" downloads"));
        const bool barred = e.barred && !here;
        a.fit(barred ? barred_line(e) : about, {tx, r.y + 48, tw, 19}, F_BODY_SMALL, barred ? col::on_surface : col::on_surface_variant);
        if (hovered(view) && clicked(id + 2, open)) { s_open = e.id; s_typing = false; request_frame(); }
    }
    look::use_ground();
    if (v.more && button_text(ID_CM_MORE, {x + w / 2 - 80, view.y + row_h * (float)v.maps.size() - s_scroll, 160, 40}, v.loading ? T(L"Asking\u2026") : T(L"Show more"), 0, !v.loading))
        community::list_more();
    pop_clip();
}

void map_page(const CommunityApp& a, const View& v, const Entry& e) {
    using namespace ui;
    const float x = a.page.x, w = a.page.w;
    if (button_text(ID_CM_BACK, {x - 16, 32, 200, 36}, T(L"Back to the maps"), ic::back) || in.escape) { s_open.clear(); request_frame(); return; }
    const CommunityMap* here = local(a, e.key);
    const float pw = 320, ph = 240, tx = x + pw + 28, tw = w - pw - 28;
    fill({x - 3, 81, pw + 6, ph + 6}, kInk, 11);
    look::use_board();
    picture(a, {x, 84, pw, ph}, e.base, here ? e.key : "", e.name);
    if (!here && e.base >= 0) { // its own is made when it is put together
        const Rc c = {x + 8, 84 + ph - 34, pw - 16, 26};
        fill(c, col::surface, 8);
        a.fit(T(L"The game's map it is based on"), {c.x + 10, c.y + 4, c.w - 20, 18}, F_LABEL_SMALL, col::on_surface);
    }
    look::use_ground();
    float y = 80;
    const float nh = std::min(text_height(e.name, F_HEADLINE, tw), 88.0f);
    a.fit(e.name, {tx, y, tw, nh}, F_HEADLINE, col::on_surface);
    y += nh + 2;
    a.fit(TF(L"by {0}  \u00B7  version {1}", {e.author, std::to_wstring(e.version)}) + (e.date.empty() ? L"" : L"  \u00B7  " + plat::from_utf8(e.date)), {tx, y, tw, 22}, F_BODY, col::on_surface_variant);
    y += 34;
    const float cw = graphics_chip(tx + text_width(e.hd ? L"HD" : L"SD", F_LABEL_SMALL) + 20, y + 10, e.hd);
    a.fit(e.hd ? T(L"Made for the HD graphics. It plays without them too.") : T(L"Made for the original graphics"), {tx + cw + 8, y, tw - cw - 8, 20}, F_BODY_SMALL, col::on_surface);
    y += 26;
    const std::wstring size = size_of(e.media_size + e.recipe_size) + L"  \u00B7  " + count(e.downloads, T(L" download"), T(L" downloads"));
    const auto fact = [&](wchar_t glyph, const std::wstring& s) {
        icon(glyph, {tx, y, 20, 20}, col::on_surface);
        a.fit(s, {tx + 28, y, tw - 28, 20}, F_BODY_SMALL, col::on_surface);
        y += 23;
    };
    fact(ic::battle, modes(a, e));
    if (e.base >= 0) fact(ic::map, TF(L"Based on {0}", {a.map_name(e.base)}));
    if (e.media_size) fact(ic::image, T(L"Has its own pictures or music"));
    fact(ic::download, size);
    if (e.barred == community::BY_AUTHOR) fact(ic::info, T(L"Only for 0.19, for now"));
    else if (!e.needs.empty()) fact(ic::info, TF(L"Works from version {0}", {e.barred ? map_needs::in_words(e.needs) : map_needs::release_in_words(e.needs)}));
    y = std::max(y + 14, 284.0f);
    const float bw = act_button(a, v, e, ID_CM_GET, {tx, y, tw, 40}, true);
    const bool getting = v.job == community::GETTING && v.job_key == e.key;
    if (button_text(ID_CM_REPORT, {getting ? tx : bw ? tx + bw + 8 : tx - 16, y, 90, 40}, T(L"Report"))) {
        s_dialog = D_REPORT;
        s_reason = 0;
        s_about = e.id;
        s_about_name = e.name;
    }
    y = std::max(y + 40 + 20, 344.0f);
    if (e.barred && !here) { note({x, y, w, 44}, barred_note(e)); y += 56; }
    else if (here && community::got(e.key).empty() && !here->host) {
        note({x, y, w, 44}, T(L"You have a map of your own with this id. Play starts yours."));
        if (button_text(ID_CM_ROW - 1, {x + w - 170, y + 4, 160, 36}, T(L"Get this one"), 0, v.job == community::NONE)) { s_dialog = D_REPLACE; s_about = e.id; s_about_name = e.name; }
        y += 56;
    }
    const std::wstring says = e.description.empty() ? T(L"The author wrote nothing about it.") : e.description;
    const Rc c = {x, y, w, std::min(a.page.b() - y - 16, text_height(says, F_BODY, w - 40) + 60)};
    look::board(c);
    head(c.x + 18, c.y + 12, ic::chat, T(L"What the author says"));
    a.fit(says, {c.x + 20, c.y + 42, c.w - 40, c.h - 56}, F_BODY, col::on_surface);
}

// the maps got from here, on this computer: played, updated when the list has a newer one, removed
void downloaded(const CommunityApp& a, const View& v) {
    using namespace ui;
    const float x = a.page.x, w = a.page.w, y = 122;
    std::vector<const CommunityMap*> rows;
    for (const CommunityMap& m : a.maps) if (!community::got(m.id).empty()) rows.push_back(&m);
    if (rows.empty()) {
        nothing({x, y, w, 110}, T(L"Nothing downloaded yet"), T(L"The maps you get from the Community show here, ready to play."));
        if (button_tonal(ID_CM_MAKE, {x + w / 2 - 80, y + 124, 160, 40}, T(L"Get maps"), ic::download)) { s_tab = 0; request_frame(); }
        return;
    }
    const Rc view = {x, y, w, a.page.b() - y - 12};
    const float row_h = 88;
    if (hovered(view)) s_got_scroll -= in.wheel * 60;
    s_got_scroll = std::clamp(s_got_scroll, 0.0f, std::max(0.0f, row_h * (float)rows.size() - view.h));
    push_clip(view);
    for (size_t i = 0; i < rows.size(); i++) {
        const CommunityMap& m = *rows[i];
        const Rc r = {x, view.y + row_h * (float)i - s_got_scroll, w, row_h - 8};
        if (r.b() < view.y || r.y > view.b()) continue;
        const int id = ID_CM_ROW + 4 * (int)i;
        look::board(r);
        const float by = r.y + (r.h - 4 - 40) / 2;
        float right = r.r() - 12 - 40;
        if (icon_button(id + 1, {right, by, 40, 40}, ic::remove)) { s_dialog = D_REMOVE; s_about_file = m.file; s_about_name = m.name; }
        right -= 6;
        const auto e = std::find_if(v.maps.begin(), v.maps.end(), [&](const Entry& o) { return o.key == m.id; });
        if (e != v.maps.end() && act_of(a, *e) == A_UPDATE) right -= act_button(a, v, *e, id + 2, {right - 160, by, 160, 40}, false) + 8;
        if (button_tonal(id, {right - 104, by, 104, 40}, T(L"Play"), ic::play, a.can_play)) a.play(m.id);
        right -= 104 + 10;
        const float ph = r.h - 20, tx = r.x + 12 + ph * 4 / 3 + 18, tw = right - tx;
        picture(a, {r.x + 12, r.y + 8, ph * 4 / 3, ph}, m.base, m.id, m.name);
        a.fit(m.name, {tx, r.y + 14, tw, 24}, F_TITLE, col::on_surface);
        a.fit(m.detail, {tx, r.y + 40, tw, 20}, F_BODY_SMALL, col::on_surface_variant);
    }
    pop_clip();
    look::use_ground();
}

void my_maps(const CommunityApp& a, const View& v) {
    using namespace ui;
    const float x = a.page.x, w = a.page.w;
    float y = 122;
    if (!v.signed_in || (v.mine.empty() && !v.mine_loading)) { // how it goes, until one was sent
        static const struct { wchar_t glyph; const wchar_t *title, *sub; } k_steps[] = {{ic::edit, N_(L"1. Make it"), N_(L"In Maps, or bring a file.")},
            {ic::upload, N_(L"2. Send it"), N_(L"From this page.")}, {ic::check, N_(L"3. It's checked"), N_(L"Then everyone can get it.")}};
        look::board({x, y, w, 76});
        for (int i = 0; i < 3; i++) {
            const float sx = x + 20 + (float)i * (w - 24) / 3;
            icon(k_steps[i].glyph, {sx, y + 12, 28, 46}, col::on_surface, F_ICON_LARGE);
            text(T(k_steps[i].title), {sx + 40, y + 12, (w - 24) / 3 - 44, 22}, F_BUTTON, col::on_surface);
            text(T(k_steps[i].sub), {sx + 40, y + 35, (w - 24) / 3 - 44, 20}, F_BODY_SMALL, col::on_surface_variant);
        }
        look::use_ground();
        y += 88;
    }
    if (!v.signed_in) {
        const std::wstring says = v.signing_in ? T(L"Discord asks whether Team Buddies Online may know your name and email. When it's done, come back here.")
            : T(L"With your Discord account, in your browser. Players see your nickname on your maps, or your Discord name until you pick one.\n\n"
              L"Your email is only for writing to you about them: nobody else sees it, and you can delete the account whenever you want. Getting and playing maps needs no account.");
        const float sh = text_height(says, F_BODY, w - 48);
        const Rc c = {x, y, w, sh + 54 + 76};
        look::board(c);
        text(v.signing_in ? T(L"Go on in your browser") : T(L"Sign in to share your maps"), {c.x + 24, c.y + 20, c.w - 48, 28}, F_TITLE_LARGE, col::on_surface);
        text(says, {c.x + 24, c.y + 54, c.w - 48, sh + 1}, F_BODY, col::on_surface_variant, A_LEFT, true);
        const Rc b = {c.x + 24, c.b() - 62, 210, 40};
        if (v.signing_in) { if (button_text(ID_CM_SIGN, {b.x - 12, b.y, 100, 40}, T(L"Cancel"))) community::sign_in_cancel(); }
        else if (button_filled(ID_CM_SIGN, b, T(L"Sign in with Discord"))) community::sign_in();
        return;
    }
    const bool idle = v.job == community::NONE;
    if (!s_share.empty() && !v.mine_loading) { // signed in, and what was sent is known: as its button would do
        const bool waits = std::any_of(v.mine.begin(), v.mine.end(), [](const Mine& m) { return m.key == s_share && !m.withdrawn && m.state == "pending"; });
        const CommunityMap* m = local(a, s_share);
        if (m && !waits && idle && v.mine_error.empty()) community::share_make(m->file, m->name);
        s_share.clear();
    }
    if (!v.mine_error.empty()) {
        note({x, y, w, 44}, v.mine_error);
        if (button_text(ID_CM_AGAIN, {x + w - 120, y + 4, 110, 36}, T(L"Try again"), 0, !v.mine_loading)) community::refresh_mine();
        y += 56;
    }
    // what was shared, the newest first, then the levels on this machine that were not
    struct Row { const Mine* mine; const CommunityMap* map; };
    std::vector<Row> rows;
    for (const Mine& m : v.mine) rows.push_back({&m, local(a, m.key)});
    for (const CommunityMap& m : a.maps) {
        const bool shared = std::any_of(v.mine.begin(), v.mine.end(), [&](const Mine& o) { return o.key == m.id; });
        if (!shared && !m.host && community::got(m.id).empty()) rows.push_back({nullptr, &m});
    }
    if (rows.empty()) {
        if (v.mine_loading) text(T(L"Asking the maps server\u2026"), {x, y, w, 40}, F_BODY, col::on_surface_variant);
        else {
            nothing({x, y, w, 110}, T(L"No maps to share yet"), T(L"The ones you make in Maps show here, ready to be sent."));
            if (button_tonal(ID_CM_MAKE, {x + w / 2 - 80, y + 124, 160, 40}, T(L"Go to Maps"), ic::map)) a.make();
        }
        return;
    }
    const Rc view = {x, y, w, a.page.b() - y - 12};
    const float row_h = 88, head_h = 36;
    const size_t sent = v.mine.size();
    const float heads = (sent ? head_h : 0) + (rows.size() > sent ? head_h : 0);
    if (hovered(view)) s_mine_scroll -= in.wheel * 60;
    s_mine_scroll = std::clamp(s_mine_scroll, 0.0f, std::max(0.0f, heads + row_h * (float)rows.size() - view.h));
    push_clip(view);
    float at = view.y - s_mine_scroll;
    for (size_t i = 0; i < rows.size(); i++) {
        const Row& o = rows[i];
        if (i == 0 || i == sent) {
            look::use_ground();
            head(x, at + 3, i < sent ? ic::globe : ic::upload, i < sent ? T(L"Sent") : T(L"Not sent yet"));
            at += head_h;
        }
        const Rc r = {x, at, w, row_h - 8};
        at += row_h;
        if (r.b() < view.y || r.y > view.b()) continue;
        const int id = ID_CM_ROW + 4 * (int)i;
        const std::wstring name = o.mine && !o.mine->name.empty() ? o.mine->name : o.map ? o.map->name : L"";
        look::board(r);
        float right = r.r() - 16;
        const float mid = r.y + r.h / 2;
        const std::string state = o.mine ? o.mine->withdrawn ? "withdrawn" : o.mine->state : "";
        std::wstring detail = o.map ? o.map->detail : T(L"Not on this computer");
        const bool to_update = o.mine && o.mine->to_update();
        const bool sending = v.job == community::SENDING && o.map && v.job_key == o.map->id;
        if (sending) {
            text(T(L"Sending"), {right - 120, mid - 18, 120, 18}, F_BODY_SMALL, col::on_surface_variant);
            bar({right - 120, mid + 6, 120, 4}, v);
            right -= 132;
        } else {
            if (o.mine && state != "withdrawn" && state != "revoked" && (o.mine->published || state == "pending")) {
                const float tw = text_width(T(L"Take down"), F_LABEL) + 32;
                right -= tw;
                if (button_text(id + 1, {right, mid - 20, tw, 40}, T(L"Take down"), 0, idle)) { s_dialog = D_WITHDRAW; s_about = o.mine->id; s_about_name = name; }
                right -= 4;
            }
            if (to_update) { // the map's file may be elsewhere: it is looked for
                const wchar_t* label = T(L"Update for 0.20");
                const float bw = text_width(label, F_BUTTON) + 66;
                right -= bw;
                if (button_filled(id, {right, mid - 20, bw, 40}, label, ic::sync, idle)) community::update_make(*o.mine);
                right -= 10;
            } else if (o.map) {
                const wchar_t* label = !o.mine ? T(L"Share") : state == "rejected" || state == "withdrawn" ? T(L"Send again") : T(L"Send update");
                const float bw = text_width(label, F_BUTTON) + 66;
                right -= bw;
                const Rc b = {right, mid - 20, bw, 40};
                const bool on = idle && state != "pending";
                if (o.mine ? button_tonal(id, b, label, ic::upload, on) : button_filled(id, b, label, ic::upload, on)) community::share_make(o.map->file, o.map->name);
                right -= 10;
            }
        }
        if (o.mine) {
            float cw = 0;
            if (state == "pending") chip(right, mid, T(L"Being checked"), col::tertiary_container, col::on_tertiary_container, cw);
            else if (state == "approved" && to_update) chip(right, mid, T(L"Only for 0.19"), col::tertiary_container, col::on_tertiary_container, cw);
            else if (state == "approved") chip(right, mid, T(L"Published"), 0xFFD9EFB4, col::success, cw);
            else if (state == "rejected") chip(right, mid, T(L"Not accepted"), col::error_container, col::on_error_container, cw);
            else if (state == "revoked") chip(right, mid, T(L"Taken down"), col::error_container, col::on_error_container, cw);
            else chip(right, mid, T(L"Not shared"), col::surface_highest, col::on_surface_variant, cw);
            right -= cw + 10;
            detail = TF(L"Version {0}", {std::to_wstring(o.mine->version)}) + (o.mine->hd ? L"  \u00B7  HD" : L"  \u00B7  SD") + L"  \u00B7  " + count(o.mine->downloads, T(L" download"), T(L" downloads"));
            if (state == "pending" && o.mine->published) detail += T(L"  \u00B7  the version before stays up");
            if (to_update) detail = T(L"Who has 0.20 can't download it yet");
            if ((state == "rejected" || state == "revoked") && !o.mine->reason.empty()) detail = o.mine->reason;
        }
        const float ph = r.h - 20, tx = r.x + 12 + ph * 4 / 3 + 18, tw = right - tx - 4;
        picture(a, {r.x + 12, r.y + 10, ph * 4 / 3, ph}, o.map ? o.map->base : o.mine->base, o.map ? o.map->id : "", name);
        const float th = to_update || state == "rejected" || state == "revoked" ? 38.0f : 20.0f; // two lines
        a.fit(name, {tx, r.y + (th > 20 ? 5 : 14), tw, 24}, F_TITLE, col::on_surface);
        a.fit(detail, {tx, r.y + (th > 20 ? 29 : 40), tw, th}, F_BODY_SMALL, col::on_surface_variant);
    }
    pop_clip();
}

// a question over the page; 1 yes, -1 no, 0 not yet
int question(const std::wstring& title, const std::wstring& body, const std::wstring& yes, const std::wstring& no, float more = 0, float* more_y = nullptr) {
    using namespace ui;
    const float pad = 24, dw = 520, nw = dw - 2 * pad, bh = text_height(body, F_BODY, nw), dh = pad + 30 + 14 + bh + more + 24 + 40 + pad;
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2), dw, dh};
    look::scrim();
    look::board(d, 20);
    text(title, {d.x + pad, d.y + pad, nw, 30}, F_TITLE_LARGE, col::on_surface);
    text(body, {d.x + pad, d.y + pad + 44, nw, bh}, F_BODY, col::on_surface_variant, A_LEFT, true);
    if (more_y) *more_y = d.y + pad + 44 + bh + 8;
    const float yw = text_width(yes, F_LABEL) + 48, cw = text_width(no, F_LABEL) + 32, by = d.b() - pad - 40;
    const bool y = !yes.empty() && button_filled(ID_CM_YES, {d.r() - pad - yw, by, yw, 40}, yes);
    const bool n = button_text(ID_CM_NO, {d.r() - pad - (yes.empty() ? 0 : yw + 8) - cw, by, cw, 40}, no) || in.escape;
    return y ? 1 : n ? -1 : 0;
}
} // namespace

void community_draw(const CommunityApp& a) {
    using namespace ui;
    community::check_revoked();
    View v = community::view();
    if (!s_here) { // opened now: a map may have been approved, or taken down, since the last time
        s_here = true;
        community::list(s_asked);
        if (s_tab == 2) community::refresh_mine();
        v = community::view();
    }
    if (!s_open.empty()) {
        const auto e = std::find_if(v.maps.begin(), v.maps.end(), [](const Entry& x) { return x.id == s_open; });
        if (e != v.maps.end()) { map_page(a, v, *e); return; }
        s_open.clear();
    }
    a.header(T(L"Community"), s_tab == 2 ? T(L"Send the maps you made to everyone.") : s_tab ? T(L"The maps you got from here.") : T(L"Maps other players made, all checked."));
    const std::vector<std::wstring> tabs = {T(L"Get maps"), T(L"Downloaded"), T(L"Share yours")};
    const float tw = segmented_width(tabs);
    if (segmented(ID_CM_TAB, {a.page.r() - tw, 72, tw, 40}, tabs, s_tab)) {
        s_typing = false;
        if (s_tab == 2) community::refresh_mine();
        else community::list(s_asked);
        request_frame();
    }
    if (s_tab == 2) my_maps(a, v);
    else if (s_tab) downloaded(a, v);
    else explore(a, v);
}

void community_open(const std::string& share) {
    s_open.clear();
    s_share = share;
    s_tab = share.empty() ? 0 : 2;
    s_here = false;
}

bool community_modal() {
    if (s_dialog != D_NONE) return true;
    const View v = community::view();
    return v.share_ready || v.review_ready;
}

void community_dialog(const CommunityApp& a) {
    using namespace ui;
    const View v = community::view();
    if (v.review_ready) { // who approves dropped a file from the panel on the window
        const community::Review& r = v.review;
        const std::wstring what = r.name.empty() ? L"" : r.name + T(L" by ") + r.author + L"\n\n";
        const std::wstring anew = TF(L"It still needs the disc. The same map without it is in {0}: add that file to it in the panel.", {r.made_anew});
        const int say = question(!r.made_anew.empty() ? T(L"Made anew without the disc") : r.problem.empty() ? T(L"Nothing wrong found") : T(L"Don't approve this map"),
                                 what + (!r.made_anew.empty() ? anew : r.problem.empty() ? T(L"It holds no data of the game's disc, only what its author made. Play it, and look at its pictures and listen to its music "
                                                             L"in the panel, before you approve it.") : r.problem),
                                 r.playable ? T(L"Put it in Maps") : L"", T(L"Close"));
        const CommunityMap* here = local(a, r.key);
        if (say > 0) community::review_try(here && community::got(r.key).empty() ? here->file : L"");
        if (say < 0) community::review_drop();
        return;
    }
    if (v.share_ready && v.share.what == community::Share::UPDATE_NOT_HERE) {
        if (question(TF(L"{0} isn't on this computer", {v.share.name}), T(L"To update it, the launcher needs the map's file or your Team Buddies disc:\n\n"
                     L"\u2022  drop the .tbmap file on this window, if you still have it on another computer or in a backup;\n"
                     L"\u2022  or choose your disc in Story Mode: the map is made again from the one you published.\n\n"
                     L"Then press Update for 0.20 again. Until then, who has 0.19 can still get it."), L"", T(L"Close"))) community::share_drop();
        return;
    }
    if (v.share_ready && v.share.what != community::Share::MAP) {
        const community::Share& s = v.share;
        const bool changed = s.what == community::Share::UPDATE_CHANGED;
        std::wstring b = changed ? T(L"The map on this computer isn't the one you published: it was changed since. Who has 0.20 will get this one, who has 0.19 keeps the one before.")
                                 : T(L"It's the map you published, with the same texts, pictures and music. From 0.20 it no longer needs the disc. Who has 0.19 keeps the one before.");
        if (s.left_out) b += T(L" Pictures of yours drawn over the game's old models stay out: others see our models there.");
        b += T(L"\n\nSomeone checks it before it can be downloaded with 0.20.");
        const int say = question(TF(L"Update {0} for 0.20?", {s.name}), b, changed ? T(L"Send this one") : T(L"Send the update"), T(L"Cancel"));
        if (say > 0) community::share_send();
        if (say < 0) community::share_drop();
        return;
    }
    if (v.share_ready) {
        const community::Share& s = v.share;
        std::wstring b = TF(L"What is sent, {0}: what you changed in the level", {size_of(s.bytes)});
        if (s.pictures) b += L", " + count(s.pictures, T(L" picture"), T(L" pictures"));
        if (s.song) b += T(L", your music");
        b += T(L". Nothing of the game's disc goes with it.");
        if (s.left_out) b += T(L" Pictures of yours drawn over the game's old models stay out: others see our models there.");
        b += T(L"\n\nShare only pictures and music that you made or may give away. Someone checks the map before others see it.");
        const int say = question(TF(L"Share {0}?", {s.name}), b, T(L"Send it"), T(L"Cancel"));
        if (say > 0) community::share_send();
        if (say < 0) community::share_drop();
        return;
    }
    int say = 0;
    if (s_dialog == D_REPORT) {
        float y = 0;
        say = question(TF(L"Report {0}", {s_about_name}), T(L"What is wrong with it?"), T(L"Send"), T(L"Cancel"), 4 * 40 + 8, &y);
        const float x = std::round((W - 520) / 2) + 24;
        for (int i = 0; i < 4; i++) {
            const Rc r = {x, y + 40 * (float)i, 472, 38};
            state_layer(r, ID_CM_ROW + 900000 + i, col::on_surface, 8);
            circle(r.x + 18, r.y + 19, 9, kInk);
            circle(r.x + 18, r.y + 19, 7, i == s_reason ? col::on : 0xFFFFFFFF);
            if (i == s_reason) circle(r.x + 18, r.y + 19, 3.5f, kInk);
            text(T(kReasons[(size_t)i]), {r.x + 40, r.y, r.w - 48, r.h}, F_BODY, col::on_surface);
            if (clicked(ID_CM_ROW + 900000 + i, r)) s_reason = i;
        }
        if (say > 0) community::report(s_about, kReasonKeys[s_reason]);
    } else if (s_dialog == D_REPLACE) {
        say = question(T(L"Put it in place of yours?"), T(L"The game shows one map of each id. Yours is kept in the maps folder with .bak at the end of its name."), T(L"Get this one"), T(L"Cancel"));
        if (say > 0)
            for (const Entry& e : v.maps)
                if (e.id == s_about) { const CommunityMap* here = local(a, e.key); community::get(e, here ? here->file : L""); }
    } else if (s_dialog == D_WITHDRAW) {
        say = question(TF(L"Take {0} down?", {s_about_name}), T(L"It leaves the catalogue. Those who have it already keep it, and you can send it again later."), T(L"Take it down"), T(L"Cancel"));
        if (say > 0) community::withdraw(s_about);
    } else if (s_dialog == D_REMOVE) {
        say = question(TF(L"Remove {0}?", {s_about_name}), T(L"It goes away from this computer. You can get it again from the Community."), T(L"Remove it"), T(L"Cancel"));
        if (say > 0) a.remove(s_about_file, s_about_name);
    }
    if (say) { s_dialog = D_NONE; request_frame(); }
}

bool community_typing() { return s_typing; }
void community_char(wchar_t c) {
    if (!s_typing || community_modal()) return;
    if (c == L'\b') { if (!s_text.empty()) s_text.pop_back(); }
    else if (c >= L' ' && c <= L'~' && s_text.size() < 60 && !(c == L' ' && s_text.empty())) s_text += (char)c;
    plat::set_timer(TIMER_COMMUNITY, 500); // asked when the typing stops
    plat::redraw();
}
void community_timer() {
    plat::kill_timer(TIMER_COMMUNITY);
    if (s_text != s_asked.text) search(s_asked.mode.c_str(), s_asked.graphics.c_str(), s_asked.popular);
}
void community_enter() { if (s_typing) community_timer(); }
void community_leave() { s_share.clear(); s_here = false; s_typing = false; }

void community_shots(const std::wstring& dir, void (*frame)()) {
    View v;
    v.asked = true;
    const auto shot = [&](const wchar_t* name) { community::feed(v); ui::snapshot(dir + L"launcher_community_" + name + L".png", frame, 2); };
    shot(L"none");
    v.error = L"The maps server isn't answering. Try again in a while.";
    shot(L"no_answer");
    v.error.clear();
    const struct { const char* key; const wchar_t *name, *author; int base, n; const char* mode; community::Barred barred = community::FREE; const char* needs = "0.20.0-beta1"; } list[] = {
        {"red-quarry", L"Red Quarry", L"PlayerOne", 6, 128, ""}, {"frozen-bases", L"Frozen Bases", L"Snowy", 17, 74, ""},
        {"old-harbour", L"Old Harbour", L"Alan", 11, 63, "bombball", community::BY_AUTHOR, ""},
        {"sky-bridges", L"Sky Bridges", L"Marta", 31, 12, "", community::BY_VERSION, "0.21.0"},
        {"pyramid-rush", L"Pyramid Rush", L"Alan", 8, 51, "deathmatch"}, {"crate-canyon", L"Crate Canyon", L"Marta", 38, 1, "capture"},
        {"long", L"A map with a very long name that somebody had to write all the way to the end", L"A player whose name is long as well", 0, 0, ""}};
    for (const auto& e : list) {
        Entry m;
        m.id = m.key = e.key;
        m.name = e.name;
        m.author = e.author;
        m.description = L"A narrow quarry with one bridge in the middle: whoever holds it gets the mega crates. Best with four teams.";
        m.base = e.base;
        m.barred = e.barred;
        m.needs = e.needs;
        m.downloads = e.n;
        m.version = 2;
        m.date = "2026-12-21";
        m.hd = v.maps.size() % 2 == 1;
        m.recipe_size = 24000;
        m.media_size = 3200000;
        if (e.mode[0]) m.modes.push_back(e.mode);
        v.maps.push_back(m);
    }
    v.more = true;
    v.job = community::GETTING;
    v.job_key = "frozen-bases";
    v.done = 40;
    v.total = 100;
    shot(L"explore");
    v.job = community::NONE;
    s_open = "red-quarry";
    shot(L"map");
    s_dialog = D_REPORT;
    s_about_name = L"Red Quarry";
    shot(L"report");
    s_dialog = D_NONE;
    s_open = "old-harbour";
    shot(L"map_waits_for_author");
    s_open = "sky-bridges";
    shot(L"map_needs_newer");
    s_open.clear();
    s_tab = 1;
    shot(L"downloaded");
    s_tab = 2;
    shot(L"sign_in");
    v.signing_in = true;
    shot(L"signing_in");
    v.signing_in = false;
    v.signed_in = true;
    v.who = L"PlayerOne";
    shot(L"share_first");
    const struct { const wchar_t *name, *reason; const char* state; bool up; } mine[] = {
        {L"Red Quarry", L"", "approved", true}, {L"Frozen Bases", L"", "pending", false}, {L"Pyramid Rush", L"The music is from a known song: send the map again without it, or with one of your own.", "rejected", false}};
    for (const auto& m : mine) {
        Mine o;
        o.id = o.key = plat::to_utf8(m.name);
        o.name = m.name;
        o.reason = m.reason;
        o.state = m.state;
        o.published = m.up;
        o.version = 1;
        o.downloads = m.up ? 128 : 0;
        v.mine.push_back(o);
    }
    shot(L"mine");
    const std::vector<Mine> mine_was = v.mine;
    for (const auto& [name, downloads] : {std::pair{L"Red Quarry", 128}, {L"Snowy Harbour", 41}}) { // one is on this computer, the other is not
        Mine o;
        o.id = o.key = plat::to_utf8(name);
        o.name = name;
        o.state = "approved";
        o.published = true;
        o.version = o.only_for_019 = 1;
        o.downloads = downloads;
        if (downloads == 128) v.mine[0] = o;
        else v.mine.insert(v.mine.begin() + 1, o);
    }
    shot(L"mine_to_update");
    s_tab = 0;
    shot(L"explore_to_update");
    s_tab = 2;
    v.share_ready = true;
    v.share.name = L"Red Quarry";
    for (const auto& [what, name] : {std::pair{community::Share::UPDATE, L"update"}, {community::Share::UPDATE_CHANGED, L"update_changed"}, {community::Share::UPDATE_NOT_HERE, L"update_not_here"}}) {
        v.share.what = what;
        shot(name);
    }
    v.share = community::Share();
    v.share_ready = false;
    v.mine = mine_was;
    v.job = community::SENDING;
    v.job_key = "snow-fort";
    v.done = 60;
    v.total = 100;
    shot(L"share_sending");
    v.job = community::NONE;
    v.share_ready = true;
    v.share.name = L"Snow Fort";
    v.share.pictures = 75;
    v.share.song = true;
    v.share.left_out = 1;
    v.share.bytes = 3300000;
    shot(L"share");
    v.share_ready = false;
    v.review_ready = true;
    v.review.name = L"Red Quarry";
    v.review.author = L"PlayerOne";
    v.review.playable = true;
    shot(L"review");
    community::feed(View());
    s_tab = 0;
}
