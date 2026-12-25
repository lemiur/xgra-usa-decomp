// worldrender.c -- draws the world: chooses the visible objects and their level of detail, and sorts those with alpha
//
// Also the texts and the camera of the introduction, the countdown at the start and the results at the end of a race.

#include "common.h"
#include "main/inc/cycle.h"
#include "main/inc/xg4camera.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "maths/inc/maths.h"
#include "utility/inc/utility.h"
#include "maths/inc/plane.h"

sWorldRenderClass gWorldRender;
sWorldRenderPlanes gWorldPlanes;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
s32 gcounttemp;
f32 gCountDownRand[4];
bool gCountDownState[4][2];
u32 gCountTime;
u32 gOldCountTime;
u32 gTimeSlice;
sINTROTEXT introText[5];
u32 introTextCount;
u32 introTextSlots[5];
f32 introTextPosY[5];
u32 introTextMessages[6];
s32 framePlop;
s32 countAABB;
s32 countVisCheck;

/*
================
dprintf

Does nothing in the release
================
*/
void dprintf(char *format, ...)
{
}

u32 gCOLL = 0xFFFFFFFF;
f32 gPOSx = 1.0f;
f32 gPOSy = 1.0f;
s32 gPreviousATXframe = 0;
s32 gCurrentATXframe = 0;
s32 gbStartHack = 0;
s32 gStartC0 = 0;
s32 gStartC1 = 1;
s32 gCountdownState = 0;
f32 gCountDownPosition = 0.0f;

// the start robot's frame for each 75 ms of the countdown
u8 countDownFrames[64] = {
    0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 6, 6, 7, 7, 7, 7,
    7, 7, 7, 8, 8, 8, 9, 9, 10, 0, 10, 0, 10, 0, 10, 0,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10
};
u8 countDownGrid[3] = { 0, 7, 14 };

s32 ginvisnodes = 0;
s32 gvisnodes = 0;
s32 gparvisnodes = 0;
s32 gendnodeshit = 0;

u32 introTitleTextList[6] = { 1648, 1808, 1969, 1403, 1404, 1405 };
u32 introInfoTextList[6] = { 1738, 1738, 1738, 1738, 1738, 1738 };

// by level number
sLevelAmbientVar gLevelAmbientVars[65] = {
    { 0 },
    { true, 0.4f, 50.0f, 600.0f, 200, 210, 180, X_FOGTYPE_LINEAR, 10, 8, 5, 255, 237, 237, 0.75f },
    { true, 1.0f, 5.0f, 600.0f, 40, 40, 50, X_FOGTYPE_LINEAR, 4, 5, 7, 153, 196, 228, 0.6f },
    { true, 0.6f, 50.0f, 600.0f, 10, 20, 40, X_FOGTYPE_LINEAR, 10, 8, 5, 255, 237, 237, 0.75f },
    { true, 0.6f, 50.0f, 600.0f, 10, 20, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 153, 196, 228, 0.6f },
    { true, 0.75f, 300.0f, 3000.0f, 220, 220, 250, X_FOGTYPE_LINEAR, 22, 24, 28, 223, 214, 200, 1.2f },
    { false, 0.2f, 400.0f, 1000.0f, 100, 200, 200, X_FOGTYPE_LINEAR, 12, 18, 20, 29, 73, 86, 2.5f },
    { true, 0.75f, 300.0f, 3000.0f, 220, 220, 250, X_FOGTYPE_LINEAR, 22, 24, 28, 223, 214, 200, 1.2f },
    { false, 0.2f, 400.0f, 1000.0f, 100, 200, 200, X_FOGTYPE_LINEAR, 12, 18, 20, 29, 73, 86, 2.5f },
    { true, 0.5f, 400.0f, 1000.0f, 250, 250, 250, X_FOGTYPE_LINEAR, 20, 17, 15, 255, 239, 175, 1.0f },
    { true, 0.5f, 400.0f, 1000.0f, 0, 0, 0, X_FOGTYPE_LINEAR, 7, 10, 15, 177, 207, 255, 0.5f },
    { true, 0.5f, 400.0f, 1000.0f, 250, 250, 250, X_FOGTYPE_LINEAR, 20, 17, 15, 255, 239, 175, 1.0f },
    { true, 0.5f, 400.0f, 1000.0f, 0, 0, 0, X_FOGTYPE_LINEAR, 7, 10, 15, 177, 207, 255, 0.5f },
    { false, 0.1f, 0.5f, 5000.0f, 0, 10, 10, X_FOGTYPE_LINEAR, 11, 14, 19, 255, 250, 246, 2.0f },
    { false, 0.1f, 0.5f, 5000.0f, 0, 10, 10, X_FOGTYPE_LINEAR, 0, 0, 0, 0, 0, 0, 0.0f },
    { false, 0.1f, 0.5f, 5000.0f, 0, 10, 10, X_FOGTYPE_LINEAR, 11, 14, 19, 255, 250, 246, 2.0f },
    { false, 0.1f, 0.5f, 5000.0f, 0, 10, 10, X_FOGTYPE_LINEAR, 0, 0, 0, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 9, 11, 15, 52, 100, 95, 1.4f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 0, 0, 0, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 9, 11, 15, 52, 100, 95, 1.4f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 0, 0, 0, 0, 0, 0, 0.0f },
    { true, 0.5f, 50.0f, 3000.0f, 200, 230, 100, X_FOGTYPE_LINEAR, 11, 17, 12, 188, 212, 140, 0.7f },
    { false, 0.5f, 50.0f, 3000.0f, 200, 230, 100, X_FOGTYPE_LINEAR, 8, 10, 10, 102, 161, 179, 1.5f },
    { true, 0.5f, 50.0f, 3000.0f, 200, 230, 100, X_FOGTYPE_LINEAR, 11, 17, 12, 188, 212, 140, 0.7f },
    { false, 0.5f, 50.0f, 3000.0f, 200, 230, 100, X_FOGTYPE_LINEAR, 8, 10, 10, 102, 161, 179, 1.5f },
    { true, 0.6f, 500.0f, 3000.0f, 220, 100, 75, X_FOGTYPE_LINEAR, 20, 16, 15, 255, 126, 112, 1.25f },
    { true, 0.7f, 200.0f, 3000.0f, 180, 145, 140, X_FOGTYPE_LINEAR, 4, 5, 7, 32, 32, 53, 2.0f },
    { true, 0.6f, 500.0f, 3000.0f, 220, 100, 75, X_FOGTYPE_LINEAR, 20, 16, 15, 255, 126, 112, 1.25f },
    { true, 0.7f, 200.0f, 3000.0f, 180, 145, 140, X_FOGTYPE_LINEAR, 4, 5, 7, 32, 32, 53, 2.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 15, 17, 20, 0, 0, 0, 0.0f },
    { true, 0.9f, 0.0f, 500.0f, 0, 10, 40, X_FOGTYPE_LINEAR, 4, 5, 7, 0, 0, 0, 0.0f }
};

/*
================
FormatTime

Writes a time as minutes, seconds and thousandths
================
*/
void FormatTime(u32 time, char *text)
{
    char ttime[256];

    if (time) {
        sprintf(ttime, "%d:%02d.%03d", time / 60000, time / 1000 % 60, time % 1000);
    } else {
        sprintf(ttime, "--:--.--");
    }
    strcpy(text, ttime);
}

/*
================
FormatFontStringWidth

How wide a text is
================
*/
f32 FormatFontStringWidth(u8 *text)
{
    u32 len;
    u32 i;
    u16 text16[256];
    u16 chIdx;
    f32 w;

    len = strlen(text);

    for (i = 0; i <= len; i++) {
        switch (text[i]) {
        case '\0':
            text16[i] = 0x4000;
            break;
        case '\n':
        case '\r':
            text16[i] = 0x4013;
            break;
        case '\t':
        case ' ':
            text16[i] = gFontVar.pFont->numChars;
            break;
        default:
            chIdx = text[i];
            chIdx = gFontVar.pFont->pASCIITable[chIdx];
            if (chIdx == 255) {
                chIdx = FontGetMissingCharAlt(text[i]);
            }
            text16[i] = chIdx;
            break;
        }
    }

    FontLineWidth(text16, &w, NULL);
    return w;
}

/*
================
FormatText

Prints a text with a shadow, centred on x. Returns its width
================
*/
f32 FormatText(f32 x, f32 y, u8 *text, f32 zoom)
{
    f32 w;

    y -= zoom * 16.0f;
    FontSetZoom(zoom);
    w = FormatFontStringWidth(text);
    x -= w * 0.5f;

    FontSetColour(0xFF000000);
    FontPrint(x + 1.0f, y + 1.0f, true, text);
    FontSetColour(0xFFFFFFFF);
    FontPrint(x - 1.0f, y - 1.0f, true, text);

    return w;
}

/*
================
FormatKills

Writes the number of kills
================
*/
void FormatKills(u32 kills, u8 *text)
{
    sprintf(text, "%s %d", StringTableGetString(2039), kills);
}

/*
================
ChooseASlot

Takes a free slot at random. After 100 failures it takes one that is in use
================
*/
u32 ChooseASlot(u32 *list, u32 count, u32 *slot)
{
    u32 i;
    u32 j;

    i = 0;
    for (j = 0; j < 100; j++) {
        i = RandomGetND2() % count;
        if (!list[i]) {
            break;
        }
    }

    list[i] = 1;
    *slot = i;

    return i;
}

/*
================
IntroTextStart

Prepares the texts that move over the screen before the race: the track, the laps and others
================
*/
void IntroTextStart(void)
{
    u32 i;
    sRaceInfo *pRI = &gGameVar.raceInfo;

    for (i = 0; i < 5; i++) {
        memset(&introText[i], 0, sizeof(introText[i]));
        introTextSlots[i] = 0;
        introTextPosY[i] = (XGetInteger(X_INTEGER_HEIGHT) - 300.0f) / 5.0f * (i + 0.5f) + 150.0f + (RandomGetND2() & 3) - 2.0f;
    }
    introTextCount = 0;

    for (i = 0; i < 6; i++) {
        introTextMessages[i] = 0;
        introTitleTextList[i] = 1738;
        introInfoTextList[i] = 1738;
    }

    introTitleTextList[0] = pRI->levelNo + 1647;
    introTitleTextList[1] = 1525;
    introTitleTextList[2] = 1806;
    introTitleTextList[3] = 1584;
    introTitleTextList[5] = pRI->numLaps + 1226;
    introInfoTextList[5] = 1503;
    introTitleTextList[4] = 1969;
    introInfoTextList[4] = 1738;
}

/*
================
IntroTextGen

Sends another text over the screen, from the left or from the right
================
*/
void IntroTextGen(void)
{
    u32 i;
    u32 dir;
    f32 delta;
    f32 zoom;
    u8 text[512];
    sINTROTEXT *pIT;

    for (i = 0; i < 5; i++) {
        if (!introText[i].inUse) {
            break;
        }
    }

    if (i != 5) {
        pIT = &introText[i];
        pIT->inUse = true;
        i = ChooseASlot(introTextMessages, 6, &pIT->slotText);
        pIT->titleText = StringTableGetString(introTitleTextList[i]);
        pIT->infoText = StringTableGetString(introInfoTextList[i]);
        pIT->posy = introTextPosY[ChooseASlot(introTextSlots, 5, &pIT->slotPosY)];

        dir = RandomGetND2() & 1;
        delta = (RandomGetND2() & 255) / 255.0f * 2.0f + 1.5f;
        pIT->zoom = zoom = (RandomGetND2() & 255) / 255.0f * 0.4f + 0.5f;

        FontSetResidentFont(1);
        FontSetNonProportional(false);
        FontSetZoom(zoom);
        strcpy(text, pIT->titleText);
        strcat(text, " ");
        strcat(text, pIT->infoText);
        pIT->width = FormatFontStringWidth(text);

        if (dir) {
            pIT->deltax = delta;
            pIT->posx = -pIT->width - (RandomGetND2() & 31);
            pIT->endposx = XGetInteger(X_INTEGER_WIDTH);
        } else {
            pIT->deltax = -delta;
            pIT->posx = (f32) XGetInteger(X_INTEGER_WIDTH) + (f32) (RandomGetND2() & 31);
            pIT->endposx = -pIT->width;
        }
    }
}

/*
================
IntroTextUpdate

Moves the texts, and prints them. When one has left the screen another follows
================
*/
void IntroTextUpdate(void)
{
    u8 text[512];
    sINTROTEXT *pIT;
    u32 i;
    bool change;

    FontSetDefaults();
    XDrawOffset(0, 0);
    XDisable(X_FOG);
    FontSetScissor(true);
    FontSetNonProportional(false);
    FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_TOP);
    FontSetBox(0, 0, 2048, XGetInteger(X_INTEGER_HEIGHT));
    FontSetResidentFont(1);
    FontSetColour(0x80FFFFFF);

    for (i = 0; i < 5; i++) {
        pIT = &introText[i];
        pIT->posx += pIT->deltax;
        if (pIT->inUse) {
            strcpy(text, pIT->titleText);
            strcat(text, " ");
            strcat(text, pIT->infoText);
            FontSetZoom(pIT->zoom);
            FontPrint(pIT->posx, pIT->posy, true, text);
        }

        change = false;
        if (pIT->deltax >= 0.0f) {
            if (pIT->posx > pIT->endposx) {
                change = true;
            }
        } else {
            if (pIT->posx < pIT->endposx) {
                change = true;
            }
        }

        if (change) {
            pIT->inUse = false;
            introTextSlots[pIT->slotPosY] = 0;
            introTextMessages[pIT->slotText] = 0;
            IntroTextGen();
        }
    }

    // four texts, one after the other
    if (gCountTime >= 60 && gOldCountTime < 60) {
        IntroTextGen();
    }
    if (gCountTime >= 1000 && gOldCountTime < 1000) {
        IntroTextGen();
    }
    if (gCountTime >= 2000 && gOldCountTime < 2000) {
        IntroTextGen();
    }
    if (gCountTime >= 3000 && gOldCountTime < 3000) {
        IntroTextGen();
    }
}

/*
================
WorldRenderGameTerm

Does nothing
================
*/
void WorldRenderGameTerm(void)
{
}

/*
================
WorldRenderLevelInit

Sets the fog, the sun and the ambient light of a level, and starts what moves in it
================
*/
void WorldRenderLevelInit(tTime time, sWorldRenderWorld *pWorld, u32 levelnum, void *pSplineAnimRes)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    s32 i;

    pWorldRender->SelectionSet = 0;
    pWorldRender->bShowEndFrameInfo = 0;
    pWorldRender->bTrackOnly = 0;
    pWorldRender->cameraNum = 0;

    pWorldRender->bFog = gLevelAmbientVars[levelnum].bActive;
    pWorldRender->fogDensity = gLevelAmbientVars[levelnum].density;
    pWorldRender->fogStart = gLevelAmbientVars[levelnum].start;
    pWorldRender->fogEnd = gLevelAmbientVars[levelnum].end;
    pWorldRender->fogRed = gLevelAmbientVars[levelnum].red;
    pWorldRender->fogGreen = gLevelAmbientVars[levelnum].green;
    pWorldRender->fogBlue = gLevelAmbientVars[levelnum].blue;
    pWorldRender->fogType = gLevelAmbientVars[levelnum].type;
    pWorldRender->SunPower = gLevelAmbientVars[levelnum].SunPower;
    pWorldRender->SunR = gLevelAmbientVars[levelnum].SunR;
    pWorldRender->SunG = gLevelAmbientVars[levelnum].SunG;
    pWorldRender->SunB = gLevelAmbientVars[levelnum].SunB;
    pWorldRender->ambientR = gLevelAmbientVars[levelnum].ambientR;
    pWorldRender->ambientG = gLevelAmbientVars[levelnum].ambientG;
    pWorldRender->ambientB = gLevelAmbientVars[levelnum].ambientB;

    for (i = 0; i < 2; i++) {
        pWorldRender->FogControl[i].current.density = pWorldRender->FogControl[i].def.density = pWorldRender->fogDensity;
        pWorldRender->FogControl[i].current.start = pWorldRender->FogControl[i].def.start = pWorldRender->fogStart;
        pWorldRender->FogControl[i].current.end = pWorldRender->FogControl[i].def.end = pWorldRender->fogEnd;
        pWorldRender->FogControl[i].current.red = pWorldRender->FogControl[i].def.red = pWorldRender->fogRed;
        pWorldRender->FogControl[i].current.green = pWorldRender->FogControl[i].def.green = pWorldRender->fogGreen;
        pWorldRender->FogControl[i].current.blue = pWorldRender->FogControl[i].def.blue = pWorldRender->fogBlue;
        pWorldRender->FogControl[i].current.type = pWorldRender->FogControl[i].def.type = pWorldRender->fogType;
        pWorldRender->FogControl[i].activeTrigger = 0;
    }

    pWorldRender->DYNSolidListPosition = 0;
    for (i = 0; i < 2; i++) {
        pWorldRender->QSortNumEntries[i] = 0;
        pWorldRender->QSortNumDYNALPHAEntries[i] = 0;
    }

    pWorldRender->highestframerate = 0;
    pWorldRender->TrackTexPassNumber = 4;
    pWorldRender->SceneryTexPassNumber = 4;

    WorldSplineAnimInit(time, pSplineAnimRes);
    WorldAnimLevelInit(pWorld);
    WorldRenderIntroCamInit();
    X_ATXSetToFrame(4, 10);
}

/*
================
WorldRenderLevelTerm

Ends what moves in the level
================
*/
void WorldRenderLevelTerm(void)
{
    WorldSplineAnimTerm();
    WorldAnimLevelTerm();
}

/*
================
WorldRenderUpdate

Resets the countdown outside a race
================
*/
void WorldRenderUpdate(sGameClass *pGameVar)
{
    switch (pGameVar->gameState) {
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACE:
    case GAME_STATE_ATTRACTMODE:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        break;
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE_INIT:
        CountDownResetValues();
        break;
    }
}

/*
================
WorldRenderRender

Draws the world in a race. Otherwise it resets the countdown
================
*/
void WorldRenderRender(sGameClass *pGameVar, sWorldRenderWorld *pWorld)
{
    switch (pGameVar->gameState) {
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACE:
    case GAME_STATE_ATTRACTMODE:
        WorldRenderProcess(pGameVar, pWorld);
        break;
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE_INIT:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        CountDownResetValues();
        break;
    }
}

/*
================
WorldRenderIntroCamInit

Starts the camera that shows the track with its first scene
================
*/
void WorldRenderIntroCamInit(void)
{
    sWorldRenderClass *pWorldRenderVar = &gWorldRender;

    pWorldRenderVar->introCam.timeStart = 0;
    pWorldRenderVar->introCam.camHandle = 0;
    pWorldRenderVar->introCam.camCurrScene = 0;
    pWorldRenderVar->introCam.pIntroCam = NULL;
}

/*
================
FogControlUpdate

Moves the fog from one setting to another. dist is how much of the way is still to go
================
*/
void FogControlUpdate(sFOGCONTROL *pFog)
{
    f32 dist;

    // both styles fade in the same way
    if (pFog->stylee == 0) {
        dist = 1.0f - pFog->dist;
    } else {
        dist = 1.0f - pFog->dist;
    }

    pFog->current.density = pFog->from.density - dist * pFog->delta.density;
    pFog->current.start = pFog->from.start - dist * pFog->delta.start;
    pFog->current.end = pFog->from.end - dist * pFog->delta.end;
    pFog->current.red = pFog->from.red - dist * pFog->delta.red;
    pFog->current.green = pFog->from.green - dist * pFog->delta.green;
    pFog->current.blue = pFog->from.blue - dist * pFog->delta.blue;
}

/*
================
FogControlSet

Turns the fog on with these values
================
*/
void FogControlSet(sLevelFogVar *pLevelFogVar)
{
    XFog(X_FOGTYPE_LINEAR, pLevelFogVar->density, pLevelFogVar->start, pLevelFogVar->end, pLevelFogVar->red, pLevelFogVar->green,
            pLevelFogVar->blue);
    XEnable(X_FOG);
}

s32 heightAdjust = 150;
s32 scroll = 600;

/*
================
WorldRenderProcess

Draws all pictures of a frame: the world, the effects and the HUD of each camera. Also moves the camera that shows the track, and starts
the countdown when that is over
================
*/
void WorldRenderProcess(sGameClass *pGameVar, sWorldRenderWorld *pWorld)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    u32 i;
    sVec2 topleft;
    sVec2 widthheight;
    sFOGCONTROL *pFogControl;
    u32 human_bikes;
    u32 cycle;
    char buffer[128];    // unused in the original as well
    static bool WORLDNULL = false;

    pWorldRender->bInRenderer = true;

    WorldSplineAnimRenderProcess();

    if (!gWorldRender.bSkipBikeRender) {
        for (i = 0; i < CycleGetNumCycles(); i++) {
            DYNWorldAddSolidEntry(CycleGetCycle(i), CycleRenderBike);
        }
    }

    pWorldRender->numDYNsoliddrawn = 0;
    pWorldRender->numWLDsoliddrawn = 0;
    pWorldRender->numalphadrawn = 0;
    pWorldRender->LowDetailTrack = 0;
    pWorldRender->MediumDetailTrack = 0;
    pWorldRender->HighDetailTrack = 0;
    pWorldRender->Scenery = 0;

    for (i = 0; i < 2; i++) {
        pWorldRender->QSortNumDYNALPHAEntries[i] = pWorldRender->QSortNumEntries[i];
    }

    human_bikes = 0;
    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        sCycle *pCycle = CycleGetCycle(cycle);

        if (!pCycle->status.alive && !pCycle->raceOverStatsOn) {
            human_bikes = 1;
            break;
        }
    }

    for (i = 0; i < 2; i++) {
        gXG4CameraVar.pCurrRenderCam = &gXG4CameraVar.XG4Camera[i];
        pFogControl = &pWorldRender->FogControl[i];

        if (pFogControl->activeTrigger) {
            if (pFogControl->dist != 0.0f) {
                FogControlUpdate(pFogControl);
            }
            FogControlSet(&pFogControl->current);
        } else if (pFogControl->stylee) {
            FogControlSet(&pFogControl->trigger);
        } else if (pWorldRender->bFog == true) {
            FogControlSet(&pFogControl->def);
        } else {
            XDisable(X_FOG);
        }

        if (XG4CameraActive(i) == true) {
            pWorldRender->cameraNum = i;
            gPSysClass.cameraNum = i;

            topleft.x = gXG4CameraVar.XG4Camera[i].XScissorRect.x;
            topleft.y = gXG4CameraVar.XG4Camera[i].XScissorRect.y;
            widthheight.x = gXG4CameraVar.XG4Camera[i].XScissorRect.width;
            widthheight.y = gXG4CameraVar.XG4Camera[i].XScissorRect.height;

            pWorldRender->QSortNumEntries[i] = pWorldRender->QSortNumDYNALPHAEntries[i];

            DynLightingSetupSpecular(XG4CameraGetPos(i));

            if (gGameVar.gameState == GAME_STATE_RACEFLYBY) {
                pWorldRender->introCam.fov = XG4CameraGetFOV(i);

                if (gLevelVar.pLevelRes->pIntroCam) {
                    if (gLevelVar.pLevelRes->pIntroCam->numCams
                            && pWorldRender->introCam.camCurrScene < gLevelVar.pLevelRes->pIntroCam->numCams) {
                        pWorldRender->introCam.pIntroCam = &gLevelVar.pLevelRes->pIntroCam->pIntroCam[pWorldRender->introCam.camCurrScene];

                        Vec3_Copy(&gXG4CameraVar.XG4Camera[i].lastPos, &gXG4CameraVar.XG4Camera[i].pos);
                        Mat33_Copy(&gXG4CameraVar.XG4Camera[i].oldMat, &gWorldRender.introCam.mat);
                        pWorldRender->introCam.camHandle = SceneUpdateCameraOnly(&gWorldRender.introCam.mat, &gWorldRender.introCam.pos,
                                &gWorldRender.introCam.fov, pWorldRender->introCam.pIntroCam->pCam,
                                gGameVar.gameTimeMS - gWorldRender.introCam.timeStart, 11, 33.333336f);
                        Vec3_Copy(&gXG4CameraVar.XG4Camera[i].pos, &gWorldRender.introCam.pos);
                        Mat33_Copy(&gXG4CameraVar.XG4Camera[i].mat, &gWorldRender.introCam.mat);

                        if (!pWorldRender->introCam.camHandle) {
                            // this scene is over
                            pWorldRender->introCam.camCurrScene++;
                            gXG4CameraVar.introScene = pWorldRender->introCam.camCurrScene;
                            gVeffectVar.specialFlag = true;

                            if (pWorldRender->introCam.camCurrScene != gLevelVar.pLevelRes->pIntroCam->numCams) {
                                pWorldRender->introCam.pIntroCam = &gLevelVar.pLevelRes->pIntroCam->pIntroCam[pWorldRender->introCam.camCurrScene];
                                pWorldRender->introCam.timeStart = gGameVar.gameTimeMS;

                                WeatherToggle(pWorldRender->introCam.pIntroCam->weather, i, true);
                                pWorldRender->introCam.camHandle = SceneUpdateCameraOnly(&gWorldRender.introCam.mat, &gWorldRender.introCam.pos,
                                        &gWorldRender.introCam.fov, pWorldRender->introCam.pIntroCam->pCam,
                                        gGameVar.gameTimeMS - gWorldRender.introCam.timeStart, 11, 33.333336f);
                            }
                        }
                    }
                }

                if (WorldRenderSkipIntro() || !gLevelVar.pLevelRes->pIntroCam) {
                    pWorldRender->introCam.camHandle = 0;
                }

                XG4CameraSetFOV(i, pWorldRender->introCam.fov);
                WorldRenderView(pWorld, &gWorldRender.introCam.mat, &gWorldRender.introCam.pos, gWorldRender.introCam.fov,
                        XG4CameraGetAspectRatio(i), &topleft, &widthheight, i,
                        gXG4CameraVar.XG4Camera[i].XDrawOffsetX, gXG4CameraVar.XG4Camera[i].XDrawOffsetY);
            } else {
                WorldRenderView(pWorld, XG4CameraGetMatrix(i), XG4CameraGetPos(i), XG4CameraGetFOV(i),
                        XG4CameraGetAspectRatio(i), &topleft, &widthheight, i,
                        gXG4CameraVar.XG4Camera[i].XDrawOffsetX, gXG4CameraVar.XG4Camera[i].XDrawOffsetY);
            }

            ParticleSystemSetCamera(i, XG4CameraGetSelSet(i));
            if (!gWorldRender.bSkipVPTRender) {
                VptRenderAll(i);
            }
            WeatherRender(i);
            VeffectRenderSpecialFullScreen(i);
            VeffectHazeFullscreen(i, gGameVar.raceInfo.numHumanPlayers);
            SoundbarrierRender(i);
            BikeShieldRenderAll(i);
            BikeHeadlightRenderAll(i);

            if (!gWorldRender.bSkipHUD) {
                CountDownRender(pGameVar, i);

                if (!pGameVar->bRacePaused) {
                    sCycle *pCycle = CycleGetCycle(i);

                    HudRender(i, human_bikes);
                    if (pCycle->raceOverStatsOn) {
                        RaceOverStatsOn(i, &topleft, &widthheight);
                    }
                }
            }
        }
    }

    ShadowDoShadows();

    if (!pWorldRender->introCam.camHandle && gGameVar.gameState == GAME_STATE_RACEFLYBY) {
        // the end of the introduction
        ObjectLevelTerm();
        WorldSplineAnimReset(gLevelVar.pLevelRes->pSplineAnims, 0);
        pWorldRender->introCam.pIntroCam = NULL;
        gWorldRender.bSkipSelSets = 0;
        GameChangeState(GAME_STATE_COUNTDOWN, __FILE__, 1243);
        SoundEndIntroFlyBy();
        XG4CameraPlayersInit(gGameVar.raceInfo.numHumanPlayers, XG4CAMERA_MODE_FOLLOW_BIKE);
        SoundbarrierInit(gGameVar.raceInfo.numHumanPlayers);
    }

    if (pWorldRender->showCoords) {
        f32 y;
        sTeamMod *pTeamMod;

        FontSetDefaults();
        XDrawOffset(0, 0);
        FontSetColour(0xFFFFFFFF);
        FontSetScissor(false);
        FontSetResidentFont(0);
        FontSetNonProportional(false);
        FontSetBox(100, 200, XGetInteger(X_INTEGER_WIDTH) / 2 + 80, XGetInteger(X_INTEGER_HEIGHT) + heightAdjust);
        FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_BOTTOM);
        y = -24.0f;
        FontPrintf(40.0f, y, true, "C%d T%d", gGameVar.raceInfo.classNo, CycleGetCycle(0)->pPlayer->team);
        y += 12.0f;
        FontPrintf(40.0f, y, true, "B%d E%d", CycleGetCycle(0)->pPlayer->bikeNo - 1, CycleGetCycle(0)->pPlayer->bikeEvo - 1);
        pTeamMod = PhysicsGetBaseAndMods(CycleGetCycle(0), NULL, NULL, NULL, NULL);
        y += 12.0f;
        FontPrintf(40.0f, y, true, "S%d A%d H%d", pTeamMod->speed, pTeamMod->acceleration, pTeamMod->handling);

        FontSetJustify(FONT_JUSTIFY_RIGHT, FONT_V_BOTTOM);
        FontPrintf(0.0f, y, true, "%7.1f\n%7.1f\n%7.1f", gXG4CameraVar.XG4Camera[0].pos.x, gXG4CameraVar.XG4Camera[0].pos.y,
                gXG4CameraVar.XG4Camera[0].pos.z);

        if (gMemVar.pContext->memFree < 100000) {
            y += 12.0f;
            FontPrint(0.0f, y, true, "Low Memory");
        }
        if (gXDmaChannelOverflow[1]) {
            y += 12.0f;
            FontPrint(0.0f, y, true, "Low DMA Space");
        }
        if (gXMemOverflow) {
            y += 12.0f;
            FontPrint(0.0f, y, true, "Low Render Memory");
        }
    }

    for (i = 0; i < 2; i++) {
        pWorldRender->QSortNumEntries[i] = 0;
    }
    DYNWorldSolidResetList();

    XDrawOffset(0, 0);

    gWorldRender.insertalphacount = 0;
    gWorldRender.insertsolidcount = 0;
    pWorldRender->bInRenderer = false;
}

/*
================
WorldRenderSkipIntro

Whether a player skips the pictures of the track
================
*/
s32 WorldRenderSkipIntro(void)
{
    u32 ct;

    for (ct = 0; ct < gGameVar.raceInfo.numHumanPlayers; ct++) {
        if (InputPadIsButtonHeld(ct, PAD_CROSS) || InputPadIsButtonHeld(ct, PAD_START)) {
            return true;
        }
    }

    return false;
}

/*
================
CyclesApplyStartBoost

Gives a bike the boost that it has won at the start
================
*/
void CyclesApplyStartBoost(u32 i)
{
    sCycle *pCycle = CycleGetCycle(i);

    if (pCycle->startBonusBoost > 0 && pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        pCycle->physics.powerBooster = pCycle->startBonusBoost;
        dprintf("bike %d setting to %f", i, pCycle->physics.powerBooster);

        if (pCycle->physics.powerBooster > 3.0f) {
            SoundBikeComputerSay(15, true, false);
        } else if (pCycle->physics.powerBooster > 2.0f) {
            SoundBikeComputerSay(14, true, false);
        } else if (pCycle->physics.powerBooster > 1.0f) {
            SoundBikeComputerSay(13, true, false);
        } else {
            SoundBikeComputerSay(12, true, false);
        }
    }

    if (pCycle->startBonusBoost != -100) {
        DebugPrintf(0x40000, "bike %d boost bonus %f\n", i + 1, pCycle->physics.powerBooster);
    }
    pCycle->startBonusBoost = -100;
}

/*
================
CountDownResetValues

Prepares the countdown
================
*/
void CountDownResetValues(void)
{
    u32 n;
    u32 i;

    gbStartHack = 0;
    gPreviousATXframe = 0;
    gCurrentATXframe = 0;
    gStartC0 = 0;
    gStartC1 = 1;
    gCountdownState = 0;
    gCountDownPosition = 0.0f;

    for (n = 0; n < 4; n++) {
        gCountDownRand[n] = (RandomGetND2() & 255) / 1500.0f;
        for (i = 0; i < 2; i++) {
            gCountDownState[n][i] = true;
        }
    }
}

/*
================
CountDownUpdate

Goes on with the countdown: its sounds, and the boost for those who follow it with the thrust
================
*/
void CountDownUpdate(sGameClass *pGameVar)
{
    s32 time;
    s32 frame;
    s32 rframe;

    gOldCountTime = gCountTime;
    gCountTime = pGameVar->gameTimeMS;
    gTimeSlice = gCountTime - gOldCountTime;

    if (pGameVar->gameState == GAME_STATE_RACEFLYBY || pGameVar->gameState == GAME_STATE_ATTRACTMODE || pGameVar->bRacePaused) {
        return;
    }

    time = pGameVar->endCountDown - gCountTime;

    if (time > 3000) {
        frame = 0;
    } else if (time < -1800) {
        frame = 60;
    } else {
        frame = (3148 - time) / 75;
    }
    if (frame < 0) {
        frame = 0;
    }
    if (frame > 60) {
        frame = 60;
    }

    if (frame >= 4 && gCountdownState < 1) {
        gCountdownState = 1;
        SndOneShotPlay(21, 9);
    } else if (frame >= 16 && gCountdownState < 2) {
        gCountdownState = 2;
        SndOneShotPlay(21, 10);
    } else if (frame >= 28 && gCountdownState < 3) {
        gCountdownState = 3;
        SndOneShotPlay(21, 11);
    } else if (frame >= 40 && gCountdownState < 4) {
        gCountdownState = 4;
        SndOneShotPlay(21, 12);
    }

    gCountDownPosition = 1.0f - (time + 6600) / 12600.0f;
    if (gCountDownPosition > 1.0f) {
        gCountDownPosition = 1.0f;
    }
    if (gCountDownPosition < 0.0f) {
        gCountDownPosition = 0.0f;
    }

    rframe = countDownFrames[frame];

    {
        sCycle *pCycle;
        u32 i;

        for (i = 0; i < CycleGetNumCycles(); i++) {
            pCycle = CycleGetCycle(i);

            if (pCycle->startBonusFlash > 0.0f) {
                pCycle->startBonusFlash -= 0.03f;
                if (pCycle->startBonusFlash < 0.0f) {
                    pCycle->startBonusFlash = 0.0f;
                }
            }

            if (frame == 58) {
                CyclesApplyStartBoost(i);
            }

            if (pGameVar->gameState == GAME_STATE_COUNTDOWN) {
                if (pCycle->startBonusBoost == -100) {
                    pCycle->startBonusBoost = 4;
                }

                // the thrust has to come with each of the four sounds (rframe 1, 4, 7 and 10), and to go in between.
                // Each mistake takes 1 from the boost
                if (frame < 4) {
                    if (pCycle->input.thrust > 8 && pCycle->sgBoost[0]) {
                        pCycle->sgBoost[0] = false;
                        pCycle->startBonusBoost--;
                    }
                } else if (rframe == 1) {
                    if (pCycle->input.thrust > 64 && pCycle->sgBoost[1]) {
                        pCycle->sgBoost[1] = false;
                    }
                    if (!pCycle->sgBoost[1] && pCycle->sgBoost[0]) {
                        pCycle->startBonusFlash = 1.0f;
                    }
                } else if (rframe == 2 || rframe == 3) {
                    if (pCycle->sgBoost[1]) {
                        pCycle->sgBoost[1] = false;
                        pCycle->startBonusBoost--;
                    }
                    if (pCycle->input.thrust > 8 && pCycle->sgBoost[2]) {
                        pCycle->sgBoost[2] = false;
                        pCycle->startBonusBoost--;
                    }
                } else if (rframe == 4) {
                    if (pCycle->input.thrust > 64 && pCycle->sgBoost[3]) {
                        pCycle->sgBoost[3] = false;
                    }
                    if (!pCycle->sgBoost[3] && pCycle->sgBoost[2]) {
                        pCycle->startBonusFlash = 1.0f;
                    }
                } else if (rframe == 5 || rframe == 6) {
                    if (pCycle->sgBoost[3]) {
                        pCycle->sgBoost[3] = false;
                        pCycle->startBonusBoost--;
                    }
                    if (pCycle->input.thrust > 8 && pCycle->sgBoost[4]) {
                        pCycle->sgBoost[4] = false;
                        pCycle->startBonusBoost--;
                    }
                } else if (rframe == 7) {
                    if (pCycle->input.thrust > 64 && pCycle->sgBoost[5]) {
                        pCycle->sgBoost[5] = false;
                    }
                    if (!pCycle->sgBoost[5] && pCycle->sgBoost[4]) {
                        pCycle->startBonusFlash = 1.0f;
                    }
                } else if (rframe == 8 || rframe == 9) {
                    if (pCycle->sgBoost[5]) {
                        pCycle->sgBoost[5] = false;
                        pCycle->startBonusBoost--;
                    }
                    if (pCycle->input.thrust > 8 && pCycle->sgBoost[6]) {
                        pCycle->sgBoost[6] = false;
                        pCycle->startBonusBoost--;
                    }
                } else if (frame >= 40) {
                    if (pCycle->input.thrust > 64 && pCycle->sgBoost[7]) {
                        pCycle->sgBoost[7] = false;
                    }
                    if (!pCycle->sgBoost[7] && pCycle->sgBoost[6]) {
                        pCycle->startBonusFlash = 1.0f;
                    }
                } else if (frame >= 49 && pCycle->sgBoost[7]) {
                    // BUG: never reached, since frame is over 40 as well
                    pCycle->sgBoost[7] = false;
                    pCycle->startBonusBoost--;
                }
            }
        }
    }

    if (pStartRobot) {
        X_ATXSetToFrame(4, countDownFrames[frame]);
    }
}

/*
================
RenderXSprite

Draws a texture on the screen, centred on cx and cy, turned by spin and scaled
================
*/
void RenderXSprite(sXTexture *pTexture, f32 cx, f32 cy, u8 r, u8 g, u8 b, u8 a, s32 spin, f32 scalex, f32 scaley, bool flipx, bool flipy)
{
    sXSprite spr;
    f32 tw;
    f32 th;
    f32 tws;
    f32 twscd;
    f32 twssd;
    f32 thscd;
    f32 thssd;
    f32 twl;
    f32 thl;
    f32 ht;
    f32 wd;
    f32 cd;
    f32 sd;
    s32 angle;

    angle = spin & 1023;

    XSetTexture(0, pTexture);

    memset(&spr, 0, sizeof(spr));
    spr.r = r;
    spr.g = g;
    spr.b = b;
    spr.a = a;

    if (pTexture) {
        tw = XTextureGetWidth(pTexture);
        th = XTextureGetHeight(pTexture);
    } else {
        tw = th = 64.0f;
        // BUG: meant for a coloured square, but the sprite has its colour already
        r = RandomGetND2();
        g = RandomGetND2();
        b = RandomGetND2();
    }

    sd = gPSysClass.rotateTable[angle].x;
    cd = gPSysClass.rotateTable[angle].y;

    // BUG: the height is not used, so only square textures come out right
    tws = tw * 0.5f;

    twscd = tws * cd * scalex;
    twssd = tws * sd * scaley;
    thscd = tws * cd * scaley;
    thssd = tws * sd * scalex;

    wd = -twscd - thssd;
    ht = thscd - twssd;
    spr.pos[0].x = floorf(cx) + wd;
    spr.pos[0].y = floorf(cy) + ht;
    spr.pos[0].z = 1.0f;
    wd = twscd - thssd;
    ht = thscd + twssd;
    spr.pos[1].x = floorf(cx) + wd;
    spr.pos[1].y = floorf(cy) + ht;
    spr.pos[1].z = 1.0f;
    wd = twscd + thssd;
    ht = -thscd + twssd;
    spr.pos[2].x = floorf(cx) + wd;
    spr.pos[2].y = floorf(cy) + ht;
    spr.pos[2].z = 1.0f;
    wd = -twscd + thssd;
    ht = -thscd - twssd;
    spr.pos[3].x = floorf(cx) + wd;
    spr.pos[3].y = floorf(cy) + ht;
    spr.pos[3].z = 1.0f;

    twl = 0.0f;
    thl = 0.0f;
    if (flipx) {
        f32 temp = twl;
        twl = tw;
        tw = temp;
    }
    if (flipy) {
        f32 temp = thl;
        thl = th;
        th = temp;
    }

    spr.texture[0].x = twl;
    spr.texture[0].y = thl;
    spr.texture[1].x = tw;
    spr.texture[1].y = thl;
    spr.texture[2].x = tw;
    spr.texture[2].y = th;
    spr.texture[3].x = twl;
    spr.texture[3].y = th;

    XDisable(X_DEPTH_TEST);
    XDepthMask(true);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XBlendFunc(1, X_BLEND_NONE);
    XBlendFunc(2, X_BLEND_NONE);
    XBlendFunc(3, X_BLEND_NONE);
    XEnable(X_BLEND);
    XEnable(X_ALPHA_TEST);
    XEnable(X_CLIPPING);
    XDisable(X_LIGHTING);
    XCullFace(X_CULL_DONTCARE);
    XAlphaFunc(X_COMP_GREATER, 0);

    XSprite(&spr);
}

u32 logoSpinner = 0;

/*
================
CountDownRender

Draws the robots that show the countdown, and the logos before the race and in a demo
================
*/
void CountDownRender(sGameClass *pGameVar, u32 view)
{
    sMat44 mat44;
    sMat33 mat33;
    sMat33 rot;
    sMat33 zrot;
    sVec3 vec;
    sVec3 out;
    sVec3 velout;
    s32 cam;
    f32 len;
    u32 n;

    if (pStartRobot) {
        if (pGameVar->gameState == GAME_STATE_ATTRACTMODE) {
            char string[5] = "Demo";
            u32 col = 0x0080C0C0;

            RenderXSprite(pStartRobot->xgraLogo, XGetInteger(X_INTEGER_WIDTH) - 120, 100.0f, 255, 255, 255, 255, 0, 1.0f, 1.0f, false, false);

            FontSetDefaults();
            FontSetResidentFont(1);
            FontSetWidthScale(XGetInteger(X_INTEGER_WIDTH) / 640.0f);
            FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
            FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
            FontSetColour(((gGameVar.gameTimeMS >> 2) << 24) | col);
            FontPrintf(140.0f, 440.0f, true, string);
        }

        if (pGameVar->gameState == GAME_STATE_RACEFLYBY) {
            logoSpinner -= 2;

            RenderXSprite(pStartRobot->xgLogo, XGetInteger(X_INTEGER_WIDTH) - 100, 100.0f, 255, 255, 255, 255, logoSpinner, 1.0f, 1.0f, false, false);
            RenderXSprite(pStartRobot->xgLogo2, XGetInteger(X_INTEGER_WIDTH) - 100, 100.0f, 255, 255, 255, 255, 0, 2.0f, 2.0f, false, false);
            RenderXSprite(pStartRobot->sinnLogo, XGetInteger(X_INTEGER_WIDTH) - 100, XGetInteger(X_INTEGER_HEIGHT) - 80, 255, 255, 255, 255,
                    0, 1.0f, 1.0f, false, false);

            IntroTextUpdate();
        }

        if (pGameVar->gameState != GAME_STATE_RACEFLYBY && pGameVar->gameState != GAME_STATE_ATTRACTMODE && !pGameVar->bRacePaused) {
            XEnable(X_DEPTH_TEST);
            XDepthMask(true);
            XBlendFunc(0, X_BLEND_NONE);
            XBlendFunc(1, X_BLEND_NONE);
            XBlendFunc(2, X_BLEND_NONE);
            XBlendFunc(3, X_BLEND_NONE);
            XDisable(X_BLEND);
            XEnable(X_ALPHA_TEST);
            XEnable(X_CLIPPING);
            XDisable(X_LIGHTING);
            XCullFace(X_CULL_DONTCARE);
            XAlphaFunc(X_COMP_ALWAYS, 0);
            XDisable(X_FOG);

            // the robots that fly over the grid and show the lights
            for (n = 0; n < 3; n++) {
                if (gCountDownState[n][view]) {
                    f32 roll;

                    cam = countDownGrid[n];

                    XMatrixMode(X_MODEL);
                    XLoadIdentity();

                    Mat44_SetIdentity(&mat44);
                    XAIGetGridMat(cam, &mat33);
                    vec = *XAIGetGridPos(cam);

                    len = gCountDownPosition + gCountDownRand[n];
                    if (len > 1.0f) {
                        len = 1.0f;
                    }
                    if (len < 0.0f) {
                        len = 0.0f;
                    }
                    SplineGetPosVel(pStartRobot->spline1, &out, &velout, len);
                    roll = 0.0f;

                    if (n & 1) {
                        out.x = -out.x;
                    }
                    if (gGameVar.raceInfo.numHumanPlayers > 1) {
                        out.y += 4.0f;
                    } else {
                        out.y += 6.0f;
                    }

                    Vec3_MulMat(&out, &out, &mat33);
                    Vec3_AddEq(&vec, &out);

                    // it is done when it is 300 metres away
                    Vec3_Sub(&out, &vec, XG4CameraGetPos(view));
                    if (Vec3_LenSquared(&out) > 90000.0f && Vec3_LenSquared(XG4CameraGetPos(view)) != 0.0f) {
                        gCountDownState[n][view] = false;
                    }

                    Mat33_SetRotYFloat(&rot, DEG2RAD(90.0f));
                    Mat33_SetRotZFloat(&zrot, -roll);
                    Mat33_Mul(&mat33, &rot, &mat33);
                    Mat33_Mul(&mat33, &zrot, &mat33);
                    Mat44_SetFromMat33(&mat44, &mat33);
                    mat44.Wx = vec.x;
                    mat44.Wy = vec.y;
                    mat44.Wz = vec.z;

                    XMultMatrix44(&mat44);
                    XRenderObject(pStartRobot->model);
                    XRenderObject(pStartRobot->amodel);
                }
            }
        }

        if (gWorldRender.bFog == true) {
            XEnable(X_FOG);
        } else {
            XDisable(X_FOG);
        }
    }
}

/*
================
RaceOverStatsOn

Prints the result of a player who has finished: the best lap, or the place and the kills
================
*/
void RaceOverStatsOn(u32 i, sVec2 *topleft, sVec2 *widthheight)
{
    f32 x;
    f32 y;
    sCycle *pCycle;
    u8 text[256];
    u32 time;

    pCycle = CycleGetCycle(i);

    FontSetDefaults();
    XDrawOffset(0, 0);
    XDisable(X_FOG);
    FontSetScissor(false);
    FontSetResidentFont(1);
    FontSetNonProportional(false);
    FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_TOP);
    FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));

    x = topleft->x + widthheight->x * 0.5f;
    y = topleft->y + widthheight->y * 0.5f;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        // time trial: the best lap
        time = gAIVar.raceAIBikeDetails[pCycle->cycleNo].lapBestTime;
        RenderXSprite(pStartRobot->positionLogo, x, y - 10.0f, 255, 255, 255, 255, 0, 1.0f, 1.0f, false, false);
        FormatText(x, y - 20.0f, StringTableGetString(2101), 0.3f);
        FormatTime(time, text);
        FormatText(x + FormatText(x, y, text, 0.4f) * 0.5f + 3.0f, y + 3.0f, StringTableGetString(2102), 0.2f);
    } else if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER && gScriptVar.pGameVarStruct->GameSubMode == 3) {
        RenderXSprite(pStartRobot->positionLogo, x, y, 255, 255, 255, 255, 0, 1.0f, 1.0f, false, false);
        FormatText(x, y - 13.0f, StringTableGetString(pCycle->pAIBike->racePos + 2106), 0.8f);
        FormatKills(pCycle->status.kills, text);
        FormatText(x, y + 13.0f, text, 0.4f);
    } else {
        RenderXSprite(pStartRobot->positionLogo, x, y, 255, 255, 255, 255, 0, 1.0f, 1.0f, false, false);
        FormatText(x, y, StringTableGetString(pCycle->pAIBike->racePos + 2106), 1.0f);
    }
}

/*
================
SortAlphas

Compares two objects for qsort: the farthest comes first
================
*/
s32 SortAlphas(void *pA, void *pB)
{
    f32 val;

    val = ((sQSortSortEntry *) pB)->distance - ((sQSortSortEntry *) pA)->distance;

    if (val < 0.0f) {
        return -1;
    }
    if (val > 0.0f) {
        return 1;
    }
    return 0;
}

/*
================
QSORTCalcDistances

Works out how far the objects with alpha are from the camera
================
*/
void QSORTCalcDistances(void)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    u32 i;
    s32 j;

    j = pWorldRender->cameraNum;

    for (i = 0; i < pWorldRender->QSortNumEntries[j]; i++) {
        pWorldRender->QSortSortBuffer[j][i].distance = Vec3_Distance(pWorldRender->pCameraPos, pWorldRender->QSortSortBuffer[j][i].pPos);
    }
}

s32 plopCount = 0;
s32 showAABB = 0;
s32 chosenAABB = 0;
s32 incAABB = 0;
s32 showAllABB = 0;
s32 depthAABB = 0;
s32 depthLimit = 5;
char colourDepth[18] = {
    0, 0, 127,
    0, 80, 80,
    0, 127, 0,
    80, 80, 0,
    127, 0, 0,
    80, 0, 80,
};

/*
================
WorldRenderView

Draws the world for one camera
================
*/
void WorldRenderView(sWorldRenderWorld *pWorld, sMat33 *pMat, sVec3 *pPos, f32 fov, f32 aspect, sVec2 *pTopLeft, sVec2 *pWidthHeight,
        s32 camera_num, s32 xd, s32 yd)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    sMat33 transpMat;
    s32 c;

    XEnable(X_DEPTH_TEST);
    XDepthMask(true);
    XBlendFunc(0, X_BLEND_NONE);
    XBlendFunc(1, X_BLEND_NONE);
    XBlendFunc(2, X_BLEND_NONE);
    XBlendFunc(3, X_BLEND_NONE);
    XDisable(X_BLEND);
    XEnable(X_ALPHA_TEST);
    XEnable(X_CLIPPING);
    XDisable(X_LIGHTING);
    XCullFace(X_CULL_DONTCARE);
    XAlphaFunc(X_COMP_ALWAYS, 0);
    XDrawOffset(xd, yd);
    XScissor(pTopLeft->x, pTopLeft->y, pWidthHeight->x, pWidthHeight->y);
    XProjection(fov, aspect, pWorldRender->znear, pWorldRender->zfar);

    pWorldRender->currentFOV = fov;
    pWorldRender->currentAspect = aspect;

    Mat33_Copy(&transpMat, pMat);
    Mat33_Transpose(&transpMat);

    XMatrixMode(X_VIEW);
    XLoadMatrix33(pMat);
    XTranslate(-pPos->x, -pPos->y, -pPos->z);

    if (gGameVar.gameState == GAME_STATE_RACEFLYBY && pWorldRender->introCam.pIntroCam) {
        pWorldRender->SelectionSet = pWorldRender->introCam.pIntroCam->selSet;
        XG4CameraSetSelSet(camera_num, pWorldRender->SelectionSet);
    } else if (gXG4CameraVar.XG4Camera[camera_num].cameraMode == XG4CAMERA_MODE_REPLAY
            && gXG4CameraVar.XG4Camera[camera_num].pReplayCurr->selset) {
        pWorldRender->SelectionSet = gXG4CameraVar.XG4Camera[camera_num].pReplayCurr->selset;
        XG4CameraSetSelSet(camera_num, pWorldRender->SelectionSet);
    } else {
        pWorldRender->SelectionSet = XG4CameraGetSelSet(camera_num);
    }
    pWorldRender->pCameraPos = pPos;

    WorldCullVisibilitySetupAABBClippingPlanes(&transpMat, pPos);
    c = 0;

    ginvisnodes = 0;
    gvisnodes = 0;
    gparvisnodes = 0;
    gendnodeshit = 0;

    XDepthOffset(0.0f);
    XMatrixMode(X_MODEL);
    XLoadIdentity();

    plopCount = 0;
    if (incAABB) {
        chosenAABB++;
        incAABB--;
    }
    countAABB = 0;
    countVisCheck = 0;
    depthAABB = 0;

    while (pWorld->ppNode[c]) {
        RenderAABBHierachy(pWorld->ppNode[c], true);
        c++;
    }
    framePlop = plopCount;

    if (!pWorldRender->bSkipRender) {
        if (!pWorldRender->bSkipSolid) {
            pWorldRender->numDYNsoliddrawn += DYNWorldRenderList();
        }

        WorldAnimLevelRender(pWorld);

        if (!pWorldRender->bSkipAlpha) {
            QSORTCalcDistances();
            qsort(pWorldRender->QSortSortBuffer[pWorldRender->cameraNum], pWorldRender->QSortNumEntries[pWorldRender->cameraNum],
                    sizeof(sQSortSortEntry), SortAlphas);
            pWorldRender->numalphadrawn += QSORTWorldRenderList(xd, yd);
        }
    }
}

/*
================
UpdateFPS

Counts the frames in a second
================
*/
void UpdateFPS(void)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    static u64 actualfps = 0;
    static u64 fps = 0;
    static bool bfirst = false;

    if (bfirst == false) {
        bfirst = true;
        pWorldRender->starttime = GetTimeMS();
    }

    if (GetTimeMS() - pWorldRender->starttime >= 1000) {
        pWorldRender->fps = fps;
        fps = 0;
        pWorldRender->starttime = GetTimeMS();
    } else {
        fps++;
    }

    if (pWorldRender->fps > pWorldRender->highestframerate) {
        pWorldRender->highestframerate = pWorldRender->fps;
    }
}

/*
================
RenderSolidXMDObject

Draws a solid object of the scenery
================
*/
void RenderSolidXMDObject(sWorldRenderObject *pObj)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;

    if (pObj->flags & 0x400) {
        XEnable(X_CLIPPING);
    } else {
        XDisable(X_CLIPPING);
    }
    pObj->flags &= ~0x400;

    XEnable(X_ALPHA_TEST);
    XAlphaFunc(X_COMP_GEQUAL, 2);
    XDisable(X_LIGHTING);

    if ((pObj->flags & 1) && gWorldRender.bFog == true) {
        XEnable(X_FOG);
    } else {
        XDisable(X_FOG);
    }

    XSetTexPasses(pWorldRender->SceneryTexPassNumber);
    XDepthOffset(0.0f);
    XRenderObject(pObj->pLODObject->pLODData[0].pObject);
    XSetTexPasses(4);
}

/*
================
RenderAlphaXMDObject

Draws an object of the scenery that has alpha
================
*/
void RenderAlphaXMDObject(sWorldRenderObject *pObj)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;

    if (pObj->flags & 0x400) {
        XEnable(X_CLIPPING);
    } else {
        XDisable(X_CLIPPING);
    }
    pObj->flags &= ~0x400;

    XDisable(X_LIGHTING);
    XDepthOffset(0.0f);

    if ((pObj->flags & 1) && gWorldRender.bFog == true) {
        XEnable(X_FOG);
    } else {
        XDisable(X_FOG);
    }

    XMatrixMode(X_MODEL);
    XLoadIdentity();
    XAlphaFunc(X_COMP_GREATER, 2);
    XDepthMask(true);
    XEnable(X_DEPTH_TEST);

    XSetTexPasses(pWorldRender->SceneryTexPassNumber);
    XRenderObject(pObj->pLODObject->pLODData[0].pObject);
    XSetTexPasses(4);
}

/*
================
RenderSolidXMDTrack

Draws a solid piece of the track in the level of detail for its distance
================
*/
void RenderSolidXMDTrack(sWorldRenderObject *pObj)
{
    s32 i;
    sWorldRenderClass *pWorldRender = &gWorldRender;
    f32 distance;

    if (pObj->flags & 0x400) {
        XEnable(X_CLIPPING);
    } else {
        XDisable(X_CLIPPING);
    }
    pObj->flags &= ~0x400;

    distance = Vec3_Distance(gWorldRender.pCameraPos, (sVec3 *) &pObj->matrix.Wx);

    if (pObj->pLODObject->pLODData[0].distance == 0.0f) {
        i = 0;
    } else if (distance < pObj->pLODObject->pLODData[0].distance) {
        i = 0;
    } else if (distance < pObj->pLODObject->pLODData[1].distance) {
        i = 1;
    } else {
        return;
    }

    XEnable(X_ALPHA_TEST);
    XAlphaFunc(X_COMP_GEQUAL, 2);
    XDisable(X_LIGHTING);

    if ((pObj->flags & 1) && gWorldRender.bFog == true) {
        XEnable(X_FOG);
    } else {
        XDisable(X_FOG);
    }

    if (i > (s32) (pObj->pLODObject->NumLODLevels - 1)) {
        i = pObj->pLODObject->NumLODLevels - 1;
    }

    XSetTexPasses(pWorldRender->TrackTexPassNumber);
    if (pObj->pLODObject->pLODData[i].pObject) {
        XRenderObject(pObj->pLODObject->pLODData[i].pObject);
    }
    XSetTexPasses(4);
}

/*
================
RenderAlphaXMDTrack

Draws a piece of the track that has alpha in the level of detail for its distance
================
*/
void RenderAlphaXMDTrack(sWorldRenderObject *pObj)
{
    u32 i;
    sWorldRenderClass *pWorldRender = &gWorldRender;
    f32 distance;

    if (pObj->flags & 0x400) {
        XEnable(X_CLIPPING);
    } else {
        XDisable(X_CLIPPING);
    }
    pObj->flags &= ~0x400;

    XDisable(X_LIGHTING);
    XDepthOffset(0.0f);

    distance = Vec3_Distance(gWorldRender.pCameraPos, (sVec3 *) &pObj->matrix.Wx);

    if (pObj->pLODObject->pLODData[0].distance == 0.0f) {
        i = 0;
    } else if (distance < pObj->pLODObject->pLODData[0].distance) {
        i = 0;
    } else if (distance < pObj->pLODObject->pLODData[1].distance) {
        i = 1;
    } else {
        return;
    }

    if ((pObj->flags & 1) && gWorldRender.bFog == true) {
        XEnable(X_FOG);
    } else {
        XDisable(X_FOG);
    }

    XMatrixMode(X_MODEL);
    XLoadIdentity();
    XAlphaFunc(X_COMP_GREATER, 2);
    XDepthMask(true);
    XEnable(X_DEPTH_TEST);

    if (i > pObj->pLODObject->NumLODLevels - 1) {
        i = pObj->pLODObject->NumLODLevels - 1;
    }

    XSetTexPasses(pWorldRender->TrackTexPassNumber);
    if (pObj->pLODObject->pLODData[i].pObject) {
        XRenderObject(pObj->pLODObject->pLODData[i].pObject);
    }
    XSetTexPasses(4);
}

/*
================
WorldRenderInsertNonSortObject

Has pFunc draw a solid object in this frame
================
*/
void WorldRenderInsertNonSortObject(void *pObj, void *pFunc)
{
    DYNWorldAddSolidEntry(pObj, pFunc);
}

/*
================
WorldRenderInsertSortObject

Has pFunc draw an object with alpha in this frame, in the order of the distance
================
*/
void WorldRenderInsertSortObject(void *pObj, void *pFunc, sVec3 *pPos)
{
    DYNWorldAddAlphaEntry(pObj, pFunc, pPos);
}

/*
================
RenderAABBHierachy

Draws a node of the world with all below it, if the camera can see its box. Below a box that is wholly in the picture nothing needs
to be tested
================
*/
void RenderAABBHierachy(sWorldRenderObject *pNode, u32 bVisCheck)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    s32 c;
    s32 val;
    static s32 visresult;

    countAABB++;
    plopCount++;

    if (bVisCheck) {
        countVisCheck++;
        visresult = WorldCullVisibilityAABB(&pNode->aabbMin, &pNode->aabbMax);

        if (pWorldRender->minimumSize > 0.0f) {
            sVec3 size;

            Vec3_Sub(&size, &pNode->aabbMax, &pNode->aabbMin);
            if (size.x < pWorldRender->minimumSize && size.y < pWorldRender->minimumSize && size.z < pWorldRender->minimumSize) {
                visresult = ALL_OUT;
            }
        }

        if (visresult == INTERSECTION) {
            pNode->flags |= 0x400;
        } else if (visresult == ALL_IN) {
            if (showAABB == 0) {
                bVisCheck = false;
            }
        } else if (showAABB == 0) {
            return;
        }
    }

    if (gWorldRender.bSkipSelSets) {
        val = 1;
    } else {
        val = (pNode->selectionSet & gWorldRender.SelectionSet) || !gWorldRender.SelectionSet;
    }
    if (visresult == ALL_OUT) {
        val = 0;
    }

    if (val && pNode->pLODObject) {
        if (pNode->flags & 4) {
            if (!pWorldRender->bSkipAlpha) {
                if (pNode->flags & 2) {
                    STATICWorldAddAlphaEntry(pNode, RenderAlphaXMDTrack, (sVec3 *) &pNode->matrix.Wx);
                } else {
                    STATICWorldAddAlphaEntry(pNode, RenderAlphaXMDObject, (sVec3 *) &pNode->matrix.Wx);
                }
            }
        } else {
            if (!pWorldRender->bSkipSolid) {
                if (pNode->flags & 2) {
                    RenderSolidXMDTrack(pNode);
                } else {
                    RenderSolidXMDObject(pNode);
                }
            }
        }
    }

    c = 0;
    depthAABB++;
    while (pNode->pChild[c]) {
        RenderAABBHierachy(pNode->pChild[c], bVisCheck);
        c++;
    }
    depthAABB--;
    gendnodeshit++;
}

/*
================
WorldRenderGetActiveCameraPos

Where the camera is that is being drawn
================
*/
sVec3 *WorldRenderGetActiveCameraPos(void)
{
    return gWorldRender.pCameraPos;
}

/*
================
WorldRenderGetActiveCamera

The number of the camera that is being drawn
================
*/
s32 WorldRenderGetActiveCamera(void)
{
    return gWorldRender.cameraNum;
}

/*
================
WorldRenderGetActiveFOV

The field of view of the camera that is being drawn
================
*/
f32 WorldRenderGetActiveFOV(void)
{
    return gWorldRender.currentFOV;
}

/*
================
WorldRenderGetActiveAspect

The aspect ratio of the camera that is being drawn
================
*/
f32 WorldRenderGetActiveAspect(void)
{
    return gWorldRender.currentAspect;
}

/*
================
WorldRenderSetAmbientLight

Sets the level's ambient light
================
*/
void WorldRenderSetAmbientLight(void)
{
    XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 0.0f, 0.0f, gWorldRender.ambientR, gWorldRender.ambientG, gWorldRender.ambientB);
}
