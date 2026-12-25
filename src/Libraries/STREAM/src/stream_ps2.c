// stream_ps2.c -- streams files and sound through the I/O processor

#include "common.h"

eStreamSource gSource;
static sceSifClientData gStreamsifData;

/*
================
StreamFilenameCopy

Copies a name in the form that the source wants: in capitals and with backslashes
================
*/
void StreamFilenameCopy(char *output, char *input)
{
    char c;

    c = *input;
    if (gSource == STREAM_NET) {
        if (c == '/' || c == '\\') {
            input++;
        }
    } else {
        if (gSource == STREAM_CD) {
            if (c != '/' && c != '\\') {
                *output++ = '\\';
            }
        }
    }
    while ((c = *input++) != 0) {
        if (c == '/') {
            c = '\\';
        } else {
            if (c >= 'a' && c <= 'z') {
                c -= 32;
            }
        }
        *output++ = c;
    }
    *output = '\0';
}

/*
================
StreamInit

Starts the streams on the I/O processor. The functions here only pass their parameters on to it
================
*/
s32 StreamInit(s32 numStreams, s32 numSources, eStreamSource source, s32 dataBufferSize)
{
    sStreamIRXInitDesc id;

    while (1) {
        if (sceSifBindRpc(&gStreamsifData, 0x80015689, 0) < 0) {
            printf("Could not bind the RPC interface for streaming\n");

            return -1;
        }

        if (gStreamsifData.serve) {
            break;
        }
    }

    id.streams = numStreams;
    id.sources = numSources;
    id.filesource = source;
    id.dataFileBufferSize = dataBufferSize;

    gSource = source;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_INIT, 0, &id, sizeof(id), &id, sizeof(id), NULL, NULL);

    if (id.streams != numStreams) {
        return -1;
    }

    return numStreams;
}

/*
================
StreamCreateStream

Makes a stream with a buffer
================
*/
s32 StreamCreateStream(s32 stream, s32 source, s32 size, eStreamType type)
{
    sStreamIRXStreamDesc sd;

    sd.stream = stream;
    sd.source = source;
    sd.type = type;
    sd.size = size;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_CREATE, 0, &sd, sizeof(sd), &sd, sizeof(sd), NULL, NULL);

    if (sd.stream == STREAM_ERROR_ALREADY_CREATED) {
        printf("\n #################################\n"
                "####                           ####\n"
                "####   STREAM ALREADY EXISTS   ####\n"
                "####                           ####\n"
                " #################################\n\n");

        return stream;
    }

    if (sd.stream < 0) {
        return -1;
    }

    printf("created stream %d\n", stream);

    return sd.stream;
}

/*
================
StreamDestroyStream

Frees it
================
*/
s32 StreamDestroyStream(s32 stream)
{
    sStreamIRXStreamNoDesc snd;

    snd.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_DESTROY, 0, &snd, sizeof(snd), &snd, sizeof(snd), NULL, NULL);

    if (snd.stream < 0) {
        printf("Failed to destroy stream %d\n", stream);

        return -1;
    }

    return snd.stream;
}

/*
================
StreamOpenSource

Opens a file with many entries in a stream
================
*/
s32 StreamOpenSource(s32 stream, char *pFilename)
{
    sStreamIRXOpenSource os;

    os.stream = stream;

    StreamFilenameCopy(os.filename, pFilename);

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_OPEN_SOURCE, 0, &os, sizeof(os), &os, sizeof(os), NULL, NULL);

    if (os.stream < 0) {
        return -1;
    }

    return os.stream;
}

/*
================
StreamCloseSource

Closes it
================
*/
s32 StreamCloseSource(s32 stream)
{
    sStreamIRXStreamNoDesc snd;

    snd.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_CLOSE_SOURCE, 0, &snd, sizeof(snd), &snd, sizeof(snd), NULL, NULL);

    if (snd.stream < 0) {
        return -1;
    }

    return snd.stream;
}

/*
================
StreamGetState

What a stream is doing. With block set it waits until that is done
================
*/
eStreamState StreamGetState(s32 stream, s32 block, s32 *percentage)
{
    sStreamIRXStreamState ss;

    ss.stream = stream;
    ss.block = block;
    ss.delay = 1000;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_STATE, 0, &ss, sizeof(ss), &ss, sizeof(ss), NULL, NULL);

    if (ss.stream < 0) {
        return STREAM_ERROR_SOURCE_NOT_FOUND;
    }

    if (percentage) {
        *percentage = ss.percentage;
    }

    return ss.state;
}

/*
================
StreamGetStateFast

The same with a shorter delay
================
*/
eStreamState StreamGetStateFast(s32 stream, s32 block, s32 *percentage)
{
    sStreamIRXStreamState ss;

    ss.stream = stream;
    ss.block = block;
    ss.delay = 100;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_STATE, 0, &ss, sizeof(ss), &ss, sizeof(ss), NULL, NULL);

    if (ss.stream < 0) {
        return STREAM_ERROR_SOURCE_NOT_FOUND;
    }

    if (percentage) {
        *percentage = ss.percentage;
    }

    return ss.state;
}

/*
================
StreamGetSize

The size of an entry by its name
================
*/
s32 StreamGetSize(s32 stream, char *filename)
{
    sStreamIRXGetSize gs;

    gs.stream = stream;
    strcpy(gs.filename, filename);

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_SIZE, 0, &gs, sizeof(gs), &gs, sizeof(gs), NULL, NULL);

    if (gs.stream < 0) {
        return -1;
    }

    return gs.size;
}

/*
================
StreamGetEntrySize

The size of an entry by its number
================
*/
s32 StreamGetEntrySize(s32 stream, u32 entry)
{
    sStreamIRXGetEntrySize gs;

    gs.stream = stream;
    gs.entry = entry;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_ENTRY_SIZE, 0, &gs, sizeof(gs), &gs, sizeof(gs), NULL, NULL);

    if (gs.stream < 0) {
        return -1;
    }

    return gs.size;
}

/*
================
StreamReadSource

Starts to read an entry by its name
================
*/
s32 StreamReadSource(s32 stream, char *filename, void *pDst)
{
    sStreamIRXReadSource r;

    FlushCache(WRITEBACK_DCACHE);

    r.stream = stream;
    strcpy(r.filename, filename);
    r.eeMemLocation = (u32) pDst;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_READ_SOURCE, 0, &r, sizeof(r), &r, sizeof(r), NULL, NULL);

    if (r.stream < 0) {
        return -1;
    }

    return r.stream;
}

/*
================
StreamReadEntrySource

Starts to read an entry by its number
================
*/
s32 StreamReadEntrySource(s32 stream, u32 entry, void *pDst)
{
    sStreamIRXReadEntrySource re;

    FlushCache(WRITEBACK_DCACHE);

    re.stream = stream;
    re.entry = entry;
    re.eeMemLocation = (u32) pDst;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_READ_ENTRY, 0, &re, sizeof(re), &re, sizeof(re), NULL, NULL);

    if (re.stream < 0) {
        return -1;
    }

    return re.stream;
}

/*
================
StreamOpenFile

Opens a single file in a stream
================
*/
s32 StreamOpenFile(s32 stream, char *filename)
{
    sStreamIRXOpenSource os;

    os.stream = stream;

    StreamFilenameCopy(os.filename, filename);

    printf("sending request for file : %s\n", os.filename);

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_OPEN_FILE, 0, &os, sizeof(os), &os, sizeof(os), NULL, NULL);

    if (os.stream < 0) {
        return -1;
    }

    return os.stream;
}

/*
================
StreamCloseFile

Closes it
================
*/
s32 StreamCloseFile(s32 stream)
{
    sStreamIRXStreamNoDesc snd;

    snd.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_CLOSE_FILE, 0, &snd, sizeof(snd), &snd, sizeof(snd), NULL, NULL);

    if (snd.stream < 0) {
        return -1;
    }

    return snd.stream;
}

/*
================
StreamReadFile

Starts to read a part of it
================
*/
s32 StreamReadFile(s32 stream, u32 start, u32 count, void *pDst)
{
    sStreamIRXReadFile rf;

    FlushCache(WRITEBACK_DCACHE);

    rf.stream = stream;
    rf.start = start;
    rf.count = count;
    rf.eeMemLocation = (u32) pDst;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_READ_FILE, 0, &rf, sizeof(rf), &rf, sizeof(rf), NULL, NULL);

    if (rf.stream < 0) {
        return -1;
    }

    return rf.stream;
}

/*
================
StreamContinue

Goes on with reading behind the last part
================
*/
s32 StreamContinue(s32 stream, u32 count, void *pDst)
{
    sStreamIRXReadFile rf;

    FlushCache(WRITEBACK_DCACHE);

    rf.stream = stream;
    rf.start = 0;
    rf.count = count;
    rf.eeMemLocation = (u32) pDst;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_CONTINUE, 0, &rf, sizeof(rf), &rf, sizeof(rf), NULL, NULL);

    if (rf.stream < 0) {
        return -1;
    }

    return rf.stream;
}

/*
================
StreamGetFileSize

The size of it
================
*/
s32 StreamGetFileSize(s32 stream)
{
    sStreamIRXGetFileSize gfs;

    gfs.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_FILE_SIZE, 0, &gfs, sizeof(gfs), &gfs, sizeof(gfs), NULL, NULL);

    if (gfs.stream < 0) {
        return -1;
    }

    return gfs.size;
}

/*
================
StreamReset

Stops a stream, and forgets its error
================
*/
s32 StreamReset(s32 stream)
{
    sStreamIRXStreamNoDesc snod;

    snod.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_RESET, 0, &snod, sizeof(snod), &snod, sizeof(snod), NULL, NULL);

    if (snod.stream < 0) {
        return -1;
    }

    return snod.stream;
}

/*
================
StreamGetFileBothSizes

The size of the file, and in pUncSize the size of its contents once unpacked
================
*/
s32 StreamGetFileBothSizes(s32 stream, s32 *pUncSize)
{
    sStreamIRXGetFileSize gfs;

    gfs.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_FILE_SIZE, 0, &gfs, sizeof(gfs), &gfs, sizeof(gfs), NULL, NULL);

    if (gfs.stream < 0) {
        return -1;
    }

    *pUncSize = gfs.uncSize;

    return gfs.size;
}

/*
================
StreamGobbleAudio

Skips the next bytes of a sound
================
*/
s32 StreamGobbleAudio(s32 stream, s32 bytes)
{
    sStreamIRXGobbleAudio ga;

    ga.stream = stream;
    ga.bytes = bytes;
    ga.eeMemLocation = 0;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_PULL_AUDIO, 0, &ga, sizeof(ga), &ga, sizeof(ga), NULL, NULL);

    if (ga.stream < 0) {
        return -1;
    }

    return ga.stream;
}

/*
================
StreamPullAudio

Reads the next bytes of a sound
================
*/
s32 StreamPullAudio(s32 stream, s32 bytes, void *pData)
{
    sStreamIRXGobbleAudio ga;

    FlushCache(WRITEBACK_DCACHE);

    ga.stream = stream;
    ga.bytes = bytes;
    ga.eeMemLocation = (u32) pData;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_PULL_AUDIO, 0, &ga, sizeof(ga), &ga, sizeof(ga), NULL, NULL);

    if (ga.stream < 0) {
        return -1;
    }

    return ga.bytes;
}

/*
================
StreamOpenFromBank

Opens a sound of a bank, and gives its length and format
================
*/
s32 StreamOpenFromBank(s32 stream, char *filename, u32 *samples, u16 *channels, u16 *rate)
{
    sStreamIRXOpenSource os;

    os.stream = stream;
    strcpy(os.filename, filename);

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_OPEN_FROM_BANK, 0, &os, sizeof(os), &os, sizeof(os), NULL, NULL);

    if (os.stream < 0) {
        printf("STRM: Gobble failed\n");
        __asm__("break 1");

        return -1;
    }

    if (samples) {
        *samples = os.samples;
    }
    if (channels) {
        *channels = os.channels;
    }
    if (rate) {
        *rate = os.rate;
    }

    return os.stream;
}

/*
================
StreamPlay

Plays a sound
================
*/
s32 StreamPlay(s32 stream, s32 loop)
{
    sStreamIRXPlay p;

    p.stream = stream;
    p.loop = loop;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_PLAY, 0, &p, sizeof(p), &p, sizeof(p), NULL, NULL);

    if (p.stream < 0) {
        return -1;
    }

    return p.stream;
}

/*
================
StreamStop

Stops it
================
*/
s32 StreamStop(s32 stream)
{
    sStreamIRXStreamNoDesc snd;

    snd.stream = stream;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_STOP, 0, &snd, sizeof(snd), &snd, sizeof(snd), NULL, NULL);

    if (snd.stream < 0) {
        return -1;
    }

    return snd.stream;
}

/*
================
StreamGetToc

Reads the list of the entries
================
*/
s32 StreamGetToc(s32 stream, sStreamEntry *pEntries)
{
    sStreamIRXReadSource r;

    FlushCache(WRITEBACK_DCACHE);

    r.stream = stream;
    r.eeMemLocation = (u32) pEntries;

    sceSifCallRpc(&gStreamsifData, STREAM_RPC_GET_TOC, 0, &r, sizeof(r), &r, sizeof(r), NULL, NULL);

    if (r.stream < 0) {
        return -1;
    }

    return r.stream;
}
