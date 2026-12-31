// version.h - a release's version, as CHANGELOG.md's "## 0.20.0-beta1 - 2026-12-30" and the release's tag give it: three numbers, then
// "-beta" and a number for one that comes before the definitive release. C, for boot_mac.c too.
#pragma once
#include <stdio.h>
#include <string.h>

enum { DEFINITIVE = 1000000 }; // more than any beta's number: 0.20.0 is newer than 0.20.0-beta9

typedef struct {
    int number[3];
    int beta; // 1, 2...: this beta of it; or DEFINITIVE
} Version;

// text: the version, up to its end or a space. 0: it is none, and v is not to be used
static inline int version_read(const char* text, Version* v) {
    int used = 0;
    if (text[0] < '0' || text[0] > '9' || sscanf(text, "%5d.%5d.%5d%n", v->number, v->number + 1, v->number + 2, &used) != 3) return 0;
    text += used;
    v->beta = DEFINITIVE;
    if (strncmp(text, "-beta", 5) == 0 && text[5] >= '1' && text[5] <= '9') {
        sscanf(text + 5, "%5d%n", &v->beta, &used);
        text += 5 + used;
    }
    return *text == 0 || strchr(" \r\n", *text) != NULL;
}

static inline int version_newer(const Version* a, const Version* b) {
    for (int i = 0; i < 3; i++)
        if (a->number[i] != b->number[i]) return a->number[i] > b->number[i];
    return a->beta > b->beta;
}

// the newest version of a CHANGELOG.md: its first heading with one
static inline int version_of_changelog(FILE* f, Version* v) {
    char line[512];
    while (fgets(line, sizeof line, f))
        if (strncmp(line, "## ", 3) == 0 && version_read(line + 3, v)) return 1;
    return 0;
}
