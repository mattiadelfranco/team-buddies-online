// community.h - the maps players share, for the launcher's Community page (community_page.cpp): what the maps server
// (Laravel, its own repository) lists, taking a map, sharing one, updating one shared from 0.19, the author's account. The server is asked from worker
// threads; the page reads a copy of what is known (community::view) at each repaint.
//
// Nothing that comes from the server is trusted. A map comes as a recipe (recipe.h) and pictures and music, each checked
// against its SHA-256; the level is put together from them, must be the bytes the server says were approved
// and passes tbmap::parse before it is written to maps/. Its texts are only drawn.
#pragma once
#include <atomic>
#include <string>
#include <vector>

namespace community {

// why a map of the catalogue can't be got here
enum Barred {
    FREE,
    BY_AUTHOR,                 // it was shared from 0.19, with parts of the disc's in its place: its author has to update it
    BY_VERSION,                // it uses something that this launcher's game doesn't have yet: the player has to update that
};
struct Entry {                 // a map of the catalogue
    std::string id, key;       // the server's id; the level's own (its manifest's "id"), which names its file in maps/
    std::wstring name, author, description, label;
    std::string date;          // 2026-12-23
    std::vector<std::string> modes;   // deathmatch, bombball, domination, capture; empty: the base map's
    bool hd = false;           // drawn for the HD graphics; it plays without them too
    int base = -1, downloads = 0, version = 0;
    Barred barred = FREE;
    std::string needs;         // the oldest game it plays on, "0.20.0"; "" not said
    long long recipe_size = 0, media_size = 0;
    std::string package, recipe;      // SHA-256, lower-case hex
};
struct Mine {                  // a map of the signed-in author, as its newest version is
    std::string id, key;
    std::wstring name, reason; // reason: why it was not accepted, or was taken down
    std::string state;         // pending, approved, rejected, revoked, withdrawn
    int base = -1, version = 0, downloads = 0;
    bool hd = false;
    bool withdrawn = false, published = false;  // published: a version of it is in the catalogue
    // the one there was shared from 0.19, and who has 0.20 can't get it: its number and its package's SHA-256; 0: none such
    int only_for_019 = 0;
    std::string package_for_019;
    bool to_update() const { return only_for_019 && !withdrawn && state != "pending"; }
};
struct Ask {                   // what Get maps shows
    std::string text, mode;    // mode: "" all
    std::string graphics;      // sd, hd; "" both
    bool popular = false;
};
struct Share {                 // a level made ready to be sent, for the author to look at before it goes
    enum What {
        MAP,
        UPDATE,                // the published one that only 0.19 gets, made anew: the same
        UPDATE_CHANGED,        // in its place the one on this computer, which its author changed since
        UPDATE_NOT_HERE,       // nothing to send: no file of it here, and no disc to make it with
    } what = MAP;
    std::string key, needs;    // needs: the oldest game it plays on (map_needs.h)
    std::wstring name;
    int pictures = 0;
    bool song = false;
    int left_out = 0;          // files of the map that are not shared (recipe::Made)
    long long bytes = 0;
};
struct Review {                // a .tbreview from the server's panel (who approves maps), put together and looked at
    std::wstring name, author, problem;    // problem: why it is not to be approved; empty: nothing found
    bool playable = false;
    std::string key;
    std::wstring made_anew;    // of a map that needs the disc: the file beside the .tbreview with its recipe without it; empty: none
};
enum Job { NONE, GETTING, READYING, SENDING, WORKING };
struct View {
    std::vector<Entry> maps;
    bool loading = false, more = false, asked = false;
    std::wstring error;        // why the list isn't there
    bool signed_in = false, signing_in = false, mine_loading = false;
    std::wstring who;          // the Discord name
    std::string nick;          // the player's nickname, theirs alone (settings_nickname's letters); "" not picked yet
    bool nick_known = false;   // the server said it: until then "" is not an answer
    bool nick_busy = false;
    std::wstring nick_error;
    std::vector<Mine> mine;
    std::wstring mine_error;
    Job job = NONE;            // one at a time
    std::string job_key;
    long long done = 0, total = 0;
    bool share_ready = false, review_ready = false;
    Share share;
    Review review;
};

struct Files {                 // where things are
    std::wstring dir;          // the launcher's folder: the sign-in is kept there
    std::wstring maps;         // maps/
    std::wstring earlier_maps; // the maps/ of a 0.19 on this computer, only read; empty: none
    std::wstring track;        // the disc's data track, to update a map whose file is gone; empty: no disc
    std::string version;       // this launcher's
};
void init(const Files& f, void (*changed)()); // changed: from any thread
void files(const Files& f);
View view();
std::wstring take_news();      // a line for the snackbar, "" none; window thread
bool take_maps_changed();      // maps/ changed since the last call

void list(const Ask& a);       // the first page
void list_more();
// what maps/ has from here: "" nothing, else the SHA-256 of the package that was put there for key
std::string got(const std::string& key);
void get(const Entry& e, const std::wstring& instead_of); // instead_of: the file in maps/ with the same id, kept as .bak
void report(const std::string& id, const std::string& reason);

void sign_in();                // opens the browser (Discord, through the server)
void sign_in_cancel();
void sign_out();
void delete_account();
void set_nick(const std::string& nick);
// what the match server knows a registered player by (server/pass.h), hex; "" none, or not here yet. Asks for one when it
// is due: called while the player is online
std::string pass();
void refresh_mine();
void share_make(const std::wstring& file, const std::wstring& name); // View::share_ready when it is made
void update_make(const Mine& m); // the same, of a map that only 0.19 gets
int waiting_for_update();      // how many of the author's maps are so
void share_send();
void share_drop();
void withdraw(const std::string& id);

void review_open(const std::wstring& path);
void review_try(const std::wstring& instead_of);
void review_drop();

void check_revoked();          // levels found harmful after they were approved: out of maps/ (once a run)
void feed(const View& v);      // test harness: a view as if the server had answered
void feed_got(const std::string& key); // and a map as if it had been got from here
} // namespace community
