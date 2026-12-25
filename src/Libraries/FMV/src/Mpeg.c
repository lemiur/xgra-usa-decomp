// Mpeg.c -- plays small movies in textures: the image processing unit decodes their pictures one by one in the background

#include "common.h"

static void setToIPUtags(u_int *tag, u_char *p, int size);
static void setDMAtoIPU(u_int *tag);
static void setDMAfromIPU(sIdec_Movie *movie, sceIpuRGB32 *rgb32, int count);
static u_int getFlags(void);

s32 mpegGlobTest = 8;
sMpegClass gMpegVar;

/*
================
scTag

Writes a tag of a DMA chain
================
*/
inline void scTag(u_int *p, void *addr, u_int id, u_int qwc)
{
    *(u_long *) p = ((u_long) (u_int) addr << 32) | ((u_long) id << 28) | qwc;
}

/*
================
MpegCallBackLoad

Does nothing
================
*/
void MpegCallBackLoad(void)
{
}

/*
================
MpegLvlInit

Prepares the movies, and the interrupt at the end of each picture
================
*/
void MpegLvlInit(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;

    for (i = 0; i < 16; i++) {
        pMG->movies[i].interruptPending = 0;
        pMG->movies[i].dataFile = NULL;
        pMG->movies[i].pPath3tag2 = NULL;
    }
    pMG->DEBUGNumMoviesPlayed = 0;
    pMG->repeatFrame = -1;
    pMG->curMovie = -1;
    pMG->numMovies = 0;

    if (!pMG->handlerID) {
        // DMA channel 3, from the image processing unit
        *D_STAT = 1 << 3;

        pMG->handlerID = AddDmacHandler(DMAC_FROM_IPU, handler, 0);
        EnableDmac(DMAC_FROM_IPU);
        FlushCache(WRITEBACK_DCACHE);
    }
}

/*
================
MpegLvlTerm

Frees all movies
================
*/
void MpegLvlTerm(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile) {
            MpegFreeMovie(i);
        }
    }
    FlushCache(WRITEBACK_DCACHE);

    if (pMG->handlerID) {
        DisableDmac(DMAC_FROM_IPU);
        RemoveDmacHandler(DMAC_FROM_IPU, pMG->handlerID);
        pMG->handlerID = 0;
    }
}

/*
================
MpegAddMovie

Returns the movie's number, or -1 when 16 are there
================
*/
int MpegAddMovie(u8 *data, s32 size, s32 xPos, s32 yPos)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;

    if (pMG->numMovies >= 16) {
        return -1;
    }

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile == NULL) {
            break;
        }
    }

    pMG->movies[i].dataSize = size;
    pMG->movies[i].dataFile = data;
    pMG->movies[i].origin_x = xPos;
    pMG->movies[i].origin_y = yPos;

    ReadIPUHeader(&pMG->movies[i]);

    sceIpuInit();
    pMG->movies[i].status = 1;
    pMG->movies[i].interruptPending = 0;
    pMG->movies[i].sfx.active = 0;

    pMG->numMovies++;

    pMG->DEBUGNumMoviesPlayed++;

    return i;
}

/*
================
MpegAddTextureMovie

Adds a movie that plays in a texture of its size. Returns its number, or -1 when 16 are there
================
*/
int MpegAddTextureMovie(u8 *data, s32 size, struct _sXTexture *pTexture, s16 frameSkip)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;
    s32 i;

    if (pMG->numMovies >= 16) {
        return -1;
    }

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile == NULL) {
            break;
        }
    }

    if (i == 0) {
        pMG->curMovie = 0;
    }

    movie = &pMG->movies[i];

    movie->dataSize = size;
    movie->dataFile = data;
    movie->format = 0;

    movie->origin_x = 0;
    movie->origin_y = 0;
    movie->width = ((u16 *) movie->dataFile)[4];
    movie->height = ((u16 *) movie->dataFile)[5];
    if (movie->width != XTextureGetWidth(pTexture) || movie->height != XTextureGetHeight(pTexture)) {
        // nothing under this test in the release
    }
    movie->nframes = ((u32 *) movie->dataFile)[3] - 1;
    movie->frameSkip = 0;
    movie->frameSkipReset = frameSkip;

    movie->frame_cnt = movie->nframes;
    movie->mbx = movie->width >> 4;
    movie->mby = movie->height >> 4;
    movie->mbxXmby = movie->mbx * movie->mby;

    movie->texbp = XTexGetParam(pTexture, X_TEX_PARAM_VRAMADDR);
    movie->texbw = movie->width >> 6;

    MemBlockAllocLoAlign((memHandle *) &movie->cscBuff, movie->width * movie->height * 4, 64);
    MemBlockAllocLoAlign((memHandle *) &movie->pPath3tag, (movie->mbx * movie->mby * 6 + 10) * 16, 64);
    SyncDCache(movie->pPath3tag, (u8 *) movie->pPath3tag + (movie->mbx * movie->mby * 6 + 10) * 16);

    setLoadImageTags(movie->pPath3tag, movie->cscBuff, 0, 0, movie->width, movie->height, movie->texbp, movie->texbw);
    MemBlockAllocLoAlign((memHandle *) &movie->dataTags, (movie->dataSize / 0xFFFF0 + 1) * 2 + 64, 64);
    sceIpuInit();
    movie->status = 1;
    movie->interruptPending = 0;
    movie->sfx.active = 0;
    pMG->numMovies++;
    FlushCache(WRITEBACK_DCACHE);

    pMG->DEBUGNumMoviesPlayed++;

    return i;
}

/*
================
MpegAddTextureMovieLowLevel

Adds a movie that plays in video memory from *vramBW on, and moves *vramBW behind it
================
*/
int MpegAddTextureMovieLowLevel(u8 *data, s32 size, u32 *vramBW, s32 format, s16 frameSkip)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;
    s32 i;

    if (pMG->numMovies >= 16) {
        return -1;
    }

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile == NULL) {
            break;
        }
    }

    if (i == 0) {
        pMG->curMovie = 0;
    }

    movie = &pMG->movies[i];
    movie->dataSize = size;
    movie->dataFile = data;
    movie->format = format;
    movie->origin_x = 0;
    movie->origin_y = 0;
    movie->width = ((u16 *) movie->dataFile)[4];
    movie->height = ((u16 *) movie->dataFile)[5];
    movie->nframes = ((u32 *) movie->dataFile)[3] - 1;
    movie->pPath3tag2 = NULL;
    movie->frameSkip = 0;
    movie->frameSkipReset = frameSkip;
    movie->frame_cnt = movie->nframes;
    movie->mbx = movie->width >> 4;
    movie->mby = movie->height >> 4;
    movie->mbxXmby = movie->mbx * movie->mby;

    movie->texbp = *vramBW;
    movie->texbw = movie->width >> 6;
    MemBlockAllocLoAlign((memHandle *) &movie->cscBuff, movie->width * movie->height * 4, 64);
    MemBlockAllocLoAlign((memHandle *) &movie->pPath3tag, (movie->mbx * movie->mby * 6 + 10) * 16, 64);
    SyncDCache(movie->pPath3tag, (u8 *) movie->pPath3tag + (movie->mbx * movie->mby * 6 + 10) * 16);

    MemBlockAllocLoAlign((memHandle *) &movie->dataTags, (movie->dataSize / 0xFFFF0 + 1) * 4 + 64, 64);
    sceIpuInit();
    movie->status = 1;
    movie->interruptPending = 0;
    movie->sfx.active = 0;
    pMG->numMovies++;
    *vramBW += movie->width * movie->height / 128;
    FlushCache(WRITEBACK_DCACHE);
    return i;
}

/*
================
MpegAddTextureScreenLowLevel

The same for a buffer of 1024 pixels in width
================
*/
int MpegAddTextureScreenLowLevel(u8 *data, s32 size, u32 *vramBW, s32 format, s16 frameSkip)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;
    s32 i;

    if (pMG->numMovies >= 16) {
        return -1;
    }

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile == NULL) {
            break;
        }
    }

    if (i == 0) {
        pMG->curMovie = 0;
    }

    movie = &pMG->movies[i];
    movie->dataSize = size;
    movie->dataFile = data;
    movie->format = format;
    movie->origin_x = 0;
    movie->origin_y = 0;
    movie->width = ((u16 *) movie->dataFile)[4];
    movie->height = ((u16 *) movie->dataFile)[5];
    movie->nframes = ((u32 *) movie->dataFile)[3] - 1;
    movie->pPath3tag2 = NULL;
    movie->frameSkip = 0;
    movie->frameSkipReset = frameSkip;
    movie->frame_cnt = movie->nframes;
    movie->mbx = movie->width >> 4;
    movie->mby = movie->height >> 4;
    movie->mbxXmby = movie->mbx * movie->mby;

    movie->texbp = *vramBW;
    movie->texbw = 16;
    MemBlockAllocLoAlign((memHandle *) &movie->cscBuff, movie->width * movie->height * 4, 64);
    MemBlockAllocLoAlign((memHandle *) &movie->pPath3tag, (movie->mbx * movie->mby * 6 + 10) * 16, 64);
    SyncDCache(movie->pPath3tag, (u8 *) movie->pPath3tag + (movie->mbx * movie->mby * 6 + 10) * 16);

    MemBlockAllocLoAlign((memHandle *) &movie->dataTags, (movie->dataSize / 0xFFFF0 + 1) * 4 + 64, 64);
    sceIpuInit();
    movie->status = 1;
    movie->interruptPending = 0;
    movie->sfx.active = 0;
    pMG->numMovies++;
    *vramBW += movie->width * movie->height / 128;
    FlushCache(WRITEBACK_DCACHE);
    return i;
}

/*
================
MpegFreeMovie

Frees a movie. False if there is none of this number
================
*/
bool MpegFreeMovie(s32 movieNum)
{
    sMpegClass *pMG = &gMpegVar;

    if (pMG->movies[movieNum].dataFile) {
        FlushCache(WRITEBACK_DCACHE);
        while (pMG->movies[movieNum].interruptPending) {    // BUG: loaded only once, so this never ends if the picture isn't ready
        }
        FlushCache(WRITEBACK_DCACHE);
        MemBlockFree((memHandle *) &pMG->movies[movieNum].pPath3tag);
        if (pMG->movies[movieNum].pPath3tag2) {
            MemBlockFree((memHandle *) &pMG->movies[movieNum].pPath3tag2);
        }
        MemBlockFree((memHandle *) &pMG->movies[movieNum].dataTags);
        MemBlockFree((memHandle *) &pMG->movies[movieNum].cscBuff);
        pMG->movies[movieNum].dataFile = NULL;
        pMG->movies[movieNum].pPath3tag2 = NULL;
        pMG->movies[movieNum].sfx.active = 0;

        pMG->numMovies--;
        FlushCache(WRITEBACK_DCACHE);
        return true;
    }

    return false;
}

/*
================
MpegPlayAllTextures

Decodes a picture of the first movie that is due. The interrupt handler goes on with the others
================
*/
void MpegPlayAllTextures(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;
    sIdec_Movie *movie;

    pMG->chainMovies = 1;
    for (i = 0; i < 16; i++) {
        movie = &pMG->movies[i];

        if (movie->dataFile) {
            movie->frameSkip--;
            if (movie->frameSkip < 0) {
                if (movie->frameSkipReset == 31) {
                    // this movie holds some of its pictures
                    if (movie->frame_cnt != 1 && movie->frame_cnt != 10 && movie->frame_cnt != 18 && movie->frame_cnt != 28) {
                        movie->frameSkip = 2;
                    } else {
                        movie->frameSkip = 80;
                    }
                } else {
                    movie->frameSkip = movie->frameSkipReset;
                }
            }

            if (!(movie->status & 2) && (movie->frameSkip == 0 || (movie->status & 1))) {
                pMG->curMovie = i;
                pMG->repeatFrame = i;
                DecodeMovieToMem(movie);
                break;
            }
        }
    }
}

/*
================
MpegNextFrame

Decodes the next picture of a movie. Returns the number of the last one
================
*/
s32 MpegNextFrame(s32 num)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;

    pMG->chainMovies = 0;
    movie = &pMG->movies[num];

    if (movie->dataFile) {
        pMG->curMovie = num;
        DecodeMovieToMem(movie);
    }
    return movie->frame_cnt;
}

/*
================
MpegMovieToVram

Loads the picture of a movie to the video memory
================
*/
void MpegMovieToVram(s32 num)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;

    movie = &pMG->movies[num];
    if (movie->dataFile) {
        sceGsSyncPath(0, 0);
        loadImage(movie->pPath3tag);
    }
}

/*
================
MpegUploadAllTextures

Loads the pictures of all movies that aren't stopped
================
*/
void MpegUploadAllTextures(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;
    sIdec_Movie *movie;

    for (i = 0; i < 16; i++) {
        movie = &pMG->movies[i];
        if (movie->dataFile && !(movie->status & 2)) {
            sceGsSyncPath(0, 0);
            loadImage(pMG->movies[i].pPath3tag);

            if (pMG->movies[i].sfx.active) {
                if (pMG->movies[i].frame_curr != pMG->movies[i].frame_cnt) {
                    pMG->movies[i].frame_curr = pMG->movies[i].frame_cnt;
                }
            }
        }
    }
}

/*
================
MpegUploadAllTexturesEvenStopped

The same for all movies
================
*/
void MpegUploadAllTexturesEvenStopped(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (pMG->movies[i].dataFile) {
            sceGsSyncPath(0, 0);
            loadImage(pMG->movies[i].pPath3tag);

            if (pMG->movies[i].sfx.active) {
                if (pMG->movies[i].frame_curr != pMG->movies[i].frame_cnt) {
                    pMG->movies[i].frame_curr = pMG->movies[i].frame_cnt;
                }
            }
        }
    }
}

/*
================
MpegPlayFirstMovie

Decodes a picture of the first movie in every second frame and loads it into both frame buffers, one after the other
================
*/
void MpegPlayFirstMovie(void)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;
    sIdec_Movie *movie;

    pMG->chainMovies = 0;
    if (!(XGetInteger(X_INTEGER_FRAME_NUMBER) & 1)) {
        for (i = 0; i < 16; i++) {
            movie = &pMG->movies[i];

            if (movie->dataFile) {
                if (!(movie->status & 2)) {
                    pMG->curMovie = i;
                    pMG->repeatFrame = i;
                    DecodeMovieToMem(movie);
                    break;
                }
            }
        }
        if (pMG->repeatFrame != -1) {
            movie = &pMG->movies[pMG->repeatFrame];

            if (movie->dataFile) {
                sceGsSyncPath(0, 0);
                loadImage(movie->pPath3tag);
            }
        }
    } else {
        if (pMG->repeatFrame != -1) {
            movie = &pMG->movies[pMG->repeatFrame];

            if (movie->dataFile) {
                sceGsSyncPath(0, 0);
                loadImage(movie->pPath3tag2);
            }
        }
    }
}

/*
================
MpegMovieStatus

Changes what a movie does. The bits are 1 to play it from the start, 2 to stop it, 4 to begin again at the end and 8 not to
================
*/
void MpegMovieStatus(s32 movieNum, s32 status)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;

    movie = &pMG->movies[movieNum];

    if (movie->dataFile) {
        // play it from the start
        if ((status & 1) && (movie->status & 2)) {
            movie->status ^= 2;
            movie->status |= 1;
        }
        // stop it
        if ((status & 2) && !(movie->status & 2)) {
            movie->status |= 2;
        }
        // begin again at the end
        if ((status & 4) && !(movie->status & 4)) {
            movie->status |= 4;
        }
        // stop at the end
        if ((status & 8) && (movie->status & 4)) {
            movie->status ^= 4;
        }
    }
}

/*
================
MpegMovieGetStatus

What a movie does: 1 when it is to begin, 2 when it is stopped, 4 when it begins again at the end
================
*/
s32 MpegMovieGetStatus(s32 movieNum)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;

    movie = &pMG->movies[movieNum];

    return movie->status;
}

/*
================
MpegMovieSfxInit

Sets which sounds a movie has, and at which pictures. Nothing plays them in the release
================
*/
void MpegMovieSfxInit(s32 movieNum, sMovieSfxRes *pSfxParams)
{
    sMpegClass *pMG = &gMpegVar;
    sIdec_Movie *movie;
    sMovieSfxFrame *pFrameInfo;
    s32 ct;

    movie = &pMG->movies[movieNum];

    movie->sfx.active = pSfxParams->active;

    pFrameInfo = &pSfxParams->frameInfo;

    for (ct = 0; ct < movie->sfx.active; ct++) {
        movie->sfx.frames[ct] = pFrameInfo->frame;
        movie->sfx.vags[ct] = pFrameInfo->vag >> 2;
        pFrameInfo++;
    }
    movie->sfx.curTrigger = 0;
}

/*
================
handler

The interrupt at the end of a picture: decodes one of the next movie
================
*/
int handler(int ch)
{
    sMpegClass *pMG = &gMpegVar;
    s32 i;
    sIdec_Movie *movie;

    pMG->movies[pMG->curMovie].frame_cnt++;
    pMG->movies[pMG->curMovie].interruptPending = 0;

    *IPU_CMD = 0x40000020;    // over the 32 bits behind the picture
    sceIpuSync(0, 0);
    sceIpuStopDMA(&pMG->movies[pMG->curMovie].env);

    if (pMG->chainMovies && !pMG->movies[pMG->curMovie].pPath3tag2) {
        for (i = pMG->curMovie + 1; i < 16; i++) {
            movie = &pMG->movies[i];

            if (movie->dataFile) {
                movie->frameSkip--;
                if (movie->frameSkip < 0) {
                    if (movie->frameSkipReset == 31) {
                        // this movie holds some of its pictures
                        if (movie->frame_cnt != 1 && movie->frame_cnt != 10 && movie->frame_cnt != 18 && movie->frame_cnt != 28) {
                            movie->frameSkip = 2;
                        } else {
                            movie->frameSkip = 80;
                        }
                    } else {
                        movie->frameSkip = movie->frameSkipReset;
                    }
                }

                if (!(movie->status & 2) && movie->frameSkip == 0) {
                    pMG->curMovie = i;
                    DecodeMovieToMem(movie);
                    break;
                }
            }
        }
    }

    ExitHandler();
    return 0;
}

/*
================
setToIPUtags

Writes the DMA chain that sends a film to the image processing unit, in pieces of less than a megabyte
================
*/
static void setToIPUtags(u_int *tag, u_char *p, int size)
{
    s32 chunksize;
    u32 *unctag = (u32 *) (((u_int) tag & 0x0FFFFFFF) | 0x20000000);
    u8 *dmap = (u8 *) ((u_int) p & 0x0FFFFFFF);

    while (size > 0) {
        chunksize = size > 0xFFFF0 ? 0xFFFF0 : size;
        size -= chunksize;
        scTag(unctag, dmap, size ? 3 : 0, (chunksize + 15) / 16);
        unctag += 4;
        dmap += chunksize;
    }
}

/*
================
setDMAtoIPU

Starts to send the movie to the image processing unit
================
*/
static void setDMAtoIPU(u_int *tag)
{
    *D4_TADR = (u_int) tag & 0x0FFFFFFF;
    *D4_QWC = 0;
    *D4_CHCR = 0x105;
}

/*
================
setDMAfromIPU

Starts to fetch a picture from it. count is the number of its blocks of 16 by 16 pixels
================
*/
static void setDMAfromIPU(sIdec_Movie *movie, sceIpuRGB32 *rgb32, int count)
{
    *D3_MADR = (u_int) rgb32 & 0x0FFFFFFF;
    if (movie->format == 0) {
        *D3_QWC = count * (16 * 16 * 4 / 16);
    } else {
        *D3_QWC = count * (16 * 16 * 2 / 16);
    }
    *D3_CHCR = 0x100;
}

/*
================
getFlags

Reads the byte in front of a picture
================
*/
static u_int getFlags(void)
{
    u32 ret;

    *IPU_CMD = 0x40000000;
    sceIpuSync(0, 0);
    ret = *IPU_CMD;
    ret >>= 24;
    sceIpuSync(0, 0);
    *IPU_CMD = 0x40000008;
    sceIpuSync(0, 0);
    return ret;
}

/*
================
ReadIPUHeader

Takes the size and the number of pictures from the head of a movie, and gets the memory for it
================
*/
void ReadIPUHeader(sIdec_Movie *movie)
{
    movie->width = ((u16 *) movie->dataFile)[4];
    movie->height = ((u16 *) movie->dataFile)[5];
    movie->nframes = ((u32 *) movie->dataFile)[3] - 1;

    movie->frame_cnt = movie->nframes;

    movie->mbx = movie->width >> 4;
    movie->mby = movie->height >> 4;
    movie->mbxXmby = movie->mbx * movie->mby;
    movie->format = 0;

    MemBlockAllocLoAlign((memHandle *) &movie->cscBuff, movie->width * movie->height * 4, 64);

    movie->texbp = 0;
    movie->texbw = 10;
    MemBlockAllocLo((memHandle *) &movie->pPath3tag, (movie->mbx * movie->mby * 6 + 10) * 16);

    movie->texbp = 0xA00;
    movie->texbw = 10;
    MemBlockAllocLoAlign((memHandle *) &movie->pPath3tag2, (movie->mbx * movie->mby * 6 + 10) * 16, 64);

    MemBlockAllocLo((memHandle *) &movie->dataTags, (movie->dataSize / 0xFFFF0 + 1) * 4 + 64);
}

/*
================
DecodeMovieToMem

Starts the decoding of a movie's next picture. The interrupt handler hears of its end
================
*/
void DecodeMovieToMem(sIdec_Movie *movie)
{
    u_int flag;

    if (movie->frame_cnt == movie->nframes || (movie->status & 1)) {
        if (!(movie->status & 5)) {
            movie->status |= 2;
            return;
        }

        setToIPUtags(movie->dataTags, movie->dataFile + 16, movie->dataSize);

        *IPU_CTRL = 0x40000000;
        sceIpuSync(0, 0);

        *IPU_CMD = 0;
        sceIpuSync(0, 0);

        setDMAtoIPU(movie->dataTags);

        *IPU_CTRL = 0;

        sceIpuStopDMA(&movie->env);

        movie->frame_cnt = 0;
        if (movie->status & 1) {
            movie->status ^= 1;
        }
    }

    movie->interruptPending = 1;

    sceIpuRestartDMA(&movie->env);

    setDMAfromIPU(movie, movie->cscBuff, movie->mbxXmby);

    *IPU_CMD = 0x40000000;
    sceIpuSync(0, 0);
    flag = *IPU_CMD;
    flag = (flag >> 24) & 0xFF;
    sceIpuSync(0, 0);
    *IPU_CMD = 0x40000008;
    sceIpuSync(0, 0);
    *IPU_CMD = 0x91000000;
    *IPU_CTRL = (flag & 0xFB) << 16;

    if (movie->format == 0) {
        *IPU_CMD = 0x14010000 | (((flag >> 2) & 1) << 24);
    } else {
        *IPU_CMD = 0x1C010000 | (((flag >> 2) & 1) << 24);
    }
    sceIpuSync(0, 0);
}
