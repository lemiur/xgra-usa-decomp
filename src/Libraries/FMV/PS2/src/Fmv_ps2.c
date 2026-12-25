// Fmv_ps2.c -- plays a movie from the disc: Sony's mpeg sample code adapted to the game's memory and files (PS2)

#include "common.h"
#include "x/inc/xsimple_ps2.inl"
#include "maths/inc/vecmat.h"

int audioDecSendToIOP(AudioDec *ad);

char *pLoadBuffer = NULL;
char *pReadPoint = NULL;
sFMVPs2Class gFMVPs2Var;
sceGsDispEnv dispEnv;
char gMuxBuff[16384];

/*
================
FMVPlatformBlit

Draws the picture behind the menus, or nothing
================
*/
void FMVPlatformBlit(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;

    if (gFMVVar.bHasBackground && pG->bgDuration) {
        loadImage(pG->rsrcs.path3tag);

        // a triangle without an area
        XBegin(X_TRIANGLES);
        XColor(45, 0, 45, 0);
        XVertex(0.0f, 0.0f, 0.0f);
        XVertex(0.0f, 0.0f, 0.0f);
        XVertex(0.0f, 0.0f, 0.0f);
        XEnd();
    } else {
        XClearColor(0, 0, 0, 0);
        XClear(3);
    }
}

/*
================
FMVCDName

The name of a file on the disc, whose names have eight characters and three: "long name.pss" is LONGNA~1.PSS there
================
*/
char *FMVCDName(char *filename)
{
    sFMVClass *pFMVVar = &gFMVVar;
    static char CDName[256];
    s32 fileLen;
    char *p;

    if (pFMVVar->bCDMode) {
        strcpy(CDName, filename);

        while ((p = strstr(CDName, " ")) != NULL) {
            strcpy(p, p + 1);
        }

        fileLen = strlen(CDName) - strlen(pFMVVar->pathName);
        if (fileLen > 12) {
            strcpy(&CDName[strlen(CDName) - fileLen + 6], "~1.");
            strcat(CDName, &filename[strlen(filename) - 3]);
            return CDName;
        } else {
            return filename;
        }
    }

    return filename;
}

/*
================
FMVPlatformInit

Gets the memory for a movie, opens it and fills the buffers
================
*/
void FMVPlatformInit(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    sFMVClass *pFMVVar = &gFMVVar;
    s32 mpegBuffSize;

    sceSifInitRpc(0);
    sceSifInitIopHeap();

    // three pictures of 640 by 512 with 1.5 bytes for a pixel, and the decoder's own data
    mpegBuffSize = 640 * 512 * 9 / 2 + 5992;
    if (pG->bDoubleHeight) {
        mpegBuffSize *= 2;
    }

    pG->rsrcs.mpegBuff = memalign64(mpegBuffSize, "mpeg work area");
    pG->rsrcs.mpegBuffSize = mpegBuffSize;

    pG->rsrcs.rgb32 = memalign64(640 * 512 * 4, "rgb32 buffer");

    pG->rsrcs.path3tag = memalign64(0x2000, "path 3 tags");

    pG->rsrcs.demuxBuff = memalign64(0x30000, "demux buffer");
    pG->rsrcs.demuxBuffSize = 0x30000;

    if (!strFileOpen(FMVCDName(pFMVVar->fullName))) {
        printf("FMV Play Error: Can't open file %s\n", FMVCDName(pFMVVar->fullName));
        return;
    }

    if (pG->bSoundOn) {
        pG->rsrcs.audioBuff = memalign64(0x10000, "audio buffer");
        pG->rsrcs.audioBuffSize = 0x10000;

        pG->rsrcs.iopBuff = iopalloc(0x8000, "iop buffer");
        pG->rsrcs.iopBuffSize = 0x8000;

        pG->rsrcs.zeroBuff = memalign64(2048, "zero buffer");
        pG->rsrcs.iopZeroBuff = iopalloc(2048, "zero buffer");
    }

    pG->drawid = 1;

    sceGsResetPath();
    *VIF1_ERR = 6;

    sceMpegInit();

    if (pG->bSoundOn) {
        sceSdRemoteInit();
        sceSdRemote(1, rSdInit, 0);

        audioDecCreate(&pG->audioDec, pG->rsrcs.audioBuff, pG->rsrcs.audioBuffSize, pG->rsrcs.iopBuff,
                pG->rsrcs.iopBuffSize, pG->rsrcs.zeroBuff, pG->rsrcs.iopZeroBuff, 2048);
    }

    pG->isStarted = 0;

    sceMpegCreate(&pG->mp, pG->rsrcs.mpegBuff, pG->rsrcs.mpegBuffSize);

    sceMpegAddStrCallback(&pG->mp, sceMpegStrM2V, 0, (sceMpegCallback) videoCallback, NULL);

    if (pG->bSoundOn) {
        sceMpegAddStrCallback(&pG->mp, sceMpegStrPCM, 0, (sceMpegCallback) audioCallback, NULL);
    }

    sceMpegAddCallback(&pG->mp, sceMpegCbNodata, nodataCallback, NULL);
    sceMpegAddCallback(&pG->mp, sceMpegCbBackground, backgroundCallback, NULL);
    sceMpegAddCallback(&pG->mp, sceMpegCbError, errorCallback, NULL);

    pG->muxBuffFullness = 0;

    pG->demuxBuff = pG->rsrcs.demuxBuff;
    pG->demuxBuffPast = pG->demuxBuff + 16;
    pG->demuxBuffPresent = pG->demuxBuff;
    pG->demuxBuffFuture = pG->demuxBuff + 16;

    pG->bRestarting = false;
    pG->bgDuration = 0;

    pG->fileRead = strFileRead;

    while (fillBuff(1)) {
    }
    while (sceGsSyncV(0) == 1) {
    }
}

/*
================
FMVPlatformProcess

Decodes a picture and shows it. Returns true at the end of the movie
================
*/
bool FMVPlatformProcess(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;

    if (gFMVVar.bEnded) {
        return true;
    }

    *T0_MODE = 0x83;    // counts the lines of the screen
    *T0_COUNT = 0;

    while (sceMpegGetPicture(&pG->mp, pG->rsrcs.rgb32, 640 / 16 * 512 / 16) < 0) {
        printf("sceMpegGetPicture failed\n");
        pG->bFatalError = true;
    }

    if (pG->bFatalError) {
        pG->bFatalError = false;
        return true;
    }

    if (pG->mp.frameCount == 0) {
        int fbWidth = XGetInteger(X_INTEGER_WIDTH);
        int fbHeight = XGetInteger(X_INTEGER_HEIGHT);
        int origin_x;
        int origin_y;

        if (!XGetInteger(X_INTEGER_HIGHRES)) {
            fbHeight /= 2;
        }

        origin_x = (fbWidth - pG->mp.width) / 2;
        origin_y = (fbHeight - pG->mp.height) / 2;

        setLoadImageTags(pG->rsrcs.path3tag, pG->rsrcs.rgb32, origin_x, origin_y, pG->mp.width, pG->mp.height, 0, 0);
        pG->bgDuration = (float) pG->mp.width * pG->mp.height * 0.000151f;
    }

    loadImage(pG->rsrcs.path3tag);

    // a triangle without an area
    XBegin(X_TRIANGLES);
    XColor(45, 0, 45, 0);
    XVertex(0.0f, 0.0f, 0.0f);
    XVertex(0.0f, 0.0f, 0.0f);
    XVertex(0.0f, 0.0f, 0.0f);
    XEnd();

    if (pG->bSoundOn) {
        audioDecSendToIOP(&pG->audioDec);

        if (pG->isStarted == 0 && audioDecIsPreset(&pG->audioDec)) {
            audioDecStart(&pG->audioDec);
            pG->isStarted = 1;
        }
    }

    XSwapBuffers();

    return sceMpegIsEnd(&pG->mp);
}

/*
================
FMVPlatformBackgroundProcess

Decodes a picture, in every second call when the game runs at the full frame rate. Returns true at the end of the movie
================
*/
bool FMVPlatformBackgroundProcess(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    sFMVClass *pGtop = &gFMVVar;

    if (pG->bRestarting) {
        fillBuff(0);
        pG->demuxBuffPresent = pG->demuxBuffFuture;

        pG->availData = pG->demuxBuffPast - pG->demuxBuffFuture;
        if (pG->availData < 0) {
            pG->availData += pG->rsrcs.demuxBuffSize;
        }
        if (pG->availData < 0x19000) {
            return false;
        }
    }
    pG->bRestarting = false;

    if (pGtop->bEnded) {
        return true;
    }

    *T0_MODE = 0x83;    // counts the lines of the screen
    *T0_COUNT = 0;

    if (pGtop->bFrame == false || XIsEnabled(X_HALF_FRAME_RATE)) {
        while (sceMpegGetPicture(&pG->mp, pG->rsrcs.rgb32, 640 / 16 * 512 / 16) < 0) {
            printf("sceMpegGetPicture failed\n");
            pG->bFatalError = true;
        }

        if (pG->bFatalError) {
            pG->bFatalError = false;
            return false;
        }

        if (pG->mp.frameCount == 0) {
            int fbWidth = XGetInteger(X_INTEGER_WIDTH);
            int fbHeight = XGetInteger(X_INTEGER_HEIGHT);
            int origin_x;
            int origin_y;

            if (!XGetInteger(X_INTEGER_HIGHRES)) {
                fbHeight /= 2;
            }

            origin_x = (fbWidth - pG->mp.width) / 2;
            origin_y = (fbHeight - pG->mp.height) / 2;

            setLoadImageTags(pG->rsrcs.path3tag, pG->rsrcs.rgb32, origin_x, origin_y, pG->mp.width, pG->mp.height, 0, 0);
            pG->bgDuration = (float) pG->mp.width * pG->mp.height * 0.000151f;
        }
    }

    pGtop->bFrame ^= true;

    return sceMpegIsEnd(&pG->mp);
}

/*
================
FMVPlatformLoop

Starts the movie again
================
*/
void FMVPlatformLoop(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    sFMVClass *pFMVVar = &gFMVVar;

    sceMpegReset(&pG->mp);

    printf("resetting stream... ");
    strFileReset();
    printf("stream reset\n");

    pG->muxBuffFullness = 0;
    pG->bRestarting = true;

    pG->demuxBuff = pG->rsrcs.demuxBuff;
    pG->demuxBuffPast = pG->demuxBuff + 16;
    pG->demuxBuffPresent = pG->demuxBuff;
    pG->demuxBuffFuture = pG->demuxBuff + 16;

    pG->fileRead = strFileRead;

    {
        int dueTime = *T0_COUNT + 100;

        while (*T0_COUNT < dueTime) {
            fillBuff(0);
        }
    }

    pFMVVar->bEnded = false;
}

/*
================
FMVPlatformTerm

Closes the movie, and frees its memory
================
*/
void FMVPlatformTerm(void)
{
    sFMVPs2Class *pG = &gFMVPs2Var;

    sceMpegReset(&pG->mp);

    sceMpegDelete(&pG->mp);

    strFileClose();

    printf("Freeing FMV resources\n");
    if (pLoadBuffer) {
        MemBlockFree((memHandle *) &pLoadBuffer);
    }
    MemBlockFree((memHandle *) &pG->rsrcs.mpegBuff);
    MemBlockFree((memHandle *) &pG->rsrcs.rgb32);
    MemBlockFree((memHandle *) &pG->rsrcs.path3tag);
    MemBlockFree(&pG->rsrcs.demuxBuff);
    if (pG->bSoundOn) {
        printf("Freeing FMV sound resources\n");
        MemBlockFree((memHandle *) &pG->rsrcs.audioBuff);
        sceSifFreeIopHeap((void *) pG->rsrcs.iopBuff);
        MemBlockFree((memHandle *) &pG->rsrcs.zeroBuff);
        sceSifFreeIopHeap((void *) pG->rsrcs.iopZeroBuff);
        audioDecDelete(&pG->audioDec);
    }

    printf("Freed FMV resources\n");
}

/*
================
loadModule

Loads a module of the I/O processor
================
*/
void loadModule(char *moduleName)
{
    while (sceSifLoadModule(moduleName, 0, "") < 0) {
        printf("Cannot load '%s'\n", moduleName);
    }

    printf("Loaded IOP module '%s'\n", moduleName);
}

/*
================
memalign64

Gets memory on an address that is a multiple of 64. Stops the game if there is none
================
*/
void *memalign64(size_t size, char *desc)
{
    void *ret = NULL;

    MemBlockAllocLoAlign(&ret, size, 64);

    if (!ret) {
        printf("Cannot allocate %d bytes of EE memory for %s\n", size, desc);
        while (1) {
        }
    } else {
        printf("Allocated %7d bytes of  EE memory for %s\n", size, desc);
    }

    return ret;
}

/*
================
iopalloc

Gets memory of the I/O processor. Stops the game if there is none
================
*/
int iopalloc(unsigned int size, char *desc)
{
    void *ret;

    ret = sceSifAllocIopHeap(size);
    if (!ret) {
        printf("Cannot allocate %d bytes of IOP memory for %s\n", size, desc);
        while (1) {
        }
    } else {
        printf("Allocated %7d bytes of IOP memory for %s\n", size, desc);
    }

    return (int) ret;
}

static u8 videoCallbackResult = 0;

/*
================
videoCallback

Puts picture data from the film into the ring buffer. Returns 0 when it has no room for it
================
*/
int videoCallback(sceMpeg *mp, sceMpegCbDataStr *cbstr, void *data)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    int availSpace;
    int spill;

    availSpace = pG->demuxBuffPresent - pG->demuxBuffPast;
    if (availSpace < 0) {
        availSpace += pG->rsrcs.demuxBuffSize;
    }
    if (availSpace == 0 && pG->demuxBuffPresent == pG->demuxBuffFuture) {
        availSpace = pG->rsrcs.demuxBuffSize;
    }
    if (availSpace < cbstr->len) {
        videoCallbackResult = 0;
        return 0;
    }
    spill = pG->demuxBuffPast - pG->demuxBuff + cbstr->len - pG->rsrcs.demuxBuffSize;

    if (spill > 0) {
        memcpy((void *) (((u_int) pG->demuxBuffPast & 0x0FFFFFFF) | 0x20000000), cbstr->data, cbstr->len - spill);
        memcpy((void *) (((u_int) pG->demuxBuff & 0x0FFFFFFF) | 0x20000000), &cbstr->data[cbstr->len - spill], spill);

        pG->demuxBuffPast = pG->demuxBuff + spill;
    } else {
        memcpy((void *) (((u_int) pG->demuxBuffPast & 0x0FFFFFFF) | 0x20000000), cbstr->data, cbstr->len);
        pG->demuxBuffPast += cbstr->len;
    }

    videoCallbackResult = 1;
    return 1;
}

static u8 audioCallbackResult = 0;

/*
================
audioCallback

Puts sound data from the film into the sound's ring buffer. Returns 0 when it has no room for it
================
*/
int audioCallback(sceMpeg *mp, sceMpegCbDataStr *cbstr, void *data)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    u_char *pd0;
    u_char *pd1;
    int d0;
    int d1;
    int spill;

    audioDecBeginPut(&pG->audioDec, &pd0, &d0, &pd1, &d1);

    // without the number of the sound stream
    cbstr->len -= 4;
    cbstr->data += 4;

    if (cbstr->len > d0 + d1) {
        audioCallbackResult = 0;
        return 0;
    }
    spill = cbstr->len - d0;

    if (spill > 0) {
        memcpy(pd0, cbstr->data, cbstr->len - spill);
        memcpy(pd1, &cbstr->data[cbstr->len - spill], spill);
    } else {
        memcpy(pd0, cbstr->data, cbstr->len);
    }

    audioDecEndPut(&pG->audioDec, cbstr->len);

    audioCallbackResult = 1;
    return 1;
}

/*
================
nodataCallback

Sends the next piece of the ring buffer to the image processing unit
================
*/
int nodataCallback(sceMpeg *mp, sceMpegCbData *cbstr, void *data)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    int dmaSize;

    pG->demuxBuffPresent = pG->demuxBuffFuture;

    pG->availData = pG->demuxBuffPast - pG->demuxBuffFuture;
    if (pG->availData < 0) {
        pG->availData += pG->rsrcs.demuxBuffSize;
    }

    if (pG->availData < 256) {
        printf("requesting buffer fill\n");
        fillBuff(0);

        pG->demuxBuffPresent = pG->demuxBuffFuture;

        pG->availData = pG->demuxBuffPast - pG->demuxBuffFuture;
        if (pG->availData < 0) {
            pG->availData += pG->rsrcs.demuxBuffSize;
        }

        if (pG->availData < 256) {
            pG->demuxBuffPresent = pG->demuxBuffFuture;

            pG->availData = pG->demuxBuffPast - pG->demuxBuffFuture;
            if (pG->availData < 0) {
                pG->availData += pG->rsrcs.demuxBuffSize;
            }

            printf("End of stream presumed\n");
            pG->availData += 15;
        }
    }

    dmaSize = pG->availData & ~15;
    if (dmaSize > 2048) {
        dmaSize = 2048;
    }
    if (pG->demuxBuffPresent + dmaSize > pG->demuxBuff + pG->rsrcs.demuxBuffSize) {
        dmaSize = pG->demuxBuff + pG->rsrcs.demuxBuffSize - pG->demuxBuffPresent;
        dmaSize &= ~15;
    }

    *D4_QWC = dmaSize / 16;
    *D4_MADR = (u32) pG->demuxBuffPresent;
    *D4_CHCR = 0x101;

    pG->demuxBuffFuture = pG->demuxBuffPresent + dmaSize;

    if (pG->demuxBuffFuture >= pG->demuxBuff + pG->rsrcs.demuxBuffSize) {
        pG->demuxBuffFuture -= pG->rsrcs.demuxBuffSize;
    }

    return 1;
}

/*
================
backgroundCallback

Fills the buffers while the decoder waits
================
*/
int backgroundCallback(sceMpeg *mp, sceMpegCbData *cbstr, void *data)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    int dueTime;

    dueTime = *T0_COUNT + pG->bgDuration;

    while (*T0_COUNT < dueTime) {
        fillBuff(0);
    }

    return 1;
}

/*
================
errorCallback

Prints an error of the decoder
================
*/
int errorCallback(sceMpeg *mp, sceMpegCbData *cbstr, void *data)
{
    printf("MPEG decoding error: '%s'\n", cbstr->error.errMessage);

    return 1;
}

/*
================
fillBuff

Reads more of the film and takes it apart into pictures and sound. Returns the number of bytes used
================
*/
int fillBuff(int blocking)
{
    sFMVPs2Class *pG = &gFMVPs2Var;
    char *startPos;
    int procBytes;
    int readChunk;

    startPos = gMuxBuff + sizeof(gMuxBuff) - pG->muxBuffFullness;

    if (!pG->muxBuffFullness) {
        printf("buffer empty\n");

        do {
            pG->muxBuffFullness = pG->fileRead(gMuxBuff, sizeof(gMuxBuff));

            if (pG->muxBuffFullness <= 0) {
                if (blocking) {
                    sceGsSyncV(0);
                    printf("blocking load delay\n");
                } else {
                    printf("non-blocking but nothin ready\n");
                    return 0;
                }
            } else {
                printf("Read some (%x)\n", pG->muxBuffFullness);
            }
        } while (pG->muxBuffFullness == 0);

        startPos = gMuxBuff;
    } else if (pG->muxBuffFullness < 2048) {
        memcpy((void *) (((u_int) gMuxBuff & 0x0FFFFFFF) | 0x20000000), startPos, pG->muxBuffFullness);
        printf("Buffer below 2k (0x%x)\n", pG->muxBuffFullness);

        readChunk = sizeof(gMuxBuff) - pG->muxBuffFullness;

        do {
            s32 readBytes;

            // BUG: after a short read the next one asks for as much again and can go past the end of the buffer
            readBytes = pG->fileRead(gMuxBuff + pG->muxBuffFullness, readChunk);
            pG->muxBuffFullness += readBytes;

            if (readBytes <= 0) {
                printf("Read nothing\n");
                return 0;
            }

            printf("Read some (0x%x)\n", readBytes);
        } while (pG->muxBuffFullness < (int) sizeof(gMuxBuff));

        startPos = gMuxBuff;
    }

    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);

    procBytes = sceMpegDemuxPss(&pG->mp, (u_char *) startPos, pG->muxBuffFullness);
    pG->muxBuffFullness -= procBytes;

    return procBytes;
}

/*
================
FMV_PS2_Sound

Sets whether movies have sound
================
*/
void FMV_PS2_Sound(bool onoff)
{
    gFMVPs2Var.bSoundOn = onoff;
}

/*
================
FMV_PS2_DoubleHeight

Sets whether movies are twice as high, and need twice the memory
================
*/
void FMV_PS2_DoubleHeight(bool onoff)
{
    gFMVPs2Var.bDoubleHeight = onoff;
}
