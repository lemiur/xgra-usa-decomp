// game.h -- what is particular to this game, for the C tools. tools/stabs.py has the same for the Python scripts: change both.
// Its name and its executable stand in config/game.json.

#ifndef HH_GAME_H
#define HH_GAME_H

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAME_OLDER "the older build"    // what the comments at the places of config/older-tests.csv would call it. There is none so far

// The number of $f0 in the debug records. SN's compiler has six more special registers than Sony's in front of it: P records of
// Math_Sqrt and others say 58 for $f20.
#define GAME_FIRST_FLOAT 38

// The function behind the game's assert macro: UASSERT of include/library.h
#define GAME_ASSERT "UAssert"

// A colour in one word, whose bytes the game's macros index: R4 allows ((u8 *) &colour)[1] in a macro for this type only (AGENTS.md)
#define GAME_COLOUR "sFeckColour"

// The alignment of a type that has one of its own, or 0. No record says so: tools/extract.py (ALIGNED) has the evidence.
static __attribute__((unused)) int game_alignment(const char *type)
{
    return !strcmp(type, "sceVu0FVECTOR") || !strcmp(type, "sceVu0IVECTOR") || !strcmp(type, "sceVu0FMATRIX") || !strcmp(type, "sceGifTag")
            || !strcmp(type, "sceGsDrawEnv1") ? 16 : 0;
}

// The header that a file includes in place of common.h because of a type in its debug info, or NULL
static __attribute__((unused)) const char *game_header(const char *file, const char *type)
{
    (void) file;
    (void) type;
    return NULL;
}

// A variable that one file defines as raw memory and others use as a structure: the type those others give it, or NULL
static __attribute__((unused)) const char *game_view(const char *file, const char *variable)
{
    (void) file;
    (void) variable;
    return NULL;
}

// The type that a `void *` of the game points to in this file, or NULL
static __attribute__((unused)) const char *game_pointee(const char *file, const char *expression)
{
    (void) file;
    (void) expression;
    return NULL;
}

// Expressions for which include/library.h has a macro of ours: {what a draft would say, the macro}, the longest first
static __attribute__((unused)) const char *const game_phrase[][2] = {
    {NULL, NULL}
};

// Where a source file of the debug records stands under src/, or NULL when it isn't part of this project. src/ is the original's X:/DEV.
// The records say LIBRARIES for some libraries and Libraries for others; it is one folder, and here it is Libraries.
//
// The files themselves have absolute names. The headers with inline functions have the name they were found by, relative to the folder the
// project compiled in, and in the spelling of the #include: ../../../Libraries/input/inc/Input.h and ../input/inc/input.h are one file. Here a
// header has a name in small letters, in a folder that is spelled as in the names of the files. A file NAME.C is NAME.c: it was compiled as C.
//
// Not part of it: zlib, which is public source, and the C++ files (README.md).
static __attribute__((unused)) const char *game_source(const char *folder, const char *src)
{
    static const char *const spelled[] = {"XG4", "CODE", "Libraries", "main", "MATHS", "INPUT", "RES", "X", "ANIM", "UTILITY", "WorldRender", "XG4Col", "Collision", "MpegStr", "STREAM"};
    char *p = malloc(strlen(folder) + strlen(src) + 2), *part[64], *out;
    int n = 0;
    if (!p) {
        return NULL;
    }
    sprintf(p, "%s%s", isalpha((unsigned char) src[0]) && src[1] == ':' ? "" : folder, src);
    for (char *q = p; *q; q++) {
        *q = *q == '\\' ? '/' : *q;
    }
    for (char *q = strtok(p, "/"); q && n < 64; q = strtok(NULL, "/")) {
        if (!strcmp(q, "..") && n) {
            n--;
        } else if (strcmp(q, ".")) {
            part[n++] = q;
        }
    }
    out = malloc(strlen(folder) + strlen(src) + 2);
    if (!out || n < 4 || strcmp(part[0], "X:") || strcasecmp(part[1], "Dev") || !strcasecmp(part[3], "ZLIB")) {
        return NULL;
    }
    size_t last = strlen(part[n - 1]);
    if (last > 4 && !strcmp(part[n - 1] + last - 4, ".cpp")) {
        return NULL;
    }
    int header = last < 3 || strcasecmp(part[n - 1] + last - 2, ".c");
    out[0] = 0;
    for (int i = 2; i < n; i++) {
        for (char *q = part[i]; header && *q; q++) {
            *q = (char) tolower((unsigned char) *q);
        }
        for (size_t k = 0; header && i < n - 1 && k < sizeof spelled / sizeof *spelled; k++) {
            part[i] = strcasecmp(part[i], spelled[k]) ? part[i] : (char *) spelled[k];
        }
        part[i] = i == 2 && !strcmp(part[i], "LIBRARIES") ? "Libraries" : part[i];
        strcat(strcat(out, i > 2 ? "/" : ""), part[i]);
    }
    if (!header) {
        out[strlen(out) - 1] = 'c';
    }
    return out;
}

// The same, but a file that isn't part of the project keeps the name it has in the records
static __attribute__((unused)) const char *file_name(const char *folder, const char *src)
{
    const char *own = game_source(folder, src);
    return own ? own : src;
}

#endif
