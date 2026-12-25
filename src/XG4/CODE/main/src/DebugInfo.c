// DebugInfo.c -- the demo's loading screen

#include "common.h"
#include "xg4col/inc/XG4colPRIVATE.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xg4camera.h"
#include "utility.h"
#include "xai.h"
#include "maths/inc/mathtrig.h"

sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

char *gDebugInfoLoadingLocalised[6] =
        { "LOADING", "CHARGEMENT", "LADE", "CARGANDO", "CARICAMENTO", "ローディング" };

/*
================
DebugDemoLoadingScreen

Draws the loading picture. msg goes behind the word for loading, in the language of the game
================
*/
void DebugDemoLoadingScreen(char *msg)
{
    static u8 a = 0;
    sXSprite spr;
    float tw;
    char text[32];
    unsigned int lang;

    lang = ScriptGetGameVar(SCRIPT_GAMEVAR_LANGUAGE);
    if (lang > 5) {
        lang = 0;
    }

    if (msg && strlen(gDebugInfoLoadingLocalised[lang]) + strlen(msg) < sizeof(text)) {
        strcpy(text, gDebugInfoLoadingLocalised[lang]);
        strcat(text, msg);

        msg = text;
    } else {
        msg = NULL;
    }

    tw = 512.0f;

    XClearColor(0, 0, 0, 0);
    XClear(3);
    XDisable(X_BLEND);
    XDisable(X_DEPTH_TEST);

    XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH) + 1, XGetInteger(X_INTEGER_HEIGHT));

    memset(&spr, 0xFF, sizeof(spr));

    spr.pos[0].x = 0.0f;
    spr.pos[0].y = 0.0f;
    spr.pos[0].z = 0.0f;
    spr.texture[0].x = 0.0f;
    spr.texture[0].y = tw;

    spr.pos[1].x = XGetInteger(X_INTEGER_WIDTH);
    spr.pos[1].y = 0.0f;
    spr.pos[1].z = 0.0f;
    spr.texture[1].x = tw;
    spr.texture[1].y = tw;

    spr.pos[3].x = 0.0f;
    spr.pos[3].y = 512.0f;
    spr.pos[3].z = 0.0f;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 0.0f;

    spr.pos[2].x = XGetInteger(X_INTEGER_WIDTH);
    spr.pos[2].y = 512.0f;
    spr.pos[2].z = 0.0f;
    spr.texture[2].x = tw;
    spr.texture[2].y = 0.0f;

    spr.r = 255;
    spr.g = 255;
    spr.b = 255;
    spr.a = 255;

    XSetTexture(0, gGameVar.pCoreRes->pDemoLoadingXTX);
    XSprite(&spr);

    if (msg) {
        a += 4;
        if (a < 50) {
            a = 60;
        }

        FontSetDefaults();
        FontSetZoom(0.6f);
        FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_CENTRE);
        FontSetResidentFont(1);

        FontSetColour((a << 24) | 0x00FFFFFF);
        FontPrint(38.0f, 170.0f, true, msg);
    } else {
        a = 0;
    }
}
