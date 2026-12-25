// popupchar.c -- the riders' faces that pop up during a race: a film and its sound, streamed in when asked for

#include "common.h"
#include "res/inc/res.h"

static s32 lPopUp_PitChief = 100;
sPopUpCharClass gPopUpVar;
static u16 lPopupCharRequested[9][8];

/*
================
PopupCharInit

Prepares the films of a level
================
*/
void PopupCharInit(void)
{
    MpegLvlInit();

    gPopUpVar.CurrSoundBank = -1;
    gPopUpVar.CurrMovieIndex = -1;
    gPopUpVar.RequestedMovieIndex = -1;
    gPopUpVar.CurrMovieAddress = 0;
    gPopUpVar.State = 0;
    gPopUpVar.SoundSource = -1;
    gPopUpVar.pRes = NULL;
    gPopUpVar.pTexture = NULL;
    gPopUpVar.MpegId = 0;
    gPopUpVar.MpegSize = 0;

    ResLoad("CHARPS2N.POP", (void **) &gPopUpVar.pRes, 10);
}

/*
================
PopupCharTerm

Frees them
================
*/
void PopupCharTerm(void)
{
    if (gPopUpVar.CurrMovieAddress) {
        if (gPopUpVar.State == 2) {
            MpegFreeMovie(gPopUpVar.MpegId);
            ResStreamFree(gPopUpVar.pRes, (void **) gPopUpVar.CurrMovieAddress);
            gPopUpVar.CurrMovieIndex = -1;
            gPopUpVar.RequestedMovieIndex = -1;
            gPopUpVar.CurrMovieAddress = 0;
        }
    }

    ResFree((void **) &gPopUpVar.pRes);

    if (gPopUpVar.pTexture) {
        XDeleteTexture(&gPopUpVar.pTexture);
    }
}

/*
================
PopupCharProcess

Goes on with a film during the race, and stops it otherwise
================
*/
void PopupCharProcess(sGameClass *pGameVar)
{
    switch (pGameVar->gameState) {
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE:
    case GAME_STATE_ATTRACTMODE_INIT:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        PopupCharStop();
        break;

    case GAME_STATE_RACE:
        PopupCharInternalProcess();
        break;
    }
}

/*
================
PopupCharRequest

A message has ten versions. One at random is taken, or the next one that hasn't been heard yet.
The pit chief's messages wait while a film is running
================
*/
void PopupCharRequest(eXGRider rider, u32 message)
{
    s32 subMessage;
    s32 bit;
    s32 count = 10;

    switch (gGameVar.gameState) {
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE:
    case GAME_STATE_ATTRACTMODE_INIT:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        return;

    case GAME_STATE_RACE:
        break;
    }

    if (gGameVar.bIsReplay) {
        return;
    }

    if (gPopUpVar.CurrMovieAddress) {
        if (rider == RIDER_WHOCARES) {
            lPopUp_PitChief = message < lPopUp_PitChief ? message : lPopUp_PitChief;
        }
        return;
    }

    if (rider >= RIDER_MAX) {
        return;
    }

    if (message >= 8) {
        return;
    }

    if (rider == RIDER_WHOCARES && message >= 5) {
        return;
    }

    subMessage = RandomGetNDRange2(0, 9);
    bit = 1 << subMessage;

    while (count--) {
        if (lPopupCharRequested[rider][message] >= 0x3FF) {
            lPopupCharRequested[rider][message] = 0;
        }

        if (!(lPopupCharRequested[rider][message] & bit)) {
            lPopupCharRequested[rider][message] |= bit;
            break;
        }

        subMessage++;
        bit <<= 1;
        if (subMessage >= 10) {
            subMessage = 0;
            bit = 1;
        }
    }

    subMessage += message * 10;

    switch (rider) {
    case RIDER_DIVA:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pDiva->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 7;
        break;

    case RIDER_MARKIV:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pMK4->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 12;
        break;

    case RIDER_GEKKO:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pGekko->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 9;
        break;

    case RIDER_JAKAR:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pJakar->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 13;
        break;

    case RIDER_INFERNO:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pInferno->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 10;
        break;

    case RIDER_ROMULUS:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pRomulus->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 11;
        break;

    case RIDER_KATRINA:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pKatarina->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 8;
        break;

    case RIDER_JESUIT:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pJesuit->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 6;
        break;

    case RIDER_WHOCARES:
        gPopUpVar.CurrMovieAddress = (u32) &gPopUpVar.pRes->pPopUps->pPitChief->pPops[subMessage];
        gPopUpVar.CurrSoundBank = 5;
        break;

    default:
        return;
    }

    if (*(u32 *) gPopUpVar.CurrMovieAddress == 0) {
        gPopUpVar.CurrMovieAddress = 0;

        if (lPopUp_PitChief < 5) {
            PopupCharRequest(RIDER_WHOCARES, lPopUp_PitChief);
            lPopUp_PitChief = 100;
        }
        return;
    }

    gPopUpVar.RequestedMovieIndex = subMessage;
    gPopUpVar.DEBUGRider = rider;
    gPopUpVar.DEBUGSubMessage = subMessage;
}

/*
================
PopupCharInternalProcess

Loads the film that was asked for, runs it with its sound, and stops it at its end. State is 0 without a film, 1 while it loads and 2
while it runs
================
*/
void PopupCharInternalProcess(void)
{
    if (gPopUpVar.CurrMovieAddress) {
        if (gPopUpVar.State == 1) {
            if (ResIsStreamLoaded((void *) gPopUpVar.CurrMovieAddress)) {
                if (gSoundVar.bikeComputerSource == -1) {
                    s32 fuzz1;
                    s32 fuzz2;

                    gPopUpVar.State = 2;

                    XCreateTexture(&gPopUpVar.pTexture, 128, 128, X_TEXTURE_HARDWARE_TARGET);

                    gPopUpVar.MpegId =
                            MpegAddTextureMovie(*(u8 **) gPopUpVar.CurrMovieAddress, gPopUpVar.MpegSize, gPopUpVar.pTexture, 0);
                    MpegMovieStatus(gPopUpVar.MpegId, 1);

                    fuzz1 = SndCreateSource(21, 0);
                    fuzz2 = SndCreateSource(21, 1);
                    SoundBikeComputerQueueSource(fuzz1, true);

                    if (gPopUpVar.SoundSource == -1) {
                        printf("POPUP:CRAP!\n");
                    }
                    SoundBikeComputerQueueSource(gPopUpVar.SoundSource, false);
                    SoundBikeComputerQueueSource(fuzz2, false);

                    gPopUpVar.SoundSource = -1;
                }
            } else {
                ResStreamLoad(gPopUpVar.pRes, (void **) gPopUpVar.CurrMovieAddress, NULL);
            }
        } else if (gPopUpVar.State == 2) {
            if (MpegMovieGetStatus(gPopUpVar.MpegId) & 2) {
                PopupCharStop();
            }
        }
    }

    if (gPopUpVar.CurrMovieIndex == -1 && gPopUpVar.RequestedMovieIndex != -1 && gPopUpVar.SoundSource == -1) {
        gPopUpVar.CurrMovieIndex = gPopUpVar.RequestedMovieIndex;
        gPopUpVar.RequestedMovieIndex = -1;
        gPopUpVar.State = 1;

        gPopUpVar.MpegSize = ResStreamGetSize(gPopUpVar.pRes, (void **) gPopUpVar.CurrMovieAddress);
        if (gPopUpVar.MpegSize < 0) {
            gPopUpVar.CurrMovieAddress = 0;
            gPopUpVar.State = 0;
            return;
        }

        ResStreamLoad(gPopUpVar.pRes, (void **) gPopUpVar.CurrMovieAddress, NULL);
        gPopUpVar.SoundSource = SndCreateSource(gPopUpVar.CurrSoundBank, gPopUpVar.CurrMovieIndex);
    }

    if (!gPopUpVar.CurrMovieAddress && lPopUp_PitChief < 5) {
        PopupCharRequest(RIDER_WHOCARES, lPopUp_PitChief);
        lPopUp_PitChief = 100;
    }
}

/*
================
PopupCharGetTexture

The texture with the film, or NULL if none is running
================
*/
sXTexture *PopupCharGetTexture(void)
{
    if (gPopUpVar.CurrMovieAddress && gPopUpVar.State == 2) {
        return gPopUpVar.pTexture;
    }

    return NULL;
}

/*
================
PopupCharStop

Stops the film, and frees it
================
*/
void PopupCharStop(void)
{
    if (gPopUpVar.State == 2) {
        MpegFreeMovie(gPopUpVar.MpegId);

        if (gPopUpVar.pTexture) {
            XDeleteTexture(&gPopUpVar.pTexture);
        }

        if (gPopUpVar.CurrMovieAddress) {
            ResStreamFree(gPopUpVar.pRes, (void **) gPopUpVar.CurrMovieAddress);
        }

        gPopUpVar.State = 0;
        gPopUpVar.CurrMovieAddress = 0;
        gPopUpVar.CurrMovieIndex = -1;
        gPopUpVar.CurrSoundBank = -1;
        gPopUpVar.RequestedMovieIndex = -1;
        gPopUpVar.SoundSource = -1;
        gPopUpVar.MpegSize = 0;
    }
}
