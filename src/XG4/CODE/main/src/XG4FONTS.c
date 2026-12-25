// XG4FONTS.c -- the resident fonts: a resource file of the game as a C array
//
// Its 90,760 bytes are mostly pictures, not source, so they aren't in this project: tools/extract.py takes them from your executable.

#include "common.h"

u8 XG4FONTSData[] = {
#include "xg4fonts_data.h"
};
