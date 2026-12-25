// pcfile_ps2.c -- files on the PC that the PlayStation is connected to

#include "common.h"

/*
================
PCFileInit

Does nothing
================
*/
s32 PCFileInit(void)
{
    return 0;
}

/*
================
PCFileCreate

Makes a file. Returns its number or -1, as PCFileOpen does
================
*/
s32 PCFileCreate(char *name)
{
    char filename[128];
    s32 handle;
    char *ptr;

    strcpy(filename, "host0:");
    strcat(filename, name);

    ptr = filename;
    while ((ptr = strchr(ptr, '\\')) != NULL) {
        *ptr = '/';
    }

    handle = sceOpen(filename, SCE_RDWR | SCE_CREAT | SCE_TRUNC);
    if (handle < 0) {
        return -1;
    }

    return handle;
}

/*
================
PCFileOpen

Opens a file: 1 to read, 2 to write and 3 for both
================
*/
s32 PCFileOpen(char *name, u32 mode)
{
    s32 handle;
    int flags;
    char filename[128];
    char *ptr;

    strcpy(filename, "host0:");
    strcat(filename, name);

    ptr = filename;
    while ((ptr = strchr(ptr, '\\')) != NULL) {
        *ptr = '/';
    }
    switch (mode) {
    case 1:
        flags = 1;
        break;
    case 2:
        flags = 2;
        break;
    case 3:
        flags = 3;
        break;
    default:
        flags = 0;
        break;
    }

    handle = sceOpen(filename, flags);

    if (handle < 0) {
        return -1;
    }
    return handle;
}

/*
================
PCFileClose

Closes a file
================
*/
s32 PCFileClose(s32 file)
{
    if (file >= 0) {
        return sceClose(file);
    }
    return -1;
}

/*
================
PCFileWrite

Writes to a file. Returns how many bytes it was, or 0 after an error
================
*/
s32 PCFileWrite(s32 file, char *pData, u32 count)
{
    int result;

    if (file >= 0) {
        result = sceWrite(file, pData, count);
        if (result > 0) {
            return result;
        }
    }
    return 0;
}

/*
================
PCFileRead

Reads from a file. Returns how many bytes it was, or 0 after an error
================
*/
s32 PCFileRead(s32 file, char *pBuffer, u32 count)
{
    int result;

    if (file >= 0) {
        result = sceRead(file, pBuffer, count);
        if (result > 0) {
            return result;
        }
    }
    return 0;
}

/*
================
PCFileSize

The size of a file
================
*/
s32 PCFileSize(s32 file)
{
    int size;
    int now;

    if (file >= 0) {
        now = sceLseek(file, 0, SCE_SEEK_CUR);
        size = sceLseek(file, 0, SCE_SEEK_END);
        now = sceLseek(file, now, SCE_SEEK_SET);
        return size;
    }

    return -1;
}

/*
================
PCFileSeek

Sets the place in a file: from is 0 for its start, 1 for the place now and 2 for its end
================
*/
s32 PCFileSeek(s32 file, s32 offset, u32 from)
{
    switch (from) {
    case 1:
        from = 1;
        break;
    case 2:
        from = 2;
        break;
    case 0:
        from = 0;
        break;
    }

    if (file >= 0) {
        return sceLseek(file, offset, from);
    }
    return -1;
}

/*
================
PCFileTell

The place in a file
================
*/
s32 PCFileTell(s32 file)
{
    if (file >= 0) {
        return sceLseek(file, 0, SCE_SEEK_CUR);
    }
    return -1;
}
