// disp.c -- shows the film's pictures: clears video memory, builds the packets that draw a picture, and swaps them (from Sony's sample code)

#include "defs.h"

volatile int isCountVblank = 0;    // volatile: see globals.h
volatile int vblankCount = 0;    // volatile: see globals.h
int isFrameEnd = 0;
volatile int oddeven = 0;    // volatile: see globals.h
volatile int handler_error = 0;    // volatile: see globals.h

/*
================
clearGsMem

Fills the video memory with a colour
================
*/
void clearGsMem(int r, int g, int b, int disp_width, int disp_height)
{
    u_long giftag_clear[2] = { SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 1), 0xE };
    sceGifPacket packet;
    u_long128 *packetBase = memalign(16, 6 * 16);
    sceDmaChan *dmaGif = sceDmaGetChan(SCE_DMA_GIF);

    // a tag in front of draw0, so that it can be sent on its own
    *(u_long128 *) &db.giftag0 = 0;
    db.giftag0.NLOOP = 8;
    db.giftag0.EOP = 1;
    db.giftag0.NREG = 1;
    db.giftag0.REGS0 = 0xE;

    // the drawing environment covers both the display buffers and the picture behind them
    sceGsSetDefDrawEnv(&db.draw0, SCE_GS_PSMCT32, disp_width, ((disp_height / 2 + 31) / 32 + (disp_height + 31) / 32) * 64, 0, 0);

    *(u_long *) &db.draw0.xyoffset1 = 0;

    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(&db.giftag0);

    sceGifPkInit(&packet, packetBase);
    sceGifPkReset(&packet);

    sceGifPkEnd(&packet, 0, 0, 0);

    // one sprite of that colour over everything
    sceGifPkOpenGifTag(&packet, *(u_long128 *) &giftag_clear);
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(r, g, b, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(640 << 4, 2560 << 4, 0));
    sceGifPkCloseGifTag(&packet);

    sceGifPkTerminate(&packet);

    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    sceDmaSend(dmaGif, packet.pBase);
    sceGsSyncPath(0, 0);

    free(packetBase);
}

/*
================
setImageTag

Builds the packet that draws a picture. The one for the first field (index 0) loads it into video memory first
================
*/
void setImageTag(u_int *tags, void *image, int index, int image_w, int image_h)
{
    int mbx = image_w >> 4;
    int mby = image_h >> 4;
    u_int dsax = 0;    // where in the picture's place in video memory it goes
    u_int dsay = 0;
    u_int xdir = 0;    // from main memory into video memory
    int i;
    int j;
    Rect tex;
    Rect poly;
    sceGifPacket packet;
    u_long giftag[2] = { SCE_GIF_SET_TAG(0, 0, 0, 0, 0, 1), 0xE };
    u_long giftag_eop[2] = { SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 1), 0xE };

    sceGifPkInit(&packet, UncAddr(tags));
    sceGifPkReset(&packet);

    if (index == 0) {
        sceGifPkCnt(&packet, 0, 0, 0);

        sceGifPkOpenGifTag(&packet, *(u_long128 *) &giftag);
        sceGifPkAddGsAD(&packet, SCE_GS_BITBLTBUF, SCE_GS_SET_BITBLTBUF(0, 0, 0, 0x1400, 640 / 64, 0));
        sceGifPkAddGsAD(&packet, SCE_GS_TRXREG, SCE_GS_SET_TRXREG(16, 16));
        sceGifPkCloseGifTag(&packet);

        // the decoder leaves the picture in blocks of 16 by 16 pixels, column by column
        for (i = 0; i < mbx; i++) {
            for (j = 0; j < mby; j++) {
                u_long *tag;

                sceGifPkCnt(&packet, 0, 0, 0);

                sceGifPkOpenGifTag(&packet, *(u_long128 *) &giftag);
                sceGifPkAddGsAD(&packet, SCE_GS_TRXPOS, SCE_GS_SET_TRXPOS(0, 0, dsax + 16 * i, dsay + 16 * j, 0));
                sceGifPkAddGsAD(&packet, SCE_GS_TRXDIR, SCE_GS_SET_TRXDIR(xdir));
                sceGifPkCloseGifTag(&packet);

                tag = sceGifPkReserve(&packet, 4);
                tag[0] = SCE_GIF_SET_TAG(16 * 16 / 4, 0, 0, 0, 2, 0);
                tag[1] = 0;

                sceGifPkRef(&packet, DmaAddr(image), 16 * 16 / 4, 0, 0, 0);
                image = (u_char *) image + 16 * 16 * 4;
            }
        }
    }

    tex.x = 0;
    tex.y = 0;
    tex.w = image_w << 4;
    tex.h = image_h << 4;

    poly.x = (2048 - 320) << 4;
    poly.y = (2048 - image_h / 4) << 4;
    poly.w = mpegstr_disp_width << 4;
    poly.h = (image_h / 2) << 4;

    sceGifPkEnd(&packet, 0, 0, 0);

    sceGifPkOpenGifTag(&packet, *(u_long128 *) &giftag_eop);
    sceGifPkAddGsAD(&packet, SCE_GS_TEXFLUSH, 0);
    sceGifPkAddGsAD(&packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_TEX0_1, SCE_GS_SET_TEX0(0x1400, 640 / 64, 0, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(tex.x, tex.y));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(poly.x, poly.y, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(tex.x + tex.w, tex.y + tex.h));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(poly.x + poly.w, poly.y + poly.h, 0));
    sceGifPkCloseGifTag(&packet);

    sceGifPkTerminate(&packet);
}

/*
================
vblankHandler

Runs at the start of each vertical blank: swaps the display buffers and starts the packet of the next field
================
*/
int vblankHandler(int val)
{
    sceDmaChan *dmaGif_loadimage = sceDmaGetChan(SCE_DMA_GIF);

    oddeven = (*GS_CSR >> 13) & 1;

    if (isCountVblank) {
        VoTag *tag;

        vblankCount++;

        handler_error = sceGsSyncPath(1, 0);
        if (!handler_error) {
            tag = voBufGetTag(&voBuf);
            if (!tag) {
                frd++;
                ExitHandler();
                return 0;
            }

            sceGsSetHalfOffset((oddeven & 1) ? UncAddr(&db.draw1) : UncAddr(&db.draw0), 2048, 2048, oddeven ^ 1);

            if (oddeven == 0 && tag->status == 2) {
                sceGsSwapDBuff(&db, 0);

                sceGsSyncPath(0, 0);
                sceDmaSend(dmaGif_loadimage, tag->v[0]);

                tag->status = 1;
            } else if (oddeven == 1 && tag->status == 1) {
                sceGsSwapDBuff(&db, 1);

                sceGsSyncPath(0, 0);
                sceDmaSend(dmaGif_loadimage, tag->v[1]);

                tag->status = 0;

                isFrameEnd = 1;
            }
        }
    }

    ExitHandler();
    return 0;
}

/*
================
handler_endimage

Runs when a packet is sent: after the one of the second field, the picture's buffer is free
================
*/
int handler_endimage(int val)
{
    if (isFrameEnd) {
        voBufDecCount(&voBuf);
        isFrameEnd = 0;
    }

    ExitHandler();
    return 0;
}

/*
================
startDisplay

Starts to show pictures, from an even or an odd field on
================
*/
void startDisplay(int waitEven)
{
    while (sceGsSyncV(0) == waitEven) {
    }

    frd = 0;
    isCountVblank = 1;
    vblankCount = 0;
}

/*
================
endDisplay

Stops that
================
*/
void endDisplay(void)
{
    isCountVblank = 0;
    frd = 0;
}
