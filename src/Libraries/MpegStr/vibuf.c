// vibuf.c -- the ring of compressed video that DMA channel 4 feeds to the image processing unit (from Sony's sample code)

#include "defs.h"

/*
================
IsPtsInRegion

Whether a place in the ring is within len bytes from pos
================
*/
inline int IsPtsInRegion(int tgt, int pos, int len, int size)
{
    int diff = (tgt + size - pos) % size;

    return diff < len;
}

/*
================
getFIFOindex

The number of the piece of 2048 bytes that an address of the DMA channel is in
================
*/
int getFIFOindex(ViBuf *f, void *addr)
{
    if (addr == DmaAddr(f->tag + f->n + 1)) {
        return 0;
    } else {
        return ((u_int) addr - (u_int) f->data) / 2048;
    }
}

/*
================
setD3_CHCR

Sets the control register of channel 3, with the channels stopped for that time
================
*/
void setD3_CHCR(u_int val)
{
    DIntr();
    *D_ENABLEW = *D_ENABLER | 0x10000;
    *D3_CHCR = val;
    *D_ENABLEW = *D_ENABLER & ~0x10000;
    EIntr();
}

/*
================
setD4_CHCR

The same for channel 4
================
*/
void setD4_CHCR(u_int val)
{
    DIntr();
    *D_ENABLEW = *D_ENABLER | 0x10000;
    *D4_CHCR = val;
    *D_ENABLEW = *D_ENABLER & ~0x10000;
    EIntr();
}

/*
================
scTag2

Writes a tag of a DMA chain
================
*/
void scTag2(QWORD *q, void *addr, u_int id, u_int qwc)
{
    q->l[0] = (u_long) (u_int) addr << 32 | (u_long) id << 28 | qwc;
}

/*
================
viBufCreate

Makes the ring. size is the number of its pieces, and n_ts how many times it can keep
================
*/
int viBufCreate(ViBuf *f, u_long128 *data, u_long128 *tag, int size, TimeStamp *ts, int n_ts)
{
    struct SemaParam param;

    f->data = data;
    f->tag = UncAddr(tag);
    f->n = size;
    f->buffSize = size * 2048;

    f->ts = ts;
    f->n_ts = n_ts;

    param.initCount = 1;
    param.maxCount = 1;
    f->sema = CreateSema(&param);

    viBufReset(f);

    f->totalBytes = 0;

    return 1;
}

/*
================
viBufReset

Empties the ring
================
*/
int viBufReset(ViBuf *f)
{
    int i;

    f->dmaStart = 0;
    f->dmaN = 0;
    f->readBytes = 0;
    f->isActive = 1;

    f->count_ts = 0;
    f->wt_ts = 0;
    for (i = 0; i < f->n_ts; i++) {
        f->ts[i].pts = -1;
        f->ts[i].dts = -1;
        f->ts[i].pos = 0;
        f->ts[i].len = 0;
    }

    // a tag for each piece of the ring, and one that leads back to the first
    for (i = 0; i < f->n; i++) {
        scTag2((QWORD *) (f->tag + i), DmaAddr((u_char *) f->data + 2048 * i), 3, 2048 / 16);
    }
    scTag2((QWORD *) (f->tag + i), DmaAddr(f->tag), 2, 0);

    *D4_QWC = 0;
    *D4_MADR = (u_int) DmaAddr(f->data);
    *D4_TADR = (u_int) DmaAddr(f->tag);
    setD4_CHCR(5);

    return 1;
}

/*
================
viBufBeginPut

Where there is room, in two pieces
================
*/
void viBufBeginPut(ViBuf *f, u_char **ptr0, int *len0, u_char **ptr1, int *len1)
{
    int ep;
    int en;
    int pos;
    int space;

    WaitSema(f->sema);

    pos = 2048 * (f->dmaStart + f->dmaN);
    space = 2048 * (f->n - 2 - f->dmaN);

    ep = (pos + f->readBytes) % f->buffSize;
    en = space - f->readBytes;

    if (f->buffSize - ep >= en) {
        *ptr0 = (u_char *) f->data + ep;
        *len0 = en;
        *ptr1 = NULL;
        *len1 = 0;
    } else {
        *ptr0 = (u_char *) f->data + ep;
        *len0 = f->buffSize - ep;
        *ptr1 = (u_char *) f->data;
        *len1 = en - (f->buffSize - ep);
    }

    SignalSema(f->sema);
}

/*
================
viBufEndPut

Says how much was put there
================
*/
void viBufEndPut(ViBuf *f, int size)
{
    WaitSema(f->sema);

    f->readBytes += size;
    f->totalBytes += size;

    SignalSema(f->sema);
}

/*
================
viBufAddDMA

Hands all full pieces that were put there to the DMA channel
================
*/
int viBufAddDMA(ViBuf *f)
{
    int i;
    int index;
    u_int d4chcr;
    int isNewData = 0;
    int consume;
    int last;
    int read_start;
    int read_n;

    WaitSema(f->sema);

    if (!f->isActive) {
        ErrMessage("DMA ADD not active\n");
        SignalSema(f->sema);
        return 0;
    }

    // stop the channel, so that the chain can be changed
    setD4_CHCR(5);
    d4chcr = *D4_CHCR;

    // what the image processing unit has taken since the last time
    index = getFIFOindex(f, (void *) *D4_MADR);
    consume = (index + f->n - f->dmaStart) % f->n;
    f->dmaStart = (f->dmaStart + consume) % f->n;
    f->dmaN -= consume;

    // what was read since then
    read_start = (f->dmaStart + f->dmaN) % f->n;
    read_n = f->readBytes / 2048;
    f->readBytes %= 2048;

    if (read_n > 0) {
        int back = f->n - 1;    // in a ring, one step back is n - 1 steps on

        // the chain ended in the piece in front of the new ones, and goes on there now
        last = (f->dmaStart + f->dmaN + back) % f->n;
        scTag2((QWORD *) (f->tag + last), (u_char *) f->data + 2048 * last, 3, 2048 / 16);

        isNewData = 1;
    }

    index = read_start;
    for (i = 0; i < read_n; i++) {
        int id = i == read_n - 1 ? 0 : 3;

        scTag2((QWORD *) (f->tag + index), (u_char *) f->data + 2048 * index, id, 2048 / 16);
        index = (index + 1) % f->n;
    }
    f->dmaN += read_n;

    if (f->dmaN) {
        if (isNewData) {
            d4chcr = (d4chcr & 0x0FFFFFFF) | (3 << 28);
        }
        setD4_CHCR(d4chcr | 0x100);
    }

    SignalSema(f->sema);

    return 1;
}

/*
================
viBufStopDMA

Stops both channels, and keeps what they were doing
================
*/
int viBufStopDMA(ViBuf *f)
{
    WaitSema(f->sema);

    f->isActive = 0;

    setD4_CHCR(5);

    f->env.d4madr = *D4_MADR;
    f->env.d4tadr = *D4_TADR;
    f->env.d4qwc = *D4_QWC;
    f->env.d4chcr = *D4_CHCR;

    while (*IPU_CTRL & 0xF0) {
    }

    setD3_CHCR(0);
    f->env.d3madr = *D3_MADR;
    f->env.d3qwc = *D3_QWC;
    f->env.d3chcr = *D3_CHCR;

    f->env.ipubp = *IPU_BP;
    f->env.ipuctrl = *IPU_CTRL;

    SignalSema(f->sema);

    return 1;
}

/*
================
viBufRestartDMA

Lets them go on from there
================
*/
int viBufRestartDMA(ViBuf *f)
{
    int bp;
    int fp;
    int ifc;
    u_int d4madr_next;
    u_int d4qwc_next;
    u_int d4tadr_next;
    u_int d4chcr_next;
    int index;
    int index_next;
    int id;

    WaitSema(f->sema);

    // what the image processing unit had fetched and not used is sent again
    bp = f->env.ipubp & 0x7F;
    fp = (f->env.ipubp >> 16) & 0x3;
    ifc = (f->env.ipubp >> 8) & 0xF;
    d4madr_next = f->env.d4madr - ((fp + ifc) << 4);
    d4qwc_next = f->env.d4qwc + (fp + ifc);
    d4tadr_next = f->env.d4tadr;
    d4chcr_next = f->env.d4chcr | 0x100;

    if (d4madr_next < (u_int) f->data) {
        d4qwc_next = ((u_int) f->data - d4madr_next) >> 4;
        d4madr_next += f->n * 2048;
        d4tadr_next = (u_int) DmaAddr(f->tag);
        id = f->env.d4madr == (u_int) f->data || f->env.d4madr == (u_int) f->data + f->n * 2048 ? 0 : 3;
        d4chcr_next = (f->env.d4chcr & 0x0FFFFFFF) | (id << 28) | 0x100;

        if ((f->n - f->dmaStart) % f->n < 0 || (f->n - f->dmaStart) % f->n >= f->dmaN) {
            f->dmaStart = f->n - 1;
            f->dmaN++;
        }
    } else {
        index = getFIFOindex(f, (void *) f->env.d4madr);
        index_next = getFIFOindex(f, (void *) d4madr_next);

        if (index != index_next) {
            d4qwc_next = ((u_int) f->data + 2048 * index - d4madr_next) >> 4;
            d4tadr_next = (u_int) DmaAddr(f->tag + index);
            id = (u_int) f->data + (f->env.d4madr - (u_int) f->data) % (f->n * 2048)
                    == (u_int) f->data + (f->dmaStart + f->dmaN) % f->n * 2048 ? 0 : 3;
            d4chcr_next = (f->env.d4chcr & 0x0FFFFFFF) | (id << 28) | 0x100;

            if ((index_next + f->n - f->dmaStart) % f->n < 0 || (index_next + f->n - f->dmaStart) % f->n >= f->dmaN) {
                f->dmaStart = index_next;
                f->dmaN++;
            }
        }
    }

    if (f->env.d3madr && f->env.d3qwc) {
        *D3_MADR = f->env.d3madr;
        *D3_QWC = f->env.d3qwc;
        setD3_CHCR(f->env.d3chcr | 0x100);
    }

    if (f->dmaN) {
        while ((int) *IPU_CTRL < 0) {
        }
        *IPU_CMD = bp;
        while ((int) *IPU_CTRL < 0) {
        }
    }

    *D4_MADR = d4madr_next;
    *D4_TADR = d4tadr_next;
    *D4_QWC = d4qwc_next;
    if (f->dmaN) {
        setD4_CHCR(d4chcr_next);
    }

    *IPU_CTRL = f->env.ipuctrl;

    f->isActive = 1;

    SignalSema(f->sema);

    return 1;
}

/*
================
viBufDelete

Ends the ring
================
*/
int viBufDelete(ViBuf *f)
{
    setD4_CHCR(5);
    *D4_QWC = 0;
    *D4_MADR = 0;
    *D4_TADR = 0;

    DeleteSema(f->sema);

    return 1;
}

/*
================
viBufIsActive

Whether the channels aren't stopped
================
*/
int viBufIsActive(ViBuf *f)
{
    int ret;

    WaitSema(f->sema);

    ret = f->isActive;

    SignalSema(f->sema);

    return ret;
}

/*
================
viBufCount

How many bytes are in the ring
================
*/
int viBufCount(ViBuf *f)
{
    int ret;

    WaitSema(f->sema);

    ret = f->dmaN * 2048 + f->readBytes;

    SignalSema(f->sema);

    return ret;
}

/*
================
viBufFlush

Fills the last piece up, so that it is sent as well
================
*/
void viBufFlush(ViBuf *f)
{
    WaitSema(f->sema);

    f->readBytes = (f->readBytes + 2047) / 2048 * 2048;

    SignalSema(f->sema);
}

/*
================
viBufModifyPts

Takes the places that new video goes over away from the old times
================
*/
int viBufModifyPts(ViBuf *f, TimeStamp *new_ts)
{
    TimeStamp *ts;
    int rd = (f->wt_ts - f->count_ts + f->n_ts) % f->n_ts;
    int datasize = f->n * 2048;
    int loop = 1;

    if (f->count_ts > 0) {
        while (loop) {
            ts = &f->ts[rd];

            if (ts->len == 0 || new_ts->len == 0) {
                break;
            }

            if (IsPtsInRegion(ts->pos, new_ts->pos, new_ts->len, datasize)) {
                int len = MIN(new_ts->pos + new_ts->len - ts->pos, ts->len);

                ts->pos = (ts->pos + len) % datasize;
                ts->len -= len;

                if (ts->len == 0) {
                    if (ts->pts >= 0) {
                        ts->pts = -1;
                        ts->dts = -1;
                        ts->pos = 0;
                        ts->len = 0;
                    }
                    f->count_ts = MAX(f->count_ts - 1, 0);
                }
            } else {
                loop = 0;
            }
            rd = (rd + 1) % f->n_ts;
        }
    }
    return 0;
}

/*
================
viBufPutTs

Remembers the time of a piece of video. Returns 0 if there is no room for it
================
*/
int viBufPutTs(ViBuf *f, TimeStamp *ts)
{
    int ret = 0;

    WaitSema(f->sema);

    if (f->count_ts < f->n_ts) {
        viBufModifyPts(f, ts);

        if (ts->pts >= 0 || ts->dts >= 0) {
            f->ts[f->wt_ts].pts = ts->pts;
            f->ts[f->wt_ts].dts = ts->dts;
            f->ts[f->wt_ts].pos = ts->pos;
            f->ts[f->wt_ts].len = ts->len;

            f->count_ts++;
            f->wt_ts = (f->wt_ts + 1) % f->n_ts;
        }
        ret = 1;
    }

    SignalSema(f->sema);

    return ret;
}

/*
================
viBufGetTs

The time of the video that the image processing unit has got to, or -1
================
*/
int viBufGetTs(ViBuf *f, TimeStamp *ts)
{
    u_int d4madr = *D4_MADR;
    u_int ipubp = *IPU_BP;
    int bp;
    int fp = (ipubp >> 16) & 0x3;
    int ifc = (ipubp >> 8) & 0xF;
    u_int d4madr_next;
    int stop;
    int datasize;
    int isEnd = 0;
    int tscount;
    int wt;
    int i;

    WaitSema(f->sema);

    bp = f->env.ipubp & 0x7F;
    d4madr_next = d4madr - ((fp + ifc) << 4);
    datasize = f->n * 2048;

    ts->pts = -1;
    ts->dts = -1;

    stop = (d4madr_next + (bp >> 3) + datasize - (u_int) f->data) % datasize;

    tscount = f->count_ts;
    wt = f->wt_ts;

    for (i = 0; i < tscount && !isEnd; i++) {
        int rd = (wt - tscount + f->n_ts + i) % f->n_ts;

        if (IsPtsInRegion(stop, f->ts[rd].pos, f->ts[rd].len, datasize)) {
            ts->pts = f->ts[rd].pts;
            ts->dts = f->ts[rd].dts;
            f->ts[rd].pts = -1;
            f->ts[rd].dts = -1;

            isEnd = 1;
            f->count_ts -= MIN(f->count_ts, 1);
        }
    }

    SignalSema(f->sema);

    return 1;
}
