// update_impl.h - the parts of the updater both systems share (update_common.cpp); the downloads, the signature
// check and the install are per system (update.cpp on Windows, update_linux.cpp on Linux).
#pragma once
#include <string>
#include <vector>

namespace upd {
extern const wchar_t* const kRepo; // GitHub: where releases are published
extern const wchar_t* const kEditorRepo; // the level editor's releases
// the editor's zip for this system in release tag (a valid_tag): teambuddies-editor-<version>-<system>.zip
std::string editor_package(const std::wstring& tag);

// maker/, what makes the game from the player's disc (tools/package_maker.sh): a file a release may hold in it, with '/'
// between folders; its programs; its folders, each after the one it is in
bool maker_file(const std::string& rel);
bool maker_program(const std::string& rel);
extern const char* const kMakerDirs[5];

// "v0.12.3" -> {0, 12, 3}; whatever follows the numbers ("-rc1") is ignored
std::vector<int> version_parts(const std::wstring& v);
// a tag we are willing to show and put in a URL: v1.2.3 style, short, plain characters
bool valid_tag(const std::wstring& t);
std::wstring without_v(const std::wstring& t);
std::string ascii(const std::wstring& w); // only for checked names
// the string value of a key of the outermost JSON object ("" if missing)
std::string json_field(const std::string& j, const char* key);
struct Release {           // one of a repository's releases on GitHub
    std::wstring tag;      // a valid_tag
    bool prerelease = false;
    std::string notes;     // its text, markdown (UTF-8), as untrusted as the rest
};
// GitHub's list of releases (JSON), as it answers: drafts and those whose tag is no version are left out. false: no such list
bool read_releases(const std::string& json, std::vector<Release>& list);
// the tag of the newest release from version oldest on, pre-releases left out; "" if none
std::wstring newest_release(const std::vector<Release>& list, const std::wstring& oldest);
std::wstring releases_path(const wchar_t* repo); // the API path of a repository's list
const size_t kReleasesBytes = 4 << 20;
// the SHA-256 (lowercase hex) SHA256SUMS.txt lists for name ("hash  name" lines), "" if none
std::string listed_hash(const std::string& sums, const std::string& name);
std::string hex(const unsigned char* p, size_t n);
// the newest released version in a CHANGELOG.md's text ("## 0.3.0 - 2026-11-30"), "" if none
std::string changelog_version(const std::string& text);
// the release's notes in GitHub's JSON ("body", markdown) as plain text for the launcher's pop-up: "### " headings,
// "- " bullets and paragraphs; links keep their text, emphasis, code marks, images and HTML tags go, control and
// invisible characters (zero-width, direction marks) too; at most max_bytes of UTF-8, cut at a line and ended with
// an ellipsis line. "" if there are none. The text is still untrusted: it is only ever drawn as text.
std::string release_notes(const std::string& json, size_t max_bytes);
// what changed up to release tag, from that release's CHANGELOG.md (markdown, as the repository has it at the tag),
// for the pop-up: each "## x.y.z" section newer than installed, up to and including tag's, newest first, as the
// Patch notes page shows them ("## " version headings, the rest as release_notes makes it). "" if tag's own
// section is missing (show the release's notes then). installed unknown (""): tag's section only.
std::string changelog_notes(const std::string& md, const std::wstring& installed, const std::wstring& tag,
                            size_t max_bytes);
// the API path of CHANGELOG.md at tag (a valid_tag); GET it with the raw media type for the file itself
std::wstring changelog_path(const std::wstring& tag);
const size_t kChangelogBytes = 8192; // of changelog_notes for the pop-up: room for a few versions
} // namespace upd
