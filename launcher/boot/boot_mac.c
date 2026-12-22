// boot_mac.c - the program of Team Buddies.app (tools/package_app_mac.sh). The app holds the package's files; they live
// in the player's data folder, where the launcher's updates change them. They are put there only when that folder has
// none, when a copy was cut short, or when this app's version is newer; then this program becomes the launcher.
#include <CoreFoundation/CoreFoundation.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DATA_DIR "Library/Application Support/Team Buddies Online"
#define FILES "../Resources/game/files" // from this program's folder
#define P (PATH_MAX + 300)

static char g_err[2 * P];

static int fail(const char* what) {
    static char m[3 * P];
    snprintf(m, sizeof m, "Team Buddies couldn't get its files ready.\n\n%s", what);
    fprintf(stderr, "%s\n", m);
    if (!getenv("TB_HOME")) { // a test has no one to close the window
        CFStringRef s = CFStringCreateWithCString(NULL, m, kCFStringEncodingUTF8);
        if (s) CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, NULL, NULL, NULL, CFSTR("Team Buddies"), s, NULL, NULL, NULL, NULL);
    }
    return 1;
}

static int make_dirs(char* path) { // each missing folder of it
    for (char* c = path + 1; *c; c++)
        if (*c == '/') { *c = 0; mkdir(path, 0755); *c = '/'; }
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

// bytes and permissions, over what is there
static int copy_file(const char* from, const char* to, mode_t mode) {
    static char buf[1 << 20];
    int ok = 0, in = open(from, O_RDONLY), out = -1;
    ssize_t k = -1;
    unlink(to); // a program that is running keeps its old file
    if (in >= 0 && (out = open(to, O_WRONLY | O_CREAT | O_EXCL, mode & 0755)) >= 0) {
        while ((k = read(in, buf, sizeof buf)) > 0)
            if (write(out, buf, (size_t)k) != k) { k = -1; break; }
        ok = k == 0;
    }
    if (!ok) snprintf(g_err, sizeof g_err, "%s: %s", to, strerror(errno));
    if (in >= 0) close(in);
    if (out >= 0 && close(out) && ok) { ok = 0; snprintf(g_err, sizeof g_err, "%s: %s", to, strerror(errno)); }
    return ok;
}

static int copy_dir(const char* from, const char* to) {
    int ok = 1;
    DIR* d = opendir(from);
    if (!d) { snprintf(g_err, sizeof g_err, "The app isn't whole: download it again."); return 0; }
    mkdir(to, 0755);
    for (struct dirent* e; ok && (e = readdir(d));) {
        char f[P], t[P];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        if (snprintf(f, sizeof f, "%s/%s", from, e->d_name) >= P || snprintf(t, sizeof t, "%s/%s", to, e->d_name) >= P || stat(f, &st)) {
            snprintf(g_err, sizeof g_err, "%s: can't read it", e->d_name);
            ok = 0;
        } else ok = S_ISDIR(st.st_mode) ? copy_dir(f, t) : copy_file(f, t, st.st_mode);
    }
    closedir(d);
    return ok;
}

static int version(const char* changelog, int v[3]) { // its first "## x.y.z", as the updater reads it
    char line[512];
    int ok = 0;
    FILE* f = fopen(changelog, "r");
    while (f && !ok && fgets(line, sizeof line, f)) ok = sscanf(line, "## %d.%d.%d", v, v + 1, v + 2) == 3;
    if (f) fclose(f);
    return ok;
}

static int newer(const int a[3], const int b[3]) {
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i]) return a[i] > b[i];
    return 0;
}

int main(void) {
    static char raw[PATH_MAX], me[PATH_MAX], files[P], home[PATH_MAX], half[P], exe[P], log[P], mine_log[P];
    struct stat st;
    int have[3], mine[3];
    uint32_t n = sizeof raw;
    if (_NSGetExecutablePath(raw, &n) || !realpath(raw, me)) return fail("No program path.");
    *strrchr(me, '/') = 0;
    snprintf(files, sizeof files, "%s/%s", me, FILES);
    const char *own = getenv("TB_HOME"), *user = getenv("HOME"); // TB_HOME: another data folder, for tests
    if (own && *own) snprintf(home, sizeof home, "%s", own);
    else if (user && *user) snprintf(home, sizeof home, "%s/%s", user, DATA_DIR);
    else return fail("No home folder.");
    if (!make_dirs(home)) return fail(home);
    snprintf(half, sizeof half, "%s/app-copy-unfinished", home);
    snprintf(exe, sizeof exe, "%s/TeamBuddiesLauncher", home);
    snprintf(log, sizeof log, "%s/CHANGELOG.md", home);
    snprintf(mine_log, sizeof mine_log, "%s/CHANGELOG.md", files);
    if (!version(mine_log, mine)) return fail("The app isn't whole: download it again.");
    if (!version(log, have) || stat(exe, &st) || !stat(half, &st) || newer(mine, have)) {
        FILE* f = fopen(half, "w");
        if (!f || fclose(f)) return fail("Can't write to the data folder.");
        if (!copy_dir(files, home)) return fail(g_err);
        unlink(half);
    }
    if (chdir(home)) return fail(home);
    execl(exe, exe, (char*)NULL);
    return fail("The launcher didn't start.");
}
