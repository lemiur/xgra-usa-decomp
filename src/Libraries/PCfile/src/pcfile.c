// pcfile.c -- loads and saves whole files on the PC

#include "common.h"

/*
================
PCFileSaveData

Saves a file. Returns how many bytes it was
================
*/
s32 PCFileSaveData(char *name, void *pData, u32 count)
{
    s32 handle;
    s32 result;

    handle = PCFileCreate(name);
    result = PCFileWrite(handle, pData, count);
    PCFileClose(handle);

    return result;
}

/*
================
PCFileLoadData

Loads a file. Returns how many bytes it was
================
*/
s32 PCFileLoadData(char *name, void *pData, u32 count)
{
    s32 handle;
    s32 result;

    handle = PCFileOpen(name, 1);
    result = PCFileRead(handle, pData, count);
    PCFileClose(handle);

    return result;
}
