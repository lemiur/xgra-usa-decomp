// audiodec.c -- the film's sound: a ring buffer of samples that the I/O processor plays (from Sony's sample code)

#include "defs.h"

static int audioDecSendToIOP(AudioDec *ad);
static void iopGetArea(int *pd0, int *d0, int *pd1, int *d1, AudioDec *ad, int pos);
static int sendToIOP2area(int pd0, int d0, int pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1);
static int sendToIOP(int dst, u_char *src, int size);
static void changeMasterVolume(u_int val);
static void changeInputVolume(u_int val);

static char _0_buf[2048];

/*
================
oaudioDecCreate

Prepares the sound: one ring here and one on the I/O processor. The state is 0 until the header of the sound is there, 1 before it
starts, 2 while it plays and 3 while it stands still
================
*/
int oaudioDecCreate(AudioDec *ad, u_char *buff, int buffSize, int iopBuffSize)
{
    ad->state = AUDIODEC_INIT;
    ad->hdrCount = 0;
    ad->data = buff;
    ad->put = 0;
    ad->count = 0;
    ad->size = buffSize;
    ad->totalBytes = 0;
    ad->totalBytesSent = 0;

    ad->iopBuffSize = iopBuffSize;
    ad->iopLastPos = 0;
    ad->iopPausePos = 0;

    // the ring on the I/O processor's side
    ad->iopBuff = (int) sceSifAllocSysMemory(0, iopBuffSize, NULL);
    if (!ad->iopBuff) {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }
    printf("IOP memory 0x%08x(size:%d) is allocated\n", ad->iopBuff, iopBuffSize);

    // and a piece of silence, which plays while the film stands still
    ad->iopZero = (int) sceSifAllocSysMemory(0, sizeof(_0_buf), NULL);
    if (!ad->iopZero) {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }
    printf("IOP memory 0x%08x(size:%d) is allocated\n", ad->iopZero, sizeof(_0_buf));

    memset(_0_buf, 0, sizeof(_0_buf));
    sendToIOP(ad->iopZero, _0_buf, sizeof(_0_buf));

    changeMasterVolume(0x3FFF);

    return 1;
}

/*
================
oaudioDecDelete

Ends the sound
================
*/
int oaudioDecDelete(AudioDec *ad)
{
    sceSifFreeIopHeap((void *) ad->iopBuff);
    sceSifFreeIopHeap((void *) ad->iopZero);

    sceSdRemote(1, rSdBlockTrans, 0, SD_TRANS_MODE_STOP, 0, 0);

    changeMasterVolume(0);

    return 1;
}

/*
================
oaudioDecPause

Stops the sound and plays silence, and keeps the place
================
*/
void oaudioDecPause(AudioDec *ad)
{
    int ret;

    ad->state = AUDIODEC_PAUSE;

    changeInputVolume(0);

    ret = sceSdRemote(1, rSdBlockTrans, 0, SD_TRANS_MODE_STOP, 0, 0) & 0xFFFFFF;

    ad->iopPausePos = ret - ad->iopBuff;

    sceSdRemote(1, rSdVoiceTrans, 0, 0, ad->iopZero, 0x4000, sizeof(_0_buf));
}

/*
================
oaudioDecResume

Goes on from there
================
*/
void oaudioDecResume(AudioDec *ad)
{
    changeInputVolume(0x7FFF);

    sceSdRemote(1, rSdBlockTrans, 0, SD_BLOCK_LOOP | SD_TRANS_MODE_WRITE_FROM, ad->iopBuff, ad->iopBuffSize / 1024 * 1024,
            ad->iopBuff + ad->iopPausePos);

    ad->state = AUDIODEC_PLAY;
}

/*
================
oaudioDecStart

Starts the sound
================
*/
void oaudioDecStart(AudioDec *ad)
{
    audioDecResume((SharedAudioDec *) ad);
}

/*
================
oaudioDecReset

Stops the sound, and forgets all of it
================
*/
void oaudioDecReset(AudioDec *ad)
{
    audioDecPause((SharedAudioDec *) ad);

    ad->state = AUDIODEC_INIT;
    ad->hdrCount = 0;
    ad->put = 0;
    ad->count = 0;
    ad->totalBytes = 0;
    ad->totalBytesSent = 0;
    ad->iopLastPos = 0;
    ad->iopPausePos = 0;
}

/*
================
oaudioDecBeginPut

Where there is room for sound, in two pieces. The first bytes are the header
================
*/
void oaudioDecBeginPut(AudioDec *ad, u_char **ptr0, int *len0, u_char **ptr1, int *len1)
{
    int len;

    if (ad->state == AUDIODEC_INIT) {
        *ptr0 = ad->sshd.id + ad->hdrCount;
        *len0 = sizeof(SpuStreamHeader) + sizeof(SpuStreamBody) - ad->hdrCount;
        *ptr1 = ad->data;
        *len1 = ad->size;
    } else {
        len = ad->size - ad->count;

        if (len <= ad->size - ad->put) {
            *ptr0 = &ad->data[ad->put];
            *len0 = len;
            *ptr1 = NULL;
            *len1 = 0;
        } else {
            *ptr0 = &ad->data[ad->put];
            *len0 = ad->size - ad->put;
            *ptr1 = ad->data;
            *len1 = len - (ad->size - ad->put);
        }
    }
}

/*
================
oaudioDecEndPut

Says how much was put there
================
*/
void oaudioDecEndPut(AudioDec *ad, int size)
{
    if (ad->state == AUDIODEC_INIT) {
        int hdr_add = MIN(size, sizeof(SpuStreamHeader) + sizeof(SpuStreamBody) - ad->hdrCount);

        ad->hdrCount += hdr_add;

        if (ad->hdrCount >= sizeof(SpuStreamHeader) + sizeof(SpuStreamBody)) {
            ad->state = AUDIODEC_PRESET;

            printf("-------- audio information --------------------\n");
            printf("[%c%c%c%c]\n"
                    "header size:                            %d\n"
                    "type(0:PCM big, 1:PCM little, 2:ADPCM): %d\n"
                    "sampling rate:                          %dHz\n"
                    "channels:                               %d\n"
                    "interleave size:                        %d\n"
                    "interleave start block address:         %d\n"
                    "interleave end block address:           %d\n",
                    ad->sshd.id[0], ad->sshd.id[1], ad->sshd.id[2], ad->sshd.id[3], ad->sshd.size, ad->sshd.type,
                    ad->sshd.rate, ad->sshd.ch, ad->sshd.interSize, ad->sshd.loopStart, ad->sshd.loopEnd);

            printf("[%c%c%c%c]\ndata size:                              %d\n", ad->ssbd.id[0], ad->ssbd.id[1],
                    ad->ssbd.id[2], ad->ssbd.id[3], ad->ssbd.size);
        }

        size -= hdr_add;
    }
    ad->put = (ad->put + size) % ad->size;
    ad->count += size;
    ad->totalBytes += size;
}

/*
================
oaudioDecIsPreset

Whether the I/O processor has enough to start
================
*/
int oaudioDecIsPreset(AudioDec *ad)
{
    return ad->totalBytesSent >= ad->iopBuffSize;
}

/*
================
audioDecSendToIOP

Sends as much sound to the I/O processor as it has room for. Returns how much
================
*/
static int audioDecSendToIOP(AudioDec *ad)
{
    int pd0;
    int pd1;
    int d0;
    int d1;
    u_char *ps0;
    u_char *ps1;
    int s0;
    int s1;
    int count_sent;
    int countAdj;
    int pos;

    count_sent = 0;

    pos = 0;

    switch (ad->state) {
    case AUDIODEC_INIT:
        return 0;
    case AUDIODEC_PRESET:
        pd0 = ad->iopBuff + ad->totalBytesSent % ad->iopBuffSize;
        d0 = ad->iopBuffSize - ad->totalBytesSent;
        pd1 = 0;
        d1 = 0;
        break;
    case AUDIODEC_PLAY:
        pos = (sceSdRemote(1, rSdBlockTransStatus, 0) & 0xFFFFFF) - ad->iopBuff;

        iopGetArea(&pd0, &d0, &pd1, &d1, ad, pos);
        break;
    case AUDIODEC_PAUSE:
        return 0;
    }
    ps0 = &ad->data[(ad->put - ad->count + ad->size) % ad->size];
    ps1 = ad->data;

    countAdj = ad->count / 1024 * 1024;

    s0 = MIN(ad->data + ad->size - ps0, countAdj);
    s1 = countAdj - s0;

    if (d0 + d1 >= 1024 && s0 + s1 >= 1024) {
        count_sent = sendToIOP2area(pd0, d0, pd1, d1, ps0, s0, ps1, s1);
    }

    ad->count -= count_sent;

    ad->totalBytesSent += count_sent;
    ad->iopLastPos = (ad->iopLastPos + count_sent) % ad->iopBuffSize;

    return count_sent;
}

/*
================
iopGetArea

Where the ring of the I/O processor has room, in two pieces. pos is what it is playing
================
*/
static void iopGetArea(int *pd0, int *d0, int *pd1, int *d1, AudioDec *ad, int pos)
{
    int len = (pos + ad->iopBuffSize - ad->iopLastPos - 1024) % ad->iopBuffSize;

    len = len / 1024 * 1024;

    if (len <= ad->iopBuffSize - ad->iopLastPos) {
        *pd0 = ad->iopBuff + ad->iopLastPos;
        *d0 = len;
        *pd1 = 0;
        *d1 = 0;
    } else {
        *pd0 = ad->iopBuff + ad->iopLastPos;
        *d0 = ad->iopBuffSize - ad->iopLastPos;
        *pd1 = ad->iopBuff;
        *d1 = len - (ad->iopBuffSize - ad->iopLastPos);
    }
}

/*
================
sendToIOP2area

Sends two pieces one behind the other into a space that is in two pieces as well
================
*/
static int sendToIOP2area(int pd0, int d0, int pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1)
{
    if (d0 + d1 < s0 + s1) {
        int diff = s0 + s1 - (d0 + d1);

        if (diff >= s1) {
            s0 -= diff - s1;
            s1 = 0;
        } else {
            s1 -= diff;
        }
    }

    if (s0 >= d0) {
        sendToIOP(pd0, ps0, d0);
        sendToIOP(pd1, &ps0[d0], s0 - d0);
        sendToIOP(pd1 + s0 - d0, ps1, s1);
    } else {
        if (s1 >= d0 - s0) {
            sendToIOP(pd0, ps0, s0);
            sendToIOP(pd0 + s0, ps1, d0 - s0);
            sendToIOP(pd1, &ps1[d0] - s0, s1 - (d0 - s0));
        } else {
            sendToIOP(pd0, ps0, s0);
            sendToIOP(pd0 + s0, ps1, s1);
        }
    }
    return s0 + s1;
}

/*
================
sendToIOP

Sends sound to an address of the I/O processor, and waits until it is there
================
*/
static int sendToIOP(int dst, u_char *src, int size)
{
    sceSifDmaData transData;
    int did;

    if (size <= 0) {
        return 0;
    }

    transData.data = (u_int) src;
    transData.addr = dst;
    transData.size = size;
    transData.mode = 0;
    FlushCache(WRITEBACK_DCACHE);

    did = sceSifSetDma(&transData, 1);

    while (sceSifDmaStat(did) >= 0) {
    }

    return size;
}

/*
================
changeMasterVolume

Sets how loud all is
================
*/
static void changeMasterVolume(u_int val)
{
    int i;

    for (i = 0; i < 2; i++) {
        sceSdRemote(1, rSdSetParam, i | SD_P_MVOLL, val);
        sceSdRemote(1, rSdSetParam, i | SD_P_MVOLR, val);
    }
}

/*
================
changeInputVolume

Sets how loud the sound of the film is
================
*/
static void changeInputVolume(u_int val)
{
    sceSdRemote(1, rSdSetParam, SD_P_BVOLL, val);
    sceSdRemote(1, rSdSetParam, SD_P_BVOLR, val);
}
