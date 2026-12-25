// platform_ps2.c -- starts the PlayStation: its I/O processor, modules, memory and libraries

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xg4camera.h"

s32 gBuildMode = 2;
char *gIRXNames[] = {
    "SIO2MAN.IRX", "PADMAN.IRX", "LIBSD.IRX", "SDRDRV.IRX", "MCMAN.IRX", "MCSERV.IRX", "USBD.IRX", "USBKB.IRX",
    "MAINREL.IRX"
};
s32 gPreInitDone = 0;
sPlatform gPlatform;

/*
================
PlatformPreInit

The first part of the start: what the loading picture needs
================
*/
void PlatformPreInit(void)
{
    char dummy[16];

    sprintf(dummy, "XGRA");
    gPreInitDone = 1;
    FinalPlatformPreInit();
}

/*
================
PlatformInit

The second part
================
*/
void PlatformInit(void)
{
    if (!gPreInitDone) {
        PlatformPreInit();
    }

    FinalPlatformInit();

    gWorldRender.znear = 0.001f;
    gWorldRender.zfar = 15000.0f;
}

/*
================
FinalPlatformPreInit

Starts the I/O processor from the disc, gets all the memory that is free, and sets up the resources and the picture
================
*/
void FinalPlatformPreInit(void)
{
    sPlatform *pPlatform = &gPlatform;
    s32 size;

    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);

    while (!sceSifRebootIop("cdrom0:\\XGRA\\IOPRP243.IMG")) {
    }
    while (!sceSifSyncIop()) {
    }

    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);

    scePrintf("*********************\n**  Final Version  **\n*********************\n");

    // BUG: reads the word behind the program instead of its address, which would be the program's end
    size = 0x1FEF000 - _end;
    size &= 0xFFFFFC00;

    scePrintf("Allocation target 0x%08x\n", size);
    if (!pPlatform->pMemoryPool) {
        do {
            size -= 1024;
            pPlatform->pMemoryPool = malloc(size);
        } while (!pPlatform->pMemoryPool);
    }
    MemBlockInit((u32) pPlatform->pMemoryPool, size);
    scePrintf("Succeeded in allocating: 0x%08x\n", size);

    ResInit(RES_PLATFORM_PS2, "XGRA\\RES\\");

    // a European disc has an executable SLES_xxx.xx
    if (strstr(gCopyArgv[0], "SLES")) {
        XSetTVMode(X_TV_MODE_PAL);
    } else {
        XSetTVMode(X_TV_MODE_NTSC);
    }

    XInit();
}

/*
================
FinalPlatformInit

Loads the modules of the I/O processor from the disc, and starts the streams, the files and the films
================
*/
void FinalPlatformInit(void)
{
    char fullNameIRX[32];
    char *copyTarget;
    int i;

    sceCdMmode(SCECdDVD);

    sceFsReset();

    sceSifInitRpc(0);

    strcpy(fullNameIRX, "cdrom0:\\XGRA\\");
    copyTarget = fullNameIRX + strlen("cdrom0:\\XGRA\\");

    for (i = 0; i < sizeof(gIRXNames) / sizeof(gIRXNames[0]); i++) {
        strcpy(mystrcpy(copyTarget, gIRXNames[i]), ";1");

        if (strstr(fullNameIRX, "USBD.IRX")) {
            sceSifLoadModule(fullNameIRX, 43, "hub=1\0dev=11\0ed=32\0gtd=64\0itd=64\0ioreq=128");
        } else {
            sceSifLoadModule(fullNameIRX, 0, NULL);
        }
    }

    StreamInit(14, 14, STREAM_CD, 0x40000);

    StreamCreateStream(0, 0, 0x20000, STREAM_FILE);

    FMInit(0);

    FMVInit(true);
}

/*
================
FinalLocalIRXPlatformPreInit

FinalPlatformPreInit with the files on the developer's computer. Nothing calls it
================
*/
void FinalLocalIRXPlatformPreInit(void)
{
    sPlatform *pPlatform = &gPlatform;
    s32 size;

    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);

    while (!sceSifRebootIop("host0:XGRA\\IOPRP243.IMG")) {
    }
    while (!sceSifSyncIop()) {
    }

    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);

    scePrintf("*********************\n**   CD Version    **\n** using local IRX **\n*********************\n");

    // BUG: see FinalPlatformPreInit
    size = 0x1FEF000 - _end;
    size &= 0xFFFFFC00;

    scePrintf("Allocation target 0x%08x\n", size);
    if (!pPlatform->pMemoryPool) {
        do {
            size -= 1024;
            pPlatform->pMemoryPool = malloc(size);
        } while (!pPlatform->pMemoryPool);
    }
    MemBlockInit((u32) pPlatform->pMemoryPool, size);
    scePrintf("Succeeded in allocating: 0x%08x\n", size);

    ResInit(RES_PLATFORM_PS2, "XGRA\\RES\\");
}

/*
================
FinalLocalIRXPlatformInit

The same for FinalPlatformInit
================
*/
void FinalLocalIRXPlatformInit(void)
{
    char fullNameIRX[32];
    char *copyTarget;
    int i;

    switch (sceCdGetDiskType()) {
    case SCECdPS2DVD:
        sceCdMmode(SCECdDVD);
        break;
    case SCECdPS2CD:
        sceCdMmode(SCECdCD);
        break;
    default:
        break;
    }

    sceFsReset();
    sceSifInitRpc(0);

    sceOpen("host:SETROOT:X:\\DVDROOT", SCE_RDONLY);

    strcpy(fullNameIRX, "host0:XGRA\\");
    copyTarget = fullNameIRX + strlen("host0:XGRA\\");

    for (i = 0; i < sizeof(gIRXNames) / sizeof(gIRXNames[0]); i++) {
        mystrcpy(copyTarget, gIRXNames[i]);
        if (strstr(fullNameIRX, "USBD.IRX")) {
            sceSifLoadModule(fullNameIRX, 43, "hub=1\0dev=11\0ed=32\0gtd=64\0itd=64\0ioreq=128");
        } else {
            sceSifLoadModule(fullNameIRX, 0, NULL);
        }
    }

    StreamInit(14, 14, STREAM_CD, 0x40000);

    StreamCreateStream(0, 0, 0x20000, STREAM_FILE);

    FMInit(0);

    XInit();

    FMVInit(true);
}

/*
================
PlatformTerm

Ends the libraries
================
*/
void PlatformTerm(void)
{
    XTerm();

    ResTerm();

    FMTerm();

    MemBlockTerm();
}

/*
================
mystrcpy

Copies a string, and returns the end of the copy
================
*/
char *mystrcpy(char *target, char *source)
{
    char c;

    c = *source++;
    while (c) {
        *target++ = c;
        c = *source++;
    }
    *target = '\0';
    return target;
}
