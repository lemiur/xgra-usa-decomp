// xmem_ps2.c -- the two buffers for what is drawn, one a frame

#include "common.h"
#include "maths/inc/vecmat.h"
#include "xdma_ps2.inl"

u32 gXMemSpace = 0x1C0000;
u32 gXMemLimit = 0x1C0000;
bool gXMemOverflow = false;
u32 xMemWatermark = 0;

/*
================
XMemInit

Gets the memory for the buffers
================
*/
s32 XMemInit(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->bufferSize = gXMemSpace;
    if (!MemBlockAllocLoAlign((memHandle *) &pXClass->pFrameBuffer[0], gXMemSpace, 64)) {
        return 0;
    }

    if (!MemBlockAllocLoAlign((memHandle *) &pXClass->pFrameBuffer[1], gXMemSpace, 64)) {
        return 0;
    }

    pXClass->pNextSpace = pXClass->pFrameBuffer[0];
    pXClass->pSpaceLimit = pXClass->pNextSpace + pXClass->bufferSize;
    pXClass->memCurrBuffer = 0;

    return 1;
}

/*
================
XMemTerm

Frees it
================
*/
void XMemTerm(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->pFrameBuffer[0] = (u8 *) ((u32) pXClass->pFrameBuffer[0] & 0xFFFFFFF);
    pXClass->pFrameBuffer[1] = (u8 *) ((u32) pXClass->pFrameBuffer[1] & 0xFFFFFFF);

    pXClass->bufferSize = 0;
    MemBlockFree((memHandle *) &pXClass->pFrameBuffer[0]);
    MemBlockFree((memHandle *) &pXClass->pFrameBuffer[1]);
    pXClass->pNextSpace = NULL;
    pXClass->pSpaceLimit = NULL;
    pXClass->memCurrBuffer = -1;
}

/*
================
XMemSwapBuffers

Changes to the other buffer, and remembers how much was used at most
================
*/
void XMemSwapBuffers(void)
{
    u8 *pBuff;
    sXClass *pXClass = &gXClass;

    if (pXClass->pNextSpace - pXClass->pFrameBuffer[pXClass->memCurrBuffer] > xMemWatermark) {
        xMemWatermark = pXClass->pNextSpace - pXClass->pFrameBuffer[pXClass->memCurrBuffer];

        printf("xMemWatermark = %u\n", xMemWatermark);
    }

    if (pXClass->pNextSpace - pXClass->pFrameBuffer[pXClass->memCurrBuffer] > gXMemLimit) {
        gXMemOverflow = true;
    }

    pXClass->memCurrBuffer ^= 1;

    pBuff = pXClass->pFrameBuffer[pXClass->memCurrBuffer];
    pXClass->pNextSpace = pBuff;
    pXClass->pSpaceLimit = pBuff + pXClass->bufferSize;
}
