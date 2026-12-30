// pc_facts.cpp - see pc_facts.h
#include "pc_facts.h"
#include <cstdio>
#include <cstring>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#else
#include <unistd.h>
#endif
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#ifdef _MSC_VER
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#define TB_CPUID 1
#endif

namespace pc_facts {

#ifdef __APPLE__
static std::string from_system(const char* what) {
    char text[128] = "";
    size_t n = sizeof text - 1;
    return sysctlbyname(what, text, &n, nullptr, 0) == 0 ? text : "";
}
#endif

std::string processor() {
    char name[64] = "";
#ifdef TB_CPUID
    unsigned r[12] = {};
    for (unsigned i = 0; i < 3; i++) {
#ifdef _MSC_VER
        int q[4];
        __cpuid(q, (int)(0x80000002u + i));
        for (int k = 0; k < 4; k++) r[i * 4 + k] = (unsigned)q[k];
#else
        __get_cpuid(0x80000002u + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
#endif
    }
    memcpy(name, r, 48);
#elif defined(__APPLE__)
    snprintf(name, sizeof name, "%s", from_system("machdep.cpu.brand_string").c_str());
#endif
    std::string s = name;
    while (!s.empty() && s.back() == ' ') s.pop_back();
    const size_t first = s.find_first_not_of(' ');
    return first == std::string::npos ? "?" : s.substr(first);
}

unsigned threads() { return std::thread::hardware_concurrency(); }

std::string system() {
#ifdef _WIN32
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

std::string system_version() {
#ifdef _WIN32
    // GetVersionEx says what the program was made for; this one says what runs
    typedef LONG(WINAPI * Ask)(OSVERSIONINFOW*);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const Ask ask = ntdll ? (Ask)(void*)GetProcAddress(ntdll, "RtlGetVersion") : nullptr;
    OSVERSIONINFOW v = {};
    v.dwOSVersionInfoSize = sizeof v;
    if (!ask || ask(&v) != 0) return "";
    const unsigned long first_of_11 = 22000;
    const std::string name = v.dwMajorVersion == 10 ? (v.dwBuildNumber >= first_of_11 ? "11" : "10")
                                                    : std::to_string(v.dwMajorVersion) + "." + std::to_string(v.dwMinorVersion);
    return name + " (" + std::to_string(v.dwBuildNumber) + ")";
#elif defined(__APPLE__)
    return from_system("kern.osproductversion");
#else
    std::string found;
    if (FILE* file = fopen("/etc/os-release", "r")) {
        char line[256];
        while (found.empty() && fgets(line, sizeof line, file)) {
            if (strncmp(line, "PRETTY_NAME=", 12) != 0) continue;
            for (const char* c = line + 12; *c; c++) if (*c != '"' && *c != '\n') found += *c;
        }
        fclose(file);
    }
    return found;
#endif
}

int memory_mb() {
#ifdef _WIN32
    MEMORYSTATUSEX m = {};
    m.dwLength = sizeof m;
    return GlobalMemoryStatusEx(&m) ? (int)(m.ullTotalPhys >> 20) : 0;
#elif defined(__APPLE__)
    unsigned long long bytes = 0;
    size_t n = sizeof bytes;
    return sysctlbyname("hw.memsize", &bytes, &n, nullptr, 0) == 0 ? (int)(bytes >> 20) : 0;
#else
    const long pages = sysconf(_SC_PHYS_PAGES), size = sysconf(_SC_PAGESIZE);
    return pages > 0 && size > 0 ? (int)((unsigned long long)pages * (unsigned long long)size >> 20) : 0;
#endif
}

} // namespace pc_facts
