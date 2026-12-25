// defs.h -- what the files of the sample film player share (from Sony's sample code)

#ifndef MPEGSTR_DEFS_H
#define MPEGSTR_DEFS_H

#define AudioDec SharedAudioDec    // types.h has the other film player's AudioDec, which has one member more
#include "common.h"

#undef AudioDec

typedef struct {
    int state;                                      // 0x0
    SpuStreamHeader sshd;                           // 0x4
    SpuStreamBody ssbd;                             // 0x24
    int hdrCount;                                   // 0x2C
    u_char *data;                                   // 0x30
    int put;                                        // 0x34
    int count;                                      // 0x38
    int size;                                       // 0x3C
    int totalBytes;                                 // 0x40
    int iopBuff;                                    // 0x44
    int iopBuffSize;                                // 0x48
    int iopLastPos;                                 // 0x4C
    int iopPausePos;                                // 0x50
    int totalBytesSent;                             // 0x54
    int iopZero;                                    // 0x58
} AudioDec;    // 0x5C bytes

extern AudioDec audioDec;

int oaudioDecCreate(AudioDec *ad, u_char *buff, int buffSize, int iopBuffSize);
int oaudioDecDelete(AudioDec *ad);
void oaudioDecPause(AudioDec *ad);
void oaudioDecResume(AudioDec *ad);
void oaudioDecStart(AudioDec *ad);
void oaudioDecReset(AudioDec *ad);
void oaudioDecBeginPut(AudioDec *ad, u_char **ptr0, int *len0, u_char **ptr1, int *len1);
void oaudioDecEndPut(AudioDec *ad, int size);
int oaudioDecIsPreset(AudioDec *ad);

/*
================
DmaAddr

The address as the DMA controller takes it
================
*/
extern inline void *DmaAddr(void *val)
{
    return (void *) ((u_int) val & 0x0FFFFFFF);
}

/*
================
UncAddr

The same memory, past the data cache
================
*/
extern inline void *UncAddr(void *val)
{
    return (void *) (((u_int) val & 0x0FFFFFFF) | 0x20000000);
}

#endif
