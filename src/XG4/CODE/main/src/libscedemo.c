// libscedemo.c -- Sony's functions for a program on a demo disc: starting from its menu, and going back

#include "common.h"

static char *libSceDemoVersion = "1.1p2";
int argc_copy;
char **argv_copy;

/*
================
simpleatoi

A number from a string of digits
================
*/
static void simpleatoi(char *a, unsigned short *i)
{
    for (*i = 0; *a; *i = *i * 10 + *a++ - '0') {
    }
}

/*
================
sceDemoStart

Takes what the menu of a demo disc has passed to the program
================
*/
void sceDemoStart(int argc, char **argv, unsigned short *language, unsigned short *aspect, unsigned short *playmode,
        unsigned short *to_inactive, unsigned short *to_total, unsigned short *mediatype,
        unsigned short *masterVolumeScale, unsigned int *dataDirectorySectorNumber)
{
    argc_copy = argc;
    argv_copy = argv;

    if (argc >= 9) {
        simpleatoi(argv[1], language);
        simpleatoi(argv[2], aspect);
        simpleatoi(argv[3], playmode);
        simpleatoi(argv[4], to_inactive);
        simpleatoi(argv[5], to_total);
        simpleatoi(argv[6], mediatype);
        simpleatoi(argv[7], masterVolumeScale);
        *dataDirectorySectorNumber = atoi(argv[8]);
    }
}

/*
================
sceDemoEnd

Goes back to that menu, and tells it why
================
*/
void sceDemoEnd(int why)
{
    *GS_BGCOLOR = 0;
    *GS_PMODE = 0;

    if (argc_copy >= 9) {
        sprintf(argv_copy[9], "%d", why);
    }

    LoadExecPS2("cdrom0:\\SCE_DD\\SCE_DD.ELF;1", argc_copy, argv_copy);
}
