// no_updates.cpp - update.h on a phone: an app is not replaced by what it starts, and there is no level editor to get
#include "launcher/services/update.h"

bool update_latest(std::wstring&, std::wstring&, std::string*, const std::wstring&) { return false; }
bool update_install(const std::wstring&, const std::wstring&, UpdateProgress&, std::wstring&) { return false; }
bool update_cleanup(const std::wstring&) { return true; }
bool editor_newest(const std::wstring&, std::wstring&, std::wstring&) { return false; }
bool editor_download(const std::wstring&, const std::wstring&, UpdateProgress&, std::wstring&) { return false; }
void update_log(const wchar_t*, ...) {}
