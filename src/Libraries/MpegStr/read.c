// read.c -- hands the film's video and sound, as they come out of the file, to their decoders (from Sony's sample code)

#include "defs.h"

static int copy2area(u_char *pd0, int d0, u_char *pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1);

/*
================
ovideoCallback

The decoder calls it with each piece of video that it finds in the file: goes to the ring of compressed video
================
*/
int ovideoCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data)
{
    ReadBuf *rb = data;
    u_char *ps0 = str->data;
    int s0 = MIN(rb->data + rb->size - ps0, str->len);
    int s1 = str->len - s0;
    u_char *pd0;
    u_char *pd1;
    int d0;
    int d1;
    int len;

    videoDecBeginPut(&videoDec, &pd0, &d0, &pd1, &d1);

    len = copy2area(UncAddr(pd0), d0, UncAddr(pd1), d1, ps0, s0, rb->data, s1);

    if (len > 0) {
        if (!videoDecPutTs(&videoDec, str->pts, str->dts, pd0, len)) {
            ErrMessage("pts buffer overflow\n");
        }
    }

    videoDecEndPut(&videoDec, len);

    return len > 0;
}

/*
================
pcmCallback

The same for the sound
================
*/
int pcmCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data)
{
    ReadBuf *rb = data;
    u_char *ps0 = str->data;
    int s0;
    int s1;
    u_char *pd0;
    u_char *pd1;
    int d0;
    int d1;
    int len;
    int ret;

    // the first 4 bytes are the header of the stream
    ps0 += 4;
    if (ps0 >= rb->data + rb->size) {
        ps0 -= rb->size;
    }
    len = str->len - 4;

    s0 = MIN(rb->data + rb->size - ps0, len);
    s1 = len - s0;

    audioDecBeginPut((SharedAudioDec *) &audioDec, &pd0, &d0, &pd1, &d1);
    ret = copy2area(pd0, d0, pd1, d1, ps0, s0, rb->data, s1);
    audioDecEndPut((SharedAudioDec *) &audioDec, ret);

    return ret > 0;
}

/*
================
copy2area

Copies two pieces one behind the other into a space that is in two pieces as well
================
*/
static int copy2area(u_char *pd0, int d0, u_char *pd1, int d1, u_char *ps0, int s0, u_char *ps1, int s1)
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
