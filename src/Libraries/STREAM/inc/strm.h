// strm.h -- streams: where the files come from

#ifndef STRM_H
#define STRM_H

/*
================
StreamGetFileSource

Where the files come from: the disc, the network or the PC
================
*/
static inline eStreamSource StreamGetFileSource(void)    // our name
{
    return gSource;
}

#endif
