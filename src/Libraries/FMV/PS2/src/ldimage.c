// ldimage.c -- the movie player's DMA tags and GS packets that load a frame into video memory (from Sony's sample code)

#include "common.h"
#include "maths/inc/vecmat.h"

static void setLoadImageTagsYX(register u_int *tags, register void *image, register int skip, int x, int y,
        register int width, register int height, register int dbp, int dbw);
static void setLoadImageTagsYXOrig(register u_int *tags, register void *image, int skip, register int x, register int y,
        register int width, register int height, register int dbp, int dbw);
static void setDMAscTag(u_int *p, u_int spr, void *addr, u_int irq, u_int id, u_int pce, u_int qwc);
static void setGIFtag(u_int *p, u_long regs, u_int nreg, u_int flg, u_int prim, u_int pre, u_int eop, u_int nloop);
static void setGIFad(u_int *p, u_int reg, u_long value);
static void setBITBLTBUF(u_int *p, u_int dbp, u_int dbw, u_int dpsm);
static void setTRXPOS(u_int *p, u_int dir, u_int dsax, u_int dsay);
static void setTRXREG(u_int *p, u_int rrw, u_int rrh);
static void setTRXDIR(u_int *p, u_int xdir);

/*
================
setLoadImageTags

Makes the packet that loads a picture of 32 bits a pixel to the video memory. Its address and width are dbp and dbw, or 0 for the frame buffer
================
*/
void setLoadImageTags(u_int *tags, void *image, int x, int y, int width, int height, int dbp, int dbw)
{
    setLoadImageTagsYX(tags, image, 1024, x, y, width, height, dbp, dbw);
}

/*
================
setLoadImageTagsTile

The same for one block of 16 by 16 pixels, which is loaded again and again
================
*/
void setLoadImageTagsTile(u_int *tags, void *image, int x, int y, int width, int height, int dbp, int dbw)
{
    setLoadImageTagsYX(tags, image, 0, x, y, width, height, dbp, dbw);
}

/*
================
setLoadImageTagsYX

Loads the picture column by column. Without a place in video memory it goes into the frame buffer
================
*/
static void setLoadImageTagsYX(register u_int *tags, register void *image, register int skip, int x, int y,
        register int width, register int height, register int dbp, int dbw)
{
    u_int *p;
    int mbx = width >> 4;
    int mby = height >> 4;
    int i;
    u_int rrh;

    if (dbp == 0 && dbw == 0) {
        dbp = XGetInteger(X_INTEGER_FBPOS) * 32;
        dbw = 10;
    } else {
        setLoadImageTagsYXOrig(tags, image, skip, x, y, width, height, dbp, dbw);
        return;
    }

    rrh = mby * 16;
    skip *= mby;

    p = (u_int *) (((u_int) tags & 0x0FFFFFFF) | 0x20000000);
    setDMAscTag(p, 0, NULL, 0, 1, 0, 3);

    p += 4;
    setGIFtag(p, 0xE, 1, 0, 0, 0, 0, 2);
    p += 4;
    setBITBLTBUF(p, dbp, dbw, 0);
    p += 4;

    setTRXREG(p, 16, rrh);
    p += 4;

    for (i = 0; i < mbx; i++) {
        int eop = i == mbx - 1;

        setDMAscTag(p, 0, NULL, 0, 1, 0, 4);

        p += 4;
        setGIFtag(p, 0xE, 1, 0, 0, 0, 0, 2);
        p += 4;
        setTRXPOS(p, 0, i * 16 + x, y);
        p += 4;
        setTRXDIR(p, 0);
        p += 4;

        setGIFtag(p, 0, 0, 2, 0, 0, eop, mby * 64);
        p += 4;

        setDMAscTag(p, 0, (void *) ((u_int) image & 0x0FFFFFFF), 0, 3, 0, mby * 64);

        p += 4;
        image = (char *) image + skip;
    }

    setDMAscTag(p, 0, NULL, 0, 7, 0, 0);
}

/*
================
setLoadImageTagsYXOrig

Loads each block of 16 by 16 pixels on its own. The picture's columns become rows
================
*/
static void setLoadImageTagsYXOrig(register u_int *tags, register void *image, int skip, register int x, register int y,
        register int width, register int height, register int dbp, int dbw)
{
    u_int *p;
    u_int dsax;
    u_int dsay;
    int mbx = width >> 4;
    int mby = height >> 4;
    int i;
    int j;

    if (dbp == 0 && dbw == 0) {
        dbp = XGetInteger(X_INTEGER_FBPOS) * 32;
        dbw = 10;
    }

    // BUG: x and y are left out
    dsax = 0;
    dsay = 0;

    p = (u_int *) (((u_int) tags & 0x0FFFFFFF) | 0x20000000);
    setDMAscTag(p, 0, NULL, 0, 1, 0, 3);

    p += 4;
    setGIFtag(p, 0xE, 1, 0, 0, 0, 0, 2);
    p += 4;
    setBITBLTBUF(p, dbp, dbw, 0);
    p += 4;
    setTRXREG(p, 16, 16);
    p += 4;

    for (i = 0; i < mbx; i++) {
        for (j = 0; j < mby; j++) {
            int eop = j == mby - 1 && i == mbx - 1;

            setDMAscTag(p, 0, NULL, 0, 1, 0, 4);

            p += 4;
            setGIFtag(p, 0xE, 1, 0, 0, 0, 0, 2);
            p += 4;
            setTRXPOS(p, 0, j * 16 + dsax, i * 16 + dsay);
            p += 4;
            setTRXDIR(p, 0);
            p += 4;
            setGIFtag(p, 0, 0, 2, 0, 0, eop, 64);
            p += 4;

            setDMAscTag(p, 0, (void *) ((u_int) image & 0x0FFFFFFF), 0, 3, 0, 64);

            p += 4;
            image = (char *) image + skip;
        }
    }

    setDMAscTag(p, 0, NULL, 0, 7, 0, 0);
}

/*
================
setDMAscTag

Writes a tag of a DMA chain
================
*/
static void setDMAscTag(u_int *p, u_int spr, void *addr, u_int irq, u_int id, u_int pce, u_int qwc)
{
    u_long *val = (u_long *) p;

    *val = ((long) spr << 63) | ((long) ((u_int) addr & ~15) << 32) | ((long) irq << 31)
            | ((long) id << 28) | ((long) pce << 26) | qwc;
}

/*
================
setGIFtag

Writes a tag for the graphics interface
================
*/
static void setGIFtag(u_int *p, u_long regs, u_int nreg, u_int flg, u_int prim, u_int pre, u_int eop, u_int nloop)
{
    p[0] = (eop << 15) | nloop;
    p[1] = (pre << 14) | (prim << 15) | (flg << 26) | (nreg << 28);
    p[2] = regs & 0xFFFFFFFF;
    p[3] = (int) (regs >> 32);
}

/*
================
setGIFad

Writes a register of the GS with its value
================
*/
static void setGIFad(u_int *p, u_int reg, u_long value)
{
    p[0] = value & 0xFFFFFFFF;
    p[1] = (int) (value >> 32);
    p[2] = reg;
    p[3] = 0;
}

/*
================
setBITBLTBUF

Writes the register for the place in the video memory
================
*/
static void setBITBLTBUF(u_int *p, u_int dbp, u_int dbw, u_int dpsm)
{
    u_long val = ((long) dpsm << 56) | ((long) dbw << 48) | ((long) dbp << 32);

    setGIFad(p, SCE_GS_BITBLTBUF, val);
}

/*
================
setTRXPOS

Writes the register for the position there
================
*/
static void setTRXPOS(u_int *p, u_int dir, u_int dsax, u_int dsay)
{
    u_long val = ((long) dir << 59) | ((long) dsay << 48) | ((long) dsax << 32);

    setGIFad(p, SCE_GS_TRXPOS, val);
}

/*
================
setTRXREG

Writes the register for the size
================
*/
static void setTRXREG(u_int *p, u_int rrw, u_int rrh)
{
    u_long val = ((long) rrh << 32) | rrw;

    setGIFad(p, SCE_GS_TRXREG, val);
}

/*
================
setTRXDIR

Writes the register that starts the transfer
================
*/
static void setTRXDIR(u_int *p, u_int xdir)
{
    setGIFad(p, SCE_GS_TRXDIR, xdir);
}

/*
================
loadImage

Sends the packet
================
*/
void loadImage(u_int *tags)
{
    *D2_TADR = (u_int) tags & 0x0FFFFFFF;
    *D2_QWC = 0;
    *D2_CHCR = 0x105;
}
