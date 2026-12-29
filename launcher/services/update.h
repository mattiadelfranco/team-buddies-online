// update.h - the launcher's updates from GitHub releases (update.cpp): the check, and the signed download and
// install. Both block: the launcher runs them on a worker thread.
#pragma once
#include <atomic>
#include <string>

// the tag of the newest release for this build ("v0.3.0"; "" if nothing is released yet), whatever GitHub calls the latest: a
// beta (installed is "0.20.0-beta1") is offered the pre-releases too, the definitive ones are not; false with the reason in err if
// GitHub could not be asked. notes: what changed, as plain text for the launcher's pop-up (UTF-8, at most 8 KB): for a tag
// newer than installed (this build's version), the CHANGELOG.md sections since installed at that tag
// (upd::changelog_notes); else, or if that is not there, the release's notes (upd::release_notes); "" if none
bool update_latest(std::wstring& tag, std::wstring& err, std::string* notes = nullptr,
                   const std::wstring& installed = L"");
// version a newer than b? "v0.12.3" is newer than "0.12.2", and than "0.12.3-beta2". What is no version is older than any
bool update_newer(const std::wstring& a, const std::wstring& b);

// what an install is doing (UpdatePhase), and the download's bytes
struct UpdateProgress {
    std::atomic<int> phase{0};
    std::atomic<long long> done{0}, total{0};
    // UpdateGate: the install claims it before it replaces files, the window before it closes; whoever comes
    // second gives way, so the launcher never exits in the middle of the swap
    std::atomic<int> gate{0};
};
enum UpdatePhase { UPH_DOWNLOAD, UPH_CHECK, UPH_REPLACE };
enum UpdateGate { UPG_IDLE, UPG_CLOSING, UPG_REPLACING };
// downloads, checks and installs release `tag` over the files in dir (ending in a backslash): true when the new
// files are in place (start the new launcher); false with the reason in err, and every file as it was
bool update_install(const std::wstring& dir, const std::wstring& tag, UpdateProgress& progress, std::wstring& err);
// at start: deletes what an install left behind (the .old files, the update folder); false while some of it
// is still in use (the old launcher still closing)
bool update_cleanup(const std::wstring& dir);
// a release's page, for installing by hand
std::wstring update_release_page(const std::wstring& tag);

// The level editor (the launcher's Editor page), from its own releases (upd::kEditorRepo): one zip per system,
// teambuddies-editor-<version>-<system>.zip, with the editor and a Python of its own, and SHA256SUMS.txt.
// editor_newest: the tag of the newest release from version oldest on ("" none). It is not the one that GitHub calls the
// latest: launchers up to 0.19 take that one, whatever it is, so it stays an editor that they can run.
// editor_download: that tag's zip for this system to path, hashed as it arrives and kept only when the release's
// SHA256SUMS.txt carries a valid SHA256SUMS.txt.sig by the editor's key (editor_key.inc, tools/sign_editor.sh) and lists
// that hash; false with the reason in err.
bool editor_newest(const std::wstring& oldest, std::wstring& tag, std::wstring& err);
bool editor_download(const std::wstring& tag, const std::wstring& path, UpdateProgress& progress, std::wstring& err);

// test harness (TB_UPDATE_LOG=<file>): one line per step
void update_log(const wchar_t* fmt, ...);
