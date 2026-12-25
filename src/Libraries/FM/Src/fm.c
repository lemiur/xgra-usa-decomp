// fm.c -- reads files through one stream; only one can be open at a time

#include "common.h"
#include "stream/inc/strm.h"

sFMClass gFMVar;

/*
================
FMInit

Sets which stream is used
================
*/
bool FMInit(u32 streamId)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;

    pFMStreamInfo->streamId = streamId;
    pFMStreamInfo->bStreamOpen = false;

    return true;
}

/*
================
FMTerm

Closes the file that is open
================
*/
void FMTerm(void)
{
    FMCloseAll();
}

/*
================
FMOpen

Opens a file for reading. ppFile isn't set, as there is only one, and perms isn't used
================
*/
bool FMOpen(sFMFile **ppFile, char *pFilename, eFMPermissions perms)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;
    s32 percentage;

    if (StreamOpenFile(pFMStreamInfo->streamId, pFilename) == -1) {
        return false;
    }

    if (StreamGetFileSource() != STREAM_CD) {
        if (StreamGetStateFast(pFMStreamInfo->streamId, 1, &percentage)) {
            return false;
        }
    }

    pFMStreamInfo->length = StreamGetFileBothSizes(pFMStreamInfo->streamId, &pFMStreamInfo->uncLength);

    pFMStreamInfo->offset = 0;
    pFMStreamInfo->bStreamOpen = true;

    return true;
}

/*
================
FMClose

Closes the file
================
*/
void FMClose(sFMFile **ppFile)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;
    u32 percentage;

    StreamCloseFile(pFMStreamInfo->streamId);
    StreamGetStateFast(pFMStreamInfo->streamId, 1, (s32 *) &percentage);

    pFMStreamInfo->bStreamOpen = false;
}

/*
================
FMCloseAll

Closes the file if one is open
================
*/
void FMCloseAll(void)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;

    if (pFMStreamInfo->bStreamOpen == true) {
        FMClose(NULL);
    }
}

/*
================
FMRead

Reads from the place that FMSeek has set. That place stays as it is
================
*/
bool FMRead(sFMFile *pFile, void *pBuffer, u32 bytesToRead)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;

    if (StreamReadFile(pFMStreamInfo->streamId, pFMStreamInfo->offset, bytesToRead, pBuffer) == -1) {
        return false;
    }

    if (StreamGetState(pFMStreamInfo->streamId, 1, NULL)) {
        return false;
    }

    return true;
}

/*
================
FMReadDirect

The same
================
*/
bool FMReadDirect(sFMFile *pFile, void *pBuffer, u32 bytesToRead)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;
    u32 percentage;

    if (StreamReadFile(pFMStreamInfo->streamId, pFMStreamInfo->offset, bytesToRead, pBuffer) == -1) {
        return false;
    }

    if (StreamGetState(pFMStreamInfo->streamId, 1, (s32 *) &percentage)) {
        return false;
    }

    return true;
}

/*
================
FMSeek

Sets the place where the next read begins
================
*/
bool FMSeek(sFMFile *pFile, s32 offset, eFMSeekMode seekMode)
{
    sFMStreamInfo *pFMStreamInfo = &gFMVar.streamInfo;

    switch (seekMode) {
    case FM_SEEK_MODE_FROM_START:
        if (offset > (int) pFMStreamInfo->length || offset < 0) {
            return false;
        }
        pFMStreamInfo->offset = offset;
        break;
    case FM_SEEK_MODE_FROM_CURRENT:
        if (pFMStreamInfo->offset + offset > pFMStreamInfo->length) {
            return false;
        }
        pFMStreamInfo->offset += offset;
        break;
    case FM_SEEK_MODE_FROM_END:
        if (offset > 0) {
            return false;
        }
        pFMStreamInfo->offset = pFMStreamInfo->length + offset;
        break;
    default:
        break;
    }
    return true;
}

/*
================
FMLength

The length of the file
================
*/
u32 FMLength(sFMFile *pFile)
{
    sFMStreamInfo *pFMStreamInfo;

    pFMStreamInfo = &gFMVar.streamInfo;

    return pFMStreamInfo->length;
}

/*
================
FMUncLength

The length of a packed file before it was packed
================
*/
u32 FMUncLength(sFMFile *pFile)
{
    sFMStreamInfo *pFMStreamInfo;

    pFMStreamInfo = &gFMVar.streamInfo;

    return pFMStreamInfo->uncLength;
}

/*
================
FMOffset

Where the next read begins
================
*/
u32 FMOffset(sFMFile *pFile)
{
    sFMStreamInfo *pFMStreamInfo;

    pFMStreamInfo = &gFMVar.streamInfo;

    return pFMStreamInfo->offset;
}

/*
================
FMExists

Whether there is a file of this name. It opens and closes it, so no other may be open
================
*/
bool FMExists(char *pFilename)
{
    sFMStreamInfo *pFMStreamInfo;
    s32 percentage;

    pFMStreamInfo = &gFMVar.streamInfo;

    if (StreamOpenFile(pFMStreamInfo->streamId, pFilename) == -1) {
        return false;
    }

    if (StreamGetStateFast(pFMStreamInfo->streamId, 1, &percentage)) {
        StreamCloseFile(pFMStreamInfo->streamId);
        return false;
    }

    StreamCloseFile(pFMStreamInfo->streamId);
    StreamGetStateFast(pFMStreamInfo->streamId, 1, &percentage);

    return true;
}
