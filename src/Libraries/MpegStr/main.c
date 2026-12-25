// main.c -- plays a film of the disc on the whole screen: reading, the threads and the end (from Sony's sample code)

#include "defs.h"

static u_int movie(char *name);
static int readMpeg(VideoDec *vd, ReadBuf *rb, StrFile *file);
static int isAudioOK(void);
static void initAll(char *bsfilename);
static void termAll(void);
static void defMain(void);

int audioDecSendToIOP(SharedAudioDec *ad);    // the other film player's, in Libraries/FMV/PS2/src/audiodec.c

static VoData *voBufData = NULL;
static VoTag *voBufTag = NULL;
ReadBuf *pReadBuf = NULL;
static u_long128 *viBufData = NULL;
int isWithAudio = 1;
char *commandname = NULL;
char *VERSION = "1.2";
int exitAllowedAfterFrames = 0;
int mpegstr_disp_width = 640;
int mpegstr_disp_height = 480;
VoBuf voBuf;
static u_long128 viBufTag[257];
static u_char *mpegWork;
static char defStack[2048];
static u_char audioBuff[49152];
static char videoDecStack[16384];
static TimeStamp timeStamp[512];
int videoDecTh;
int defaultTh;
StrFile infile;
VideoDec videoDec;
AudioDec audioDec;
int frd;
u_int controller_val;
sceGsDBuff db;

/*
================
mpegStrPlay

Plays a film. sceTvMode is 2 for NTSC and 3 for PAL. A button ends the film once exitMS have passed
================
*/
int mpegStrPlay(char *movieFilename, int bAudio, int sceTvMode, int exitMS, int offsetX, int offsetY)
{
    static int initOnce = 0;

    if (sceTvMode == SCE_GS_PAL) {
        exitAllowedAfterFrames = exitMS / 40;
        mpegstr_disp_height = 512;
    } else {
        exitAllowedAfterFrames = exitMS / 32;
        mpegstr_disp_height = 480;
    }

    ChangeThreadPriority(GetThreadId(), 1);

    if (!initOnce) {
        sceSifInitIopHeap();
        initOnce = 1;
    }

    isWithAudio = bAudio;

    sceGsResetPath();
    sceDmaReset(1);

    sceGsResetGraph(0, SCE_GS_INTERLACE, sceTvMode, SCE_GS_FRAME);

    clearGsMem(0, 0, 0, mpegstr_disp_width, mpegstr_disp_height);

    sceGsSetDefDBuff(&db, SCE_GS_PSMCT32, mpegstr_disp_width, mpegstr_disp_height / 2, 0, 0, SCE_GS_CLEAR);

    db.disp[0].display.DX += offsetX * 4;
    db.disp[1].display.DX += offsetX * 4;

    db.disp[0].display.DY += offsetY;
    db.disp[1].display.DY += offsetY;

    FlushCache(WRITEBACK_DCACHE);

    movie(movieFilename);

    clearGsMem(0, 0, 0, mpegstr_disp_width, mpegstr_disp_height);
    sceGsSyncV(0);

    return 0;
}

/*
================
mpegAllocateShite

Gets the memory
================
*/
void mpegAllocateShite(void)
{
    MemBlockAllocHiAlign((memHandle *) &voBufData, 2 * sizeof(VoData), 64);
    MemBlockAllocHiAlign((memHandle *) &voBufTag, 2 * sizeof(VoTag), 64);
    MemBlockAllocHiAlign((memHandle *) &mpegWork, 640 * 512 * 9 / 2 + 5992, 64);
    MemBlockAllocHiAlign((memHandle *) &pReadBuf, sizeof(ReadBuf), 64);
    MemBlockAllocHiAlign((memHandle *) &viBufData, 256 * 2048, 64);
}

/*
================
mpegFreeShite

Frees it
================
*/
void mpegFreeShite(void)
{
    MemBlockFree((memHandle *) &voBufData);
    MemBlockFree((memHandle *) &voBufTag);
    MemBlockFree((memHandle *) &mpegWork);
    MemBlockFree((memHandle *) &pReadBuf);
    MemBlockFree((memHandle *) &viBufData);
}

/*
================
movie

Plays the film with all that belongs to it
================
*/
static u_int movie(char *name)
{
    static int count = 0;    // unused in the original as well

    mpegAllocateShite();

    initAll(name);

    readMpeg(&videoDec, pReadBuf, &infile);

    termAll();

    mpegFreeShite();

    return controller_val;
}

/*
================
readMpeg

The loop of the film: reads the file, hands it to the decoders and starts the display
================
*/
static int readMpeg(VideoDec *vd, ReadBuf *rb, StrFile *file)
{
    u_char *put_ptr;
    u_char *get_ptr;
    int putsize;
    int getsize;
    int readrest = file->size;
    int writerest = file->size;
    int count;
    int proceed;
    int isStarted = 0;
    u_int pushed;
    u_char cdata[32];    // unused in the original as well

    while (writerest > 4 && videoDecGetState(vd) != VIDEODEC_ENDED) {
        InputPadUpdateState();
        pushed = InputPadIsAnyButtonHit(0) | InputPadIsAnyButtonHit(1) | InputPadIsAnyButtonHit(2) | InputPadIsAnyButtonHit(3);

        if (pushed && vd->mpeg.frameCount > exitAllowedAfterFrames) {
            videoDecAbort(&videoDec);
        }

        putsize = readBufBeginPut(rb, &put_ptr);
        if (readrest > 0 && putsize >= 65536) {
            count = ostrFileRead(file, put_ptr, 65536);
            readBufEndPut(rb, count);
            readrest -= count;
        }

        switchThread();

        getsize = readBufBeginGet(rb, &get_ptr);
        if (getsize > 0) {
            proceed = sceMpegDemuxPssRing(&vd->mpeg, get_ptr, getsize, rb->data, rb->size);
            readBufEndGet(rb, proceed);
            writerest -= proceed;
        }

        if (isWithAudio) {
            proceedAudio();
        }

        // wait until the pictures' ring is full and the I/O processor has enough sound
        if (!isStarted && voBufIsFull(&voBuf) && isAudioOK()) {
            startDisplay(1);
            if (isWithAudio) {
                oaudioDecStart(&audioDec);
            }
            isStarted = 1;
        }
    }

    while (!videoDecFlush(vd)) {
        switchThread();
    }

    while (!videoDecIsFlushed(vd) && videoDecGetState(vd) != VIDEODEC_ENDED) {
        switchThread();
    }

    endDisplay();
    if (isWithAudio) {
        oaudioDecReset(&audioDec);
    }

    clearGsMem(0, 0, 0, mpegstr_disp_width, mpegstr_disp_height);

    return 1;
}

/*
================
switchThread

Lets the other threads run
================
*/
void switchThread(void)
{
    RotateThreadReadyQueue(1);
}

/*
================
isAudioOK

Whether there is enough sound to start
================
*/
static int isAudioOK(void)
{
    return isWithAudio ? oaudioDecIsPreset(&audioDec) : 1;
}

/*
================
initAll

Prepares the decoders, starts the threads and opens the file
================
*/
static void initAll(char *bsfilename)
{
    struct ThreadParam th_param;

    *D_CTRL |= 0x3;
    *D_STAT = 0x4;

    readBufCreate(pReadBuf);

    sceMpegInit();
    videoDecCreate(&videoDec, mpegWork, 640 * 512 * 9 / 2 + 5992, viBufData, viBufTag, 256, timeStamp, 512);

    if (isWithAudio) {
        sceSdRemoteInit();
        sceSdRemote(1, rSdInit, 0);
        oaudioDecCreate(&audioDec, audioBuff, sizeof(audioBuff), 0x6000);
    }

    videoDecSetStream(&videoDec, sceMpegStrM2V, 0, ovideoCallback, pReadBuf);
    if (isWithAudio) {
        videoDecSetStream(&videoDec, sceMpegStrPCM, 0, pcmCallback, pReadBuf);
    }

    voBufCreate(&voBuf, UncAddr(voBufData), voBufTag, 2);

    // a thread that runs when the others wait
    th_param.entry = defMain;
    th_param.stack = defStack;
    th_param.stackSize = sizeof(defStack);
    th_param.initPriority = 1;
    th_param.gpReg = &_gp;
    th_param.option = 0;
    defaultTh = CreateThread(&th_param);
    StartThread(defaultTh, NULL);

    // and one for the decoder
    th_param.entry = videoDecMain;
    th_param.stack = videoDecStack;
    th_param.stackSize = sizeof(videoDecStack);
    th_param.initPriority = 1;
    th_param.gpReg = &_gp;
    th_param.option = 0;
    videoDecTh = CreateThread(&th_param);
    StartThread(videoDecTh, &videoDec);

    while (!ostrFileOpen(&infile, bsfilename)) {
        printf("Can't Open file %s\n", bsfilename);
    }

    videoDec.hid_vblank = AddIntcHandler(INTC_VBLANK_S, vblankHandler, 0);
    EnableIntc(INTC_VBLANK_S);

    videoDec.hid_endimage = AddDmacHandler(DMAC_GIF, handler_endimage, 0);
    EnableDmac(DMAC_GIF);
}

/*
================
termAll

Ends all that
================
*/
static void termAll(void)
{
    readBufDelete(pReadBuf);
    voBufDelete(&voBuf);

    TerminateThread(videoDecTh);
    DeleteThread(videoDecTh);

    TerminateThread(defaultTh);
    DeleteThread(defaultTh);

    DisableDmac(DMAC_GIF);
    RemoveDmacHandler(DMAC_GIF, videoDec.hid_endimage);

    DisableIntc(INTC_VBLANK_S);
    RemoveIntcHandler(INTC_VBLANK_S, videoDec.hid_vblank);

    videoDecDelete(&videoDec);

    if (isWithAudio) {
        oaudioDecDelete(&audioDec);
    }
    ostrFileClose(&infile);
}

/*
================
defMain

The thread that runs when the others wait
================
*/
static void defMain(void)
{
    while (1) {
        switchThread();
    }
}

/*
================
ErrMessage

Prints an error
================
*/
void ErrMessage(char *message)
{
    printf("[ Error ] %s\n", message);
}

/*
================
usage

The help text of Sony's sample program
================
*/
static void usage(void)
{
    printf("usage: run %s [options] pss_file         (version %s)\n"
            "    < options >\n"
            "        -noaudio               decode video only\n"
            "        -help\n"
            "\n"
            "    < pss_file >\n"
            "\n"
            "        = from HD =\n"
            "        dir/file.pss           -> host0:dir/file.pss\n"
            "        host0:dir/file.pss     -> host0:dir/file.pss\n"
            "\n"
            "        = from CD/DVD =\n"
            "        cdrom0:\\dir\\file.pss;1 -> cdrom0:\\DIR\\FILE.PSS;1\n"
            "        cdrom0:/dir/file.pss;1 -> cdrom0:\\DIR\\FILE.PSS;1\n"
            "        cdrom0:/dir/file.pss   -> cdrom0:\\DIR\\FILE.PSS;1\n"
            "\n"
            "    < operations >\n"
            "\tcircle:  repeat\n"
            "\tcross:   quit\n"
            "\tsquare:  pause\n", commandname, VERSION);
}

/*
================
proceedAudio

Sends sound to the I/O processor
================
*/
void proceedAudio(void)
{
    // the game's other film player has a function of this name, and the linker took that one
    audioDecSendToIOP((SharedAudioDec *) &audioDec);
}
