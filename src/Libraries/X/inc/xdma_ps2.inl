// xdma_ps2.inl -- builds and sends the lists of DMA tags for the graphics hardware

#ifndef XDMA_PS2_INL
#define XDMA_PS2_INL

/*
================
XDMAVIF1DisablePath3

Stops the textures that go to the GS by the graphics interface, until the list says otherwise
================
*/
static inline void XDMAVIF1DisablePath3(void)
{
    *D_STAT = 2;

    *D1_QWC = 0;

    *D1_TADR = (u32) gXDMADisablePath3 & 0xFFFFFFF;

    *D1_CHCR = 0x145;
    SYNC();
}

/*
================
XDMASendData

Starts to send the list of a channel
================
*/
static inline void XDMASendData(eXDmaChannel channel)
{
    sXClass *pXClass = &gXClass;

    FlushCache(0);
    SYNC();

    switch (channel) {
    case X_VIF0:
        *D0_QWC = 0;
        *D0_TADR = (u32) pXClass->dmaControl[channel].pDMASendTag & 0xFFFFFFF;
        *D_STAT = 1;
        FlushCache(0);
        *D0_CHCR = 0x145;
        break;
    case X_VIF1:
        *D_STAT = 2;

        *D1_QWC = 0;

        *D1_TADR = (u32) pXClass->dmaControl[channel].pDMASendTag & 0xFFFFFFF;

        *D1_CHCR = 0x1C5;
        SYNC();
        break;
    case X_GIF:
        *D_STAT = 4;

        *D2_QWC = 0;

        *D2_TADR = (u32) pXClass->dmaControl[channel].pDMASendTag & 0xFFFFFFF;

        *D2_CHCR = 0x105;
        SYNC();
        break;
    }
}

/*
================
XDMAAddCall

Adds a call of another list, such as a VU1 program
================
*/
static inline void XDMAAddCall(eXDmaChannel channel, void *pPacket)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x50;    // call
    pTag->mark = 0;
    pTag->pNext = (void *) ((u32) pPacket & 0xFFFFFFF);
    pTag->qwc = 0;
    pTag->vif[0] = 0;
    pTag->vif[1] = 0;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMAAddRef

Adds data
================
*/
static inline void XDMAAddRef(eXDmaChannel channel, void *pPacket, u32 qwc)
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

/*
================
XDMAAddRefUnpack

Adds data for VU1's memory at vuaddr. format is that of the VIF's UNPACK, with recvQwc vectors
================
*/
static inline void XDMAAddRefUnpack(eXDmaChannel channel, void *pData, u32 qwc, u32 vuaddr, u32 format, u32 recvQwc)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x30;    // ref
    pTag->mark = 0;
    pTag->pNext = (void *) ((u32) pData & 0xFFFFFFF);
    pTag->qwc = qwc;
    pTag->vif[0] = 0x1000404;
    pTag->vif[1] = vuaddr | (recvQwc << 16) | 0x60000000 | format;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMAAddRefDirect

Adds data that goes straight to the GS
================
*/
static inline void XDMAAddRefDirect(eXDmaChannel channel, void *pData, u32 qwc)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x30;    // ref
    pTag->mark = 0;
    pTag->pNext = (void *) ((u32) pData & 0xFFFFFFF);
    pTag->qwc = qwc;
    pTag->vif[0] = 0;
    pTag->vif[1] = qwc | 0x50000000;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMAAddFlush

Waits until VU1 and the GS are ready
================
*/
static inline void XDMAAddFlush(eXDmaChannel channel)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x10;    // cnt
    pTag->mark = 0;
    pTag->pNext = NULL;
    pTag->qwc = 0;
    pTag->vif[0] = 0;
    pTag->vif[1] = 0x11000000;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMAAddMSCAL

Starts a VU1 program
================
*/
static inline void XDMAAddMSCAL(eXDmaChannel channel, void *pProg)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x10;    // cnt
    pTag->mark = 0;
    pTag->pNext = NULL;
    pTag->qwc = 0;
    pTag->vif[0] = ((unsigned int) pProg >> 3) | 0x14000000;
    pTag->vif[1] = 0;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMAAddMSCNT

Lets the VU1 program go on with the next data
================
*/
static inline void XDMAAddMSCNT(eXDmaChannel channel)
{
    sXClass *pXClass = &gXClass;
    sXDMATag *pTag = pXClass->dmaControl[channel].pDMACurrTag;

    pTag->id = 0x10;    // cnt
    pTag->mark = 0;
    pTag->pNext = NULL;
    pTag->qwc = 0;
    pTag->vif[0] = 0x17000000;
    pTag->vif[1] = 0;

    pXClass->dmaControl[channel].pDMACurrTag++;
}

/*
================
XDMALoadProg

Adds a VU1 program if it isn't the current one
================
*/
static inline void XDMALoadProg(eXDmaChannel channel, u32 *pProg)
{
    sXClass *pXClass = &gXClass;

    if ((u32) pProg != pXClass->currProg) {
        XDMAAddCall(channel, pProg);
        pXClass->currProg = (u32) pProg;
    }
}

/*
================
XDMAIsLoaded

Whether a VU1 program is the current one
================
*/
static inline s32 XDMAIsLoaded(eXDmaChannel channel, u32 *pProg)
{
    sXClass *pXClass = &gXClass;

    if ((u32) pProg == pXClass->currProg) {
        return 1;
    }
    return 0;
}

/*
================
XTexBitCount

How many bits a size needs: 8 for 129 to 256
================
*/
static inline s32 XTexBitCount(s32 wd)
{
    int leadingZeroCount = 0;

    wd--;

    __asm__ __volatile__("plzcw %0, %1" : "=r"(leadingZeroCount) : "r"(wd));

    leadingZeroCount = 31 - leadingZeroCount;

    return leadingZeroCount;
}

#endif
