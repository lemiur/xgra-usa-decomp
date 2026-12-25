// x.h -- time bars, which show how long the parts of a frame take

#ifndef X_H
#define X_H

/*
================
XTimeBarStart

Starts to measure a part of the frame
================
*/
static inline void XTimeBarStart(u32 bar)
{
    gTimeBars[bar].start = GetCPUTicks();

    gTimeBars[bar].used = 2;
}

/*
================
XTimeBarEnd

Ends that
================
*/
static inline void XTimeBarEnd(u32 bar)
{
    sTimeBar *pBar = &gTimeBars[bar];
    pBar->end = GetCPUTicks();
    pBar->count = pBar->end - pBar->start;
}

#endif
