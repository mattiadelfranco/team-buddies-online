// boot_win.cpp - "Team Buddies.exe", the Windows release as one file (tools/package_app_win.sh). It holds the release's
// zip; the files live in the player's data folder, where the launcher's updates change them. They are put there only when
// that folder has none, when a copy was cut short, or when this program's version is newer; then it starts the launcher.
#include <windows.h>
#include <shlobj.h>

#include <cstdio>
#include <string>

static int fail(const std::wstring& what) {
    MessageBoxW(nullptr, (L"Team Buddies couldn't get its files ready.\n\n" + what).c_str(), L"Team Buddies",
                MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    return 1;
}

static bool run(const std::wstring& exe, std::wstring cmd, const std::wstring& dir, bool wait) {
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    DWORD rc = 0;
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, wait ? CREATE_NO_WINDOW : 0, nullptr, dir.c_str(), &si, &pi)) return false;
    if (wait) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &rc);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return rc == 0;
}

static bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

static bool version(const std::wstring& changelog, int v[3]) { // its first "## x.y.z", as the updater reads it
    char line[512];
    bool ok = false;
    FILE* f = _wfopen(changelog.c_str(), L"r");
    while (f && !ok && fgets(line, sizeof line, f)) ok = sscanf(line, "## %d.%d.%d", v, v + 1, v + 2) == 3;
    if (f) fclose(f);
    return ok;
}

static bool newer(const int a[3], const int b[3]) {
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

static bool write_file(const std::wstring& path, const void* data, size_t size) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

// the zip in this program, unpacked over what is there with Windows' own tar; "" or what went wrong
static std::wstring put_files(const std::wstring& home, const std::wstring& half) {
    const std::wstring zip = home + L"\\app-files.zip";
    if (!write_file(half, "", 0)) return L"Can't write to " + home;
    HRSRC r = FindResourceW(nullptr, L"FILES", MAKEINTRESOURCEW(10)); // RT_RCDATA
    HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    if (!g) return L"The program isn't whole: download it again.";
    if (!write_file(zip, LockResource(g), SizeofResource(nullptr, r))) {
        DeleteFileW(zip.c_str());
        return L"Can't write to " + home + L". Is the disk full?";
    }
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const std::wstring tar = std::wstring(sys) + L"\\tar.exe";
    const bool ok = run(tar, L"\"" + tar + L"\" -xf \"" + zip + L"\"", home, true);
    DeleteFileW(zip.c_str());
    if (!ok) return L"Its files couldn't be unpacked. Is Team Buddies still open, or the disk full?";
    DeleteFileW(half.c_str());
    return L"";
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    HANDLE once = CreateMutexW(nullptr, FALSE, L"Local\\TeamBuddiesOnlineStart"); // a second double click waits for the first
    if (once) WaitForSingleObject(once, 120000);
    std::wstring home;
    wchar_t env[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"TB_HOME", env, MAX_PATH); // another data folder, for tests
    if (n && n < MAX_PATH) home = env;
    else {
        PWSTR p = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) return fail(L"No data folder.");
        home = std::wstring(p) + L"\\Team Buddies Online";
        CoTaskMemFree(p);
    }
    CreateDirectoryW(home.c_str(), nullptr);
    const std::wstring half = home + L"\\app-copy-unfinished", exe = home + L"\\TeamBuddiesLauncher.exe";
    const int mine[3] = {TB_VERSION};
    int have[3] = {};
    // while a launcher is open (hidden during a game) its files can't be replaced: it comes to the front, and they wait
    const bool open = exists(exe) && FindWindowW(L"TeamBuddiesLauncher", nullptr);
    if (!open && (!version(home + L"\\CHANGELOG.md", have) || !exists(exe) || exists(half) || newer(mine, have))) {
        const std::wstring error = put_files(home, half);
        if (!error.empty()) return fail(error);
    }
    AllowSetForegroundWindow(ASFW_ANY); // a launcher already open is brought to the front by the one started here
    if (!run(exe, L"\"" + exe + L"\"", home, false)) return fail(L"The launcher didn't start: an antivirus may have blocked it.");
    return 0;
}
