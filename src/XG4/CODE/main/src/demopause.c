// demopause.c -- the pause menu of the demo

#include "common.h"
#include "input/inc/Input.h"
#include "maths/inc/vecmat.h"
#include "Utility.h"
#include "xai.h"
#include "maths/inc/plane.h"
#include "xg4camera.h"

char *gDemoPauseStrings[3] = { "Resume\n\n\n", "\nRestart\n\n", "\n\nEnd Session\n" };
sDemoPauseClass gDemoPauseVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
DemoPauseInit

Prepares the menu
================
*/
void DemoPauseInit(void)
{
    sDemoPauseClass *pG = &gDemoPauseVar;

    pG->bInitialised = true;
    pG->bMenuActive = false;

    pG->spr.r = 128;
    pG->spr.g = 128;
    pG->spr.b = 200;
    pG->spr.a = 150;
}

/*
================
DemoPauseTerm

Ends it
================
*/
void DemoPauseTerm(void)
{
    sDemoPauseClass *pG = &gDemoPauseVar;

    pG->bInitialised = false;
    pG->bMenuActive = false;
}

/*
================
DemoPauseFadeToBlack

Makes the picture dark in 45 frames
================
*/
void DemoPauseFadeToBlack(void)
{
    sDemoPauseClass *pG = &gDemoPauseVar;
    s32 i;

    gFeckLibRenderVar.objectColour = 0xFFFFFFFF;
    pG->spr.pos[0].x = 0.0f;
    pG->spr.pos[0].y = 0.0f;
    pG->spr.pos[1].x = 640.0f;
    pG->spr.pos[1].y = 0.0f;
    pG->spr.pos[2].x = 0.0f;
    pG->spr.pos[2].y = 512.0f;
    pG->spr.pos[3].x = 640.0f;
    pG->spr.pos[3].y = 512.0f;
    for (i = 0; i < 45; i++) {
        XEnable(X_BLEND);
        XDisable(X_SPRITE_TRANSFORM);
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XSetTexture(0, NULL);
        pG->spr.texture[0].x = pG->spr.texture[0].y = pG->spr.texture[1].x = pG->spr.texture[1].y = pG->spr.texture[2].x =
                pG->spr.texture[2].y = pG->spr.texture[3].x = pG->spr.texture[3].y = 0.0f;

        pG->spr.a = i * 2;
        pG->spr.r = 0;
        pG->spr.g = 0;
        pG->spr.b = 0;

        Vec3_Set(&pG->spr.pos[0], 0.0f, 0.0f, 1.0f);
        Vec3_Set(&pG->spr.pos[1], 640.0f, 0.0f, 1.0f);
        Vec3_Set(&pG->spr.pos[2], 640.0f, 512.0f, 1.0f);
        Vec3_Set(&pG->spr.pos[3], 0.0f, 512.0f, 1.0f);
        XSprite(&pG->spr);
        SoundUpdate(true);
        XSwapBuffers();
    }
}

/*
================
DemoPauseUpdate

Opens and closes the menu, and handles its buttons. Resume and Restart do the same
================
*/
void DemoPauseUpdate(void)
{
    sDemoPauseClass *pG = &gDemoPauseVar;

    if (gGameVar.gameState == GAME_STATE_RACE) {
        if (!pG->bMenuActive) {
            if (InputPadIsButtonHit(0, PAD_START)) {
                SndPauseAll();
                SndOneShotPlay(1, 6);

                pG->option = DEMO_PAUSE_RESUME;
                pG->bMenuActive = true;
                gGameVar.bRacePaused = true;
            }
        } else if (InputPadIsButtonHit(0, PAD_START) || InputPadIsButtonHit(0, PAD_CROSS)) {
            SndUnpauseAll();
            SndOneShotPlay(1, 6);
            gGameVar.bRacePaused = false;
            pG->bMenuActive = false;

            switch (pG->option) {
            case DEMO_PAUSE_RESTART:
                break;

            case DEMO_PAUSE_END_SESSION:
                RaceLogicEndRacing(false);
                break;
            }
        } else if (InputPadIsButtonHit(0, PAD_DPAD_UP) || InputPadIsButtonHit(0, PAD_STICK1_UP)) {
            pG->option = ((s32) pG->option + DEMO_PAUSE_NUM_OPTIONS - 1) % DEMO_PAUSE_NUM_OPTIONS;
            SndOneShotPlay(1, 5);
        } else if (InputPadIsButtonHit(0, PAD_DPAD_DOWN) || InputPadIsButtonHit(0, PAD_STICK1_DOWN)) {
            pG->option = ((s32) pG->option + 1) % DEMO_PAUSE_NUM_OPTIONS;
            SndOneShotPlay(1, 5);
        }
    }
}

/*
================
DemoPauseRender

Draws the menu
================
*/
void DemoPauseRender(void)
{
    static u32 dprBackColour = 0xA0006030;
    static u32 dprPausedColour = 0xFFC0C04F;
    static u32 dprHighlightColour = 0xE0F0F04F;
    static u32 dprNormalColour = 0x50206020;
    sDemoPauseClass *pG = &gDemoPauseVar;
    s32 i;

    if (gGameVar.gameState == GAME_STATE_RACE) {
        if (pG->bMenuActive) {
            float tw = 512.0f;

            Vec3_Set(&pG->spr.pos[0], 0.0f, 0.0f, 1.0f);
            Vec3_Set(&pG->spr.pos[1], 640.0f, 0.0f, 1.0f);
            Vec3_Set(&pG->spr.pos[2], 640.0f, 512.0f, 1.0f);
            Vec3_Set(&pG->spr.pos[3], 0.0f, 512.0f, 1.0f);

            pG->spr.texture[0].x = 0.0f;
            pG->spr.texture[0].y = 512.0f / tw;
            pG->spr.texture[1].x = 450.0f / tw;
            pG->spr.texture[1].y = 400.0f / tw;
            pG->spr.texture[2].x = 400.0f / tw;
            pG->spr.texture[2].y = 200.0f / tw;
            pG->spr.texture[3].x = 50.0f / tw;
            pG->spr.texture[3].y = 300.0f / tw;

            XSetTexture(1, NULL);
            XSetTexture(2, NULL);
            XSetTexture(3, NULL);
            XSetTexture(0, gGameVar.pCoreRes->pDemoLoadingXTX);
            XEnable(X_BLEND);
            XBlendFunc(0, X_BLEND_ALPHACHANNEL);
            XDepthMask(false);
            XDisable(X_DEPTH_TEST);

            pG->spr.a = (dprBackColour & 0xFF000000) >> 24;
            pG->spr.r = (dprBackColour & 0x00FF0000) >> 16;
            pG->spr.g = (dprBackColour & 0x0000FF00) >> 8;
            pG->spr.b = dprBackColour & 0x000000FF;
            XSprite(&pG->spr);

            FontSetDefaults();
            FontSetResidentFont(1);

            FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
            FontSetZoom(1.1f);

            FontSetColour(0xA0000000);
            FontPrint(2.0f, 103.0f, true, "PAUSED");

            FontSetColour(dprPausedColour);
            FontPrint(0.0f, 100.0f, true, "PAUSED");

            FontSetZoom(1.0f);
            FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_CENTRE);
            for (i = 0; i < DEMO_PAUSE_NUM_OPTIONS; i++) {
                if (i == pG->option) {
                    FontSetColour(0x80000000);
                    FontPrint(1.0f, 2.0f, true, gDemoPauseStrings[i]);
                    FontSetColour(dprHighlightColour);
                    FontPrint(0.0f, 0.0f, true, gDemoPauseStrings[i]);
                } else {
                    FontSetColour(0x70FFFF4F);
                    FontPrint(0.0f, 1.0f, true, gDemoPauseStrings[i]);
                    FontSetColour(dprNormalColour);
                    FontPrint(-1.0f, -1.0f, true, gDemoPauseStrings[i]);
                }
            }
        }
    }
}
