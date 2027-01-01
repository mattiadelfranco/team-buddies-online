// system_android.cpp - what the launcher needs of Android: the game, which is another Activity in a process of its own
// (android/, BattleActivity.java), the programs without a window, the maps' server and the chosen files. LauncherActivity.java
// and Web.java are its other half.
#include "launcher/phone/phone.h"
#include "launcher/services/http.h"
#include "launcher/ui/plat.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cerrno>
#include <jni.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char** environ;

// ---------------------------------------------------------------- Java
namespace {
jclass s_launcher, s_web; // found once, in a thread that Java made: the others don't know the app's classes
JNIEnv* java() { return (JNIEnv*)SDL_GetAndroidJNIEnv(); }

// what the calls of one function made in Java is let go at its end: a native thread would keep it until it ends
struct Calls {
    JNIEnv* env = java();
    Calls() { env->PushLocalFrame(16); }
    ~Calls() {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        env->PopLocalFrame(nullptr);
    }
    jstring text(const std::string& s) { return env->NewStringUTF(s.c_str()); }
    jbyteArray bytes(const std::string& s) {
        const jbyteArray a = env->NewByteArray((jsize)s.size());
        if (a) env->SetByteArrayRegion(a, 0, (jsize)s.size(), (const jbyte*)s.data());
        return a;
    }
    std::string text(jobject s) {
        if (!s || env->ExceptionCheck()) return "";
        const char* const chars = env->GetStringUTFChars((jstring)s, nullptr);
        const std::string out = chars ? chars : "";
        if (chars) env->ReleaseStringUTFChars((jstring)s, chars);
        return out;
    }
};

void say(const char* method) { // to LauncherActivity, a call with nothing in it
    Calls c;
    c.env->CallStaticVoidMethod(s_launcher, c.env->GetStaticMethodID(s_launcher, method, "()V"));
}
} // namespace

extern "C" JNIEXPORT void JNICALL Java_it_tbonline_battles_LauncherActivity_nativeHere(JNIEnv* env, jclass launcher, jclass web) {
    s_launcher = (jclass)env->NewGlobalRef(launcher);
    s_web = (jclass)env->NewGlobalRef(web);
}
extern "C" JNIEXPORT void JNICALL Java_it_tbonline_battles_LauncherActivity_nativeBattleEnded(JNIEnv*, jclass, jint code) { plat::post(MSG_GAME_EXITED, code); }

// ---------------------------------------------------------------- phone.h
namespace phone {
std::string folder() { return std::string(SDL_GetAndroidInternalStoragePath()) + "/"; }

std::string chosen_file(const std::string& path) {
    Calls c;
    return c.text(c.env->CallStaticObjectMethod(s_launcher, c.env->GetStaticMethodID(s_launcher, "chosenFile", "(Ljava/lang/String;)Ljava/lang/String;"), c.text(path)));
}

static bool s_battle_shows; // as the launcher asked last
bool battle_in_front() { return s_battle_shows; }
} // namespace phone

// ---------------------------------------------------------------- plat.h
namespace plat {
const wchar_t* const kGameExe = L"TeamBuddies"; // a link that LauncherActivity makes to the program of run_wait
const wchar_t* const kSystem = L"Android";

bool start_game(const std::wstring&, const std::wstring&, const std::vector<std::string>& args, std::wstring& err, bool) {
    Calls c;
    const jobjectArray all = c.env->NewObjectArray((jsize)args.size(), c.env->FindClass("java/lang/String"), nullptr);
    for (size_t i = 0; i < args.size(); i++) c.env->SetObjectArrayElement(all, (jsize)i, c.text(args[i]));
    phone::s_battle_shows = false;
    c.env->CallStaticVoidMethod(s_launcher, c.env->GetStaticMethodID(s_launcher, "startBattle", "([Ljava/lang/String;)V"), all);
    if (!c.env->ExceptionCheck()) return true;
    err = L"Android";
    return false;
}
void stop_game() { say("stopBattle"); }
// the game comes to the front by itself when its battle has loaded; asked here again, for who came back to the launcher meanwhile
void hide_window() {
    phone::s_battle_shows = true;
    say("showBattle");
}
void show_window() {
    if (!phone::s_battle_shows) return;
    phone::s_battle_shows = false;
    say("showLauncher");
}
void game_ended() {
    phone::s_battle_shows = false;
    redraw();
}

// the game's library in a small program of its own (android/app/jni/headless.cpp): no window, no Java
int run_wait(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args) {
    const std::string program = to_utf8(exe), folder = to_utf8(dir);
    std::vector<char*> argv = {const_cast<char*>(program.c_str())};
    for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    const pid_t child = fork(); // Android has posix_spawn from version 9 on only
    if (child == 0) {
        if (chdir(folder.c_str()) == 0) execve(program.c_str(), argv.data(), environ);
        _exit(127);
    }
    int status = 0;
    while (child > 0 && waitpid(child, &status, 0) < 0 && errno == EINTR) {}
    return child > 0 && WIFEXITED(status) && WEXITSTATUS(status) != 127 ? WEXITSTATUS(status) : -1;
}
} // namespace plat

// ---------------------------------------------------------------- http.h
bool http::send(const std::string& method, const std::string& url, const std::string& token, const std::string& body, bool json, size_t cap,
                Reply& out, std::atomic<long long>* done) {
    out = Reply();
    Calls c;
    const jmethodID open = c.env->GetMethodID(s_web, "<init>", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;[BZ)V");
    const jobject web = c.env->NewObject(s_web, open, c.text(method), c.text(url), c.text(token), method == "GET" ? nullptr : c.bytes(body), (jboolean)json);
    if (!web || c.env->ExceptionCheck()) return false;
    out.status = c.env->CallIntMethod(web, c.env->GetMethodID(s_web, "status", "()I"));
    const jmethodID read = c.env->GetMethodID(s_web, "read", "([B)I");
    const jbyteArray part = c.env->NewByteArray(1 << 15);
    bool whole = false;
    while (out.status && part) {
        const jint n = c.env->CallIntMethod(web, read, part);
        if (n < 0) { whole = n == -1; break; } // -1: all of it
        if ((size_t)n > cap - out.body.size()) break;
        const size_t had = out.body.size();
        out.body.resize(had + (size_t)n);
        c.env->GetByteArrayRegion(part, 0, n, (jbyte*)&out.body[had]);
        if (done) *done += n;
    }
    c.env->CallVoidMethod(web, c.env->GetMethodID(s_web, "close", "()V"));
    return whole;
}
