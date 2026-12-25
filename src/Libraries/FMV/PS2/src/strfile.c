// strfile.c -- reads the file of a movie through stream 13

#include "common.h"

static int isStrFileInit = 0;
static int nonBlockReadReq = 0;
static StrFile infile;

/*
================
strFileOpen

Returns 1 when the file is open and its stream plays
================
*/
int strFileOpen(char *filename)
{
    eStreamState state;

    StreamCreateStream(13, 13, 0x80000, STREAM_AUDIO);

    if (StreamOpenSource(13, filename) == -1) {
        return 0;
    }

    printf("About to wait for the stream to open\n");
    state = StreamGetState(13, 1, NULL);
    printf("Have waited\n");
    if (state) {
        return 0;
    }

    StreamPlay(13, 1);

    return 1;
}

/*
================
strFileReset

Stops the stream, and forgets its error
================
*/
int strFileReset(void)
{
    StreamReset(13);
    return 0;
}

/*
================
strFileClose

Closes the file, and frees its stream
================
*/
int strFileClose(void)
{
    StreamStop(13);
    StreamGetState(13, 1, NULL);
    StreamCloseSource(13);
    StreamGetState(13, 1, NULL);
    StreamDestroyStream(13);
    printf("close stream 13\n");

    return 1;
}

/*
================
strFileRead

Returns the number of bytes read, 0 after an error
================
*/
int strFileRead(void *buff, int size)
{
    s32 count;

    FlushCache(WRITEBACK_DCACHE);

    count = StreamPullAudio(13, size, buff);
    if (count == -1) {
        printf("read failed\n");
        return 0;
    }

    printf("read from file %x bytes\n", count);

    return count;
}
