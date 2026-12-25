// videodec.c -- the film's decoder thread, and the callbacks of Sony's decoder (from Sony's sample code)

#include "defs.h"

static int cpy2area(u_char *pd0, int d0, u_char *pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1);

/*
================
DmaAddr

The address as the DMA controller takes it
================
*/
inline void *DmaAddr(void *val)
{
    return (void *) ((u_int) val & 0x0FFFFFFF);
}

/*
================
UncAddr

The same memory, past the data cache
================
*/
inline void *UncAddr(void *val)
{
    return (void *) (((u_int) val & 0x0FFFFFFF) | 0x20000000);
}

/*
================
videoDecCreate

Starts the decoder with the memory for it and for the ring of compressed video
================
*/
int videoDecCreate(VideoDec *vd, u_char *mpegWork, int mpegWorkSize, u_long128 *data, u_long128 *tag, int tagSize,
        TimeStamp *pts, int n_pts)
{
    sceMpegCreate(&vd->mpeg, mpegWork, mpegWorkSize);

    sceMpegAddCallback(&vd->mpeg, sceMpegCbError, mpegError, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbNodata, mpegNodata, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbStopDMA, mpegStopDMA, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbRestartDMA, mpegRestartDMA, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbTimeStamp, mpegTS, NULL);

    videoDecReset(vd);

    viBufCreate(&vd->vibuf, data, tag, tagSize, pts, n_pts);

    return 1;
}

/*
================
videoDecSetDecodeMode

Sets how many of the three kinds of pictures are decoded
================
*/
void videoDecSetDecodeMode(VideoDec *vd, int ni, int np, int nb)
{
    sceMpegSetDecodeMode(&vd->mpeg, ni, np, nb);
}

/*
================
videoDecSetStream

Sets the function that gets a stream of the file
================
*/
int videoDecSetStream(VideoDec *vd, int strType, int ch, sceMpegCallback cb, void *data)
{
    sceMpegAddStrCallback(&vd->mpeg, strType, ch, cb, data);
    return 1;
}

/*
================
videoDecBeginPut

Where in the ring there is room, in two pieces
================
*/
void videoDecBeginPut(VideoDec *vd, u_char **ptr0, int *len0, u_char **ptr1, int *len1)
{
    viBufBeginPut(&vd->vibuf, ptr0, len0, ptr1, len1);
}

/*
================
videoDecEndPut

Says how much was put there
================
*/
void videoDecEndPut(VideoDec *vd, int size)
{
    viBufEndPut(&vd->vibuf, size);
}

/*
================
videoDecReset

The state is 0 while the film runs, 1 when it was stopped, 2 when all of it was read and 3 at its end
================
*/
void videoDecReset(VideoDec *vd)
{
    vd->state = VIDEODEC_RUNS;
}

/*
================
videoDecDelete

Ends the decoder
================
*/
int videoDecDelete(VideoDec *vd)
{
    viBufDelete(&vd->vibuf);
    sceMpegDelete(&vd->mpeg);
    return 1;
}

/*
================
videoDecAbort

Stops the film
================
*/
void videoDecAbort(VideoDec *vd)
{
    vd->state = VIDEODEC_ABORTED;
}

/*
================
videoDecGetState

The state, see videoDecReset
================
*/
u_int videoDecGetState(VideoDec *vd)
{
    return vd->state;
}

/*
================
videoDecSetState

Sets the state, and returns the old one
================
*/
u_int videoDecSetState(VideoDec *vd, u_int state)
{
    u_int old = vd->state;

    vd->state = state;

    return old;
}

/*
================
videoDecPutTs

Remembers the time of a piece of video
================
*/
int videoDecPutTs(VideoDec *vd, long pts_val, long dts_val, u_char *start, int len)
{
    TimeStamp ts;

    ts.pts = pts_val;
    ts.dts = dts_val;
    ts.pos = start - (u_char *) vd->vibuf.data;
    ts.len = len;
    return viBufPutTs(&videoDec.vibuf, &ts);
}

/*
================
videoDecInputCount

How many bytes the ring has
================
*/
int videoDecInputCount(VideoDec *vd)
{
    return viBufCount(&vd->vibuf);
}

/*
================
videoDecInputSpaceCount

How many bytes there is room for
================
*/
int videoDecInputSpaceCount(VideoDec *vd)
{
    u_char *ptr0;
    u_char *ptr1;
    int len0;
    int len1;

    videoDecBeginPut(vd, &ptr0, &len0, &ptr1, &len1);

    return len0 + len1;
}

/*
================
videoDecFlush

Ends the video with the code for it. Returns 0 if there is no room
================
*/
int videoDecFlush(VideoDec *vd)
{
    u_char *pd0;
    u_char *pd1;
    u_char seq_end_code[4] = { 0x00, 0x00, 0x01, 0xB7 };
    int d0;
    int d1;
    int len;

    videoDecBeginPut(vd, &pd0, &d0, &pd1, &d1);

    if (d0 + d1 < 4) {
        return 0;
    }

    len = cpy2area(UncAddr(pd0), d0, UncAddr(pd1), d1, seq_end_code, 4, NULL, 0);

    videoDecEndPut(&videoDec, len);

    viBufFlush(&vd->vibuf);

    if (vd->state == VIDEODEC_RUNS) {
        vd->state = VIDEODEC_FLUSHED;
    }

    return 1;
}

/*
================
videoDecIsFlushed

Whether all that was read has been shown
================
*/
int videoDecIsFlushed(VideoDec *vd)
{
    return videoDecInputCount(vd) == 0 && sceMpegIsRefBuffEmpty(&vd->mpeg);
}

/*
================
videoDecMain

The thread of the decoder: decodes the film, and waits until all pictures have been shown
================
*/
void videoDecMain(VideoDec *vd)
{
    viBufReset(&vd->vibuf);

    voBufReset(&voBuf);

    decBs0(vd);

    while (voBuf.count) {
    }

    videoDecSetState(vd, VIDEODEC_ENDED);
}

/*
================
decBs0

Decodes the film. Returns -1 if it was stopped
================
*/
int decBs0(VideoDec *vd)
{
    VoData *voData;
    int ret;
    int status = 1;

    while (!sceMpegIsEnd(&vd->mpeg)) {
        if (videoDecGetState(vd) == VIDEODEC_ABORTED) {
            status = -1;
            printf("decode thread: aborted\n");
            break;
        }

        while ((voData = voBufGetData(&voBuf)) == NULL) {
            switchThread();
        }

        ret = sceMpegGetPicture(&vd->mpeg, (sceIpuRGB32 *) voData, 1280);
        if (ret < 0) {
            ErrMessage("sceMpegGetPicture() decode error");
        }

        if (vd->mpeg.frameCount == 0) {
            int i;
            int image_w;
            int image_h;

            image_w = vd->mpeg.width;
            image_h = vd->mpeg.height;

            for (i = 0; i < voBuf.size; i++) {
                setImageTag(voBuf.tag[i].v[0], &voBuf.data[i], 0, image_w, image_h);
                setImageTag(voBuf.tag[i].v[1], &voBuf.data[i], 1, image_w, image_h);
            }
        }

        voBufIncCount(&voBuf);

        switchThread();
    }

    sceMpegReset(&vd->mpeg);

    return status;
}

/*
================
mpegError

Prints an error of the decoder
================
*/
int mpegError(sceMpeg *mp, sceMpegCbDataError *cberror, void *anyData)
{
    printf("%s\n", cberror->errMessage);
    return 1;
}

/*
================
mpegNodata

The decoder needs more video
================
*/
int mpegNodata(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData)
{
    switchThread();
    viBufAddDMA(&videoDec.vibuf);
    return 1;
}

/*
================
mpegStopDMA

The decoder wants the image processing unit for itself
================
*/
int mpegStopDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData)
{
    viBufStopDMA(&videoDec.vibuf);
    return 1;
}

/*
================
mpegRestartDMA

The decoder gives it back
================
*/
int mpegRestartDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData)
{
    viBufRestartDMA(&videoDec.vibuf);
    return 1;
}

/*
================
mpegTS

Tells the decoder the time of the picture
================
*/
int mpegTS(sceMpeg *mp, sceMpegCbDataTimeStamp *cbts, void *anyData)
{
    TimeStamp ts;

    viBufGetTs(&videoDec.vibuf, &ts);
    cbts->pts = ts.pts;
    cbts->dts = ts.dts;
    return 1;
}

/*
================
cpy2area

Copies two pieces one behind the other into a space that is in two pieces as well
================
*/
static int cpy2area(u_char *pd0, int d0, u_char *pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1)
{
    if (d0 + d1 < s0 + s1) {
        return 0;
    }

    if (s0 >= d0) {
        memcpy(pd0, ps0, d0);
        memcpy(pd1, ps0 + d0, s0 - d0);
        memcpy(pd1 + s0 - d0, ps1, s1);
    } else {
        if (s1 >= d0 - s0) {
            memcpy(pd0, ps0, s0);
            memcpy(pd0 + s0, ps1, d0 - s0);
            memcpy(pd1, ps1 + d0 - s0, s1 - (d0 - s0));
        } else {
            memcpy(pd0, ps0, s0);
            memcpy(pd0 + s0, ps1, s1);
        }
    }

    return s0 + s1;
}
