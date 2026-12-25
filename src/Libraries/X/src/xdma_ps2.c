// xdma_ps2.c -- the two DMA lists of a frame, and their swap (PS2)

#include "common.h"
#include "xdma_ps2.inl"
#include "maths/inc/vecmat.h"

s32 gXDmaChannelTags[3] = { 8, 33000, 8 };
s32 gXDmaChannelLimits[3] = { 8, 33000, 8 };
bool gXDmaChannelOverflow[3] = { 0 };
s32 gXMaxChannelTags[3] = { 0 };
u32 gXDMADisablePath3[4] = { 0x70000000, 0, 0x6008000 };
u32 gXDMAEnablePath3[4] = { 0x6000000 };
u32 gXDMAFlushA[4] = { 0x13000000 };

/*
================
XDMAInit

Gets the memory for the lists, two for each channel
================
*/
s32 XDMAInit(void)
{
    sXClass *pXClass = &gXClass;
    eXDmaChannel channel;

    for (channel = X_GIF; channel < X_DMA_NUM_CHANNELS; channel++) {
        pXClass->dmaControl[channel].pDMATags[0] = NULL;
        pXClass->dmaControl[channel].pDMATags[1] = NULL;
        MemBlockAllocLoAlign((memHandle *) &pXClass->dmaControl[channel], gXDmaChannelTags[channel] * 16, 64);
        MemBlockAllocLoAlign((memHandle *) &pXClass->dmaControl[channel].pDMATags[1],
                gXDmaChannelTags[channel] * 16, 64);
        // BUG: the first should be pDMATags[0]
        if (!pXClass->dmaControl[channel].pDMATags[1] || !pXClass->dmaControl[channel].pDMATags[1]) {
            return 0;
        }
        memset(pXClass->dmaControl[channel].pDMATags[0], 0, gXDmaChannelTags[channel] * 16);
        memset(pXClass->dmaControl[channel].pDMATags[1], 0, gXDmaChannelTags[channel] * 16);

        pXClass->dmaControl[channel].pDMAPrepTag = pXClass->dmaControl[channel].pDMATags[0];
        pXClass->dmaControl[channel].pDMASendTag = pXClass->dmaControl[channel].pDMATags[1];
        pXClass->dmaControl[channel].pDMACurrTag = pXClass->dmaControl[channel].pDMAPrepTag;
    }

    pXClass->currProg = 0;

    *GIF_MODE &= ~4;    // no pauses in PATH3 for the other paths

    return 1;
}

/*
================
XDMATerm

Frees it
================
*/
void XDMATerm(void)
{
    sXClass *pXClass = &gXClass;
    eXDmaChannel channel;

    sceGsSyncPath(0, 0);

    for (channel = X_GIF; channel < X_DMA_NUM_CHANNELS; channel++) {
        MemBlockFree((memHandle *) &pXClass->dmaControl[channel]);
        MemBlockFree((memHandle *) &pXClass->dmaControl[channel].pDMATags[1]);
    }
}

/*
================
XDMASwapBuffers

Ends the lists of this frame, sends them, and takes the others for the next frame
================
*/
void XDMASwapBuffers(void)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag;
    eXDmaChannel channel;
    s32 send;
    u32 tags;

    sceGsSyncPath(0, 0);

    if (pXClass->texUsePath3) {
        XDMAVIF1DisablePath3();
        sceGsSyncPath(0, 0);

        XDMAAddRef(X_VIF1, gXDMAEnablePath3, 1);
    }

    FlushCache(WRITEBACK_DCACHE);

    for (channel = X_GIF; channel < X_DMA_NUM_CHANNELS; channel++) {
        pTag = pXClass->dmaControl[channel].pDMACurrTag;

        pTag->id = 0x70;    // end
        pTag->mark = 0;
        pTag->pNext = NULL;
        pTag->qwc = 0;
        if (channel == X_GIF) {
            pTag->vif[0] = 0;
        } else {
            pTag->vif[0] = 0x91000000;
        }
        pTag->vif[1] = 0;

        send = pXClass->dmaControl[channel].pDMACurrTag != pXClass->dmaControl[channel].pDMAPrepTag;

        tags = pTag - pXClass->dmaControl[channel].pDMAPrepTag;
        if (tags > gXMaxChannelTags[channel]) {
            gXMaxChannelTags[channel] = tags;
        }
        if (tags > gXDmaChannelLimits[channel]) {
            gXDmaChannelOverflow[channel] = true;
        }

        pXClass->dmaControl[channel].pDMACurrTag = pXClass->dmaControl[channel].pDMASendTag;
        pXClass->dmaControl[channel].pDMASendTag = pXClass->dmaControl[channel].pDMAPrepTag;
        pXClass->dmaControl[channel].pDMAPrepTag = pXClass->dmaControl[channel].pDMACurrTag;

        if (send) {
            XDMASendData(channel);
        }
    }

    pXClass->numObjects = 0;
    pXClass->currProg = 0;
}

/*
================
XTestDMAAddRef

Adds a reference to a packet to a list. Nothing calls it
================
*/
void XTestDMAAddRef(eXDmaChannel channel, void *pPacket, u32 qwc)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x30;    // ref
    pTag->mark = 0;
    pTag->pNext = (void *) ((u32) pPacket & 0xFFFFFFF);
    pTag->qwc = qwc;
    pTag->vif[0] = 0;
    pTag->vif[1] = 0;

    pXClass->dmaControl[channel].pDMACurrTag++;
}
