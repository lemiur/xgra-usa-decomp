// hud.c -- the display during a race: speed, energy, positions, laps and times, items, sights and tasks

#include "common.h"
#include "maths/inc/maths.h"
#include "maths/inc/vecmat.h"
#include "cycle.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xg4camera.h"
#include "utility.h"
#include "xai.h"

f32 gSpriteTransform_SCALEX = 1.0f;
f32 gSpriteTransform_SCALEY = 1.0f;
u8 gHudFreeCamera = 0;
f32 gALPHA = 0.35f;
sVec4 gcol = { 0.0f, 1.0f, 1.0f, 1.0f };
u8 show_all_hud_componants = 0;
u32 urgh = 0;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sHudClass gHudVar;
sHudDamage hudDamage[4];
sVec3 HudXYZs[4];
s32 HudRGBAs[4];
sVec2 HudUVs[4];
u8 HudEdges[4];
f32 gPopFrac;

/*
================
GetBikeLapPosition

How far a bike has got in its lap, from 0 to 1. Before it crosses the start line for the first time the result is negative
================
*/
f32 GetBikeLapPosition(int bikeNumber)
{
    if (gAIVar.trackLength == 0.0f) {
        return 0.0f;
    }

    if (gAIVar.raceAIBikeDetails[bikeNumber].distanceLeft == 0.0f) {
        return 0.0f;
    }

    if (gAIVar.raceAIBikeDetails[bikeNumber].distanceLeft >= gGameVar.raceInfo.numLaps * gAIVar.trackLength) {
        // still in front of the start line
        return -gAIVar.raceAIBikeDetails[bikeNumber].lapDistanceLeft / gAIVar.trackLength;
    }

    return 1.0f - gAIVar.raceAIBikeDetails[bikeNumber].lapDistanceLeft / gAIVar.trackLength;
}

/*
================
HudGetCycleHorizontAngle

The angle in degrees by which a bike leans to the side
================
*/
f32 HudGetCycleHorizontAngle(sCycle *pCycle)
{
    sVec2 projectedY;
    f32 horizontAngle = 0.0f;

    if (pCycle->mat.Zy < 0.999203f) {
        projectedY.x = pCycle->mat.Xy;
        projectedY.y = pCycle->mat.Yy;
        Vec2_Normalise(&projectedY);

        if (projectedY.y > 1.0f) {
            return 0.0f;
        }

        if (projectedY.y < -1.0f) {
            return 180.0f;
        }

        if (projectedY.x > 0.0f) {
            horizontAngle = -RAD2DEG(acosf(projectedY.y));
        } else {
            horizontAngle = RAD2DEG(acosf(projectedY.y));
        }
    }

    return horizontAngle;
}

/*
================
HudGetItemPosition

The place of an item in the list of secondary items, or -1
================
*/
int HudGetItemPosition(s32 itemId)
{
    int ct;

    for (ct = 0; ct < gItemsVar.pItems->pSecondary->num; ct++) {
        if (itemId == gItemsVar.secondaryList[ct]) {
            return ct;
        }
    }

    return -1;
}

f32 gHUD_SCALE_X = 2.0f;
f32 gHUD_SCALE_Y = 1.0f;

/*
================
HudMultiPlayerScreenOffsets

Moves a sprite into the player's part of the split screen
================
*/
void HudMultiPlayerScreenOffsets(sXSprite *spr, u32 player)
{
    if (gGameVar.raceInfo.numHumanPlayers < 2) {
        return;
    }

    switch (gGameVar.raceInfo.numHumanPlayers) {
    case 2:
        if (player != 0) {
            u32 half_screen = XGetInteger(X_INTEGER_WIDTH) / 2;

            spr->pos[0].x += half_screen;
            spr->pos[1].x += half_screen;
            spr->pos[2].x += half_screen;
            spr->pos[3].x += half_screen;
        }
        break;

    case 3:
    case 4:
        switch (player) {
        case 1: {
            u32 half_screenX = XGetInteger(X_INTEGER_WIDTH) / 2;

            spr->pos[0].x += half_screenX;
            spr->pos[1].x += half_screenX;
            spr->pos[2].x += half_screenX;
            spr->pos[3].x += half_screenX;
            break;
        }

        case 2: {
            u32 half_screenY = XGetInteger(X_INTEGER_HEIGHT) / 2;

            spr->pos[0].y += half_screenY;
            spr->pos[1].y += half_screenY;
            spr->pos[2].y += half_screenY;
            spr->pos[3].y += half_screenY;
            break;
        }

        case 3: {
            u32 half_screenX = XGetInteger(X_INTEGER_WIDTH) / 2;
            u32 half_screenY = XGetInteger(X_INTEGER_HEIGHT) / 2;

            spr->pos[0].x += half_screenX;
            spr->pos[0].y += half_screenY;
            spr->pos[1].x += half_screenX;
            spr->pos[1].y += half_screenY;
            spr->pos[2].x += half_screenX;
            spr->pos[2].y += half_screenY;
            spr->pos[3].x += half_screenX;
            spr->pos[3].y += half_screenY;
            break;
        }
        }
        break;
    }
}

f32 gUrgh = 128.0f;

/*
================
HudMultiPlayerScreenXYOffset

With three or four players, shrinks a position by half and moves it into the player's quarter of the screen
================
*/
void HudMultiPlayerScreenXYOffset(f32 *x, f32 *y, u32 player)
{
    switch (gGameVar.raceInfo.numHumanPlayers) {
    case 3:
    case 4:
        *x *= 0.5f;
        *y *= 0.5f;

        switch (player) {
        case 1:
            *x += XGetInteger(X_INTEGER_WIDTH) / 2;
            break;

        case 2:
            *y += XGetInteger(X_INTEGER_HEIGHT) / 2;
            break;

        case 3:
            *x += XGetInteger(X_INTEGER_WIDTH) / 2;
            *y += XGetInteger(X_INTEGER_HEIGHT) / 2;
            break;
        }
        break;
    }
}

// the sixteen slices of a round texture: for each the middle and two points of the edge
sVec2 gUVs[48] = {
    { 0.5f, 0.5f }, { 0.5f, 0.0f }, { 0.6915f, 0.037999988f }, { 0.5f, 0.5f }, { 0.6915f, 0.037999988f },
    { 0.8535f, 0.14649999f }, { 0.5f, 0.5f }, { 0.8535f, 0.14649999f }, { 0.962f, 0.3085f }, { 0.5f, 0.5f },
    { 0.962f, 0.3085f }, { 1.0f, 0.5f }, { 0.5f, 0.5f }, { 1.0f, 0.5f }, { 0.962f, 0.6915f }, { 0.5f, 0.5f },
    { 0.962f, 0.6915f }, { 0.8535f, 0.8535f }, { 0.5f, 0.5f }, { 0.8535f, 0.8535f }, { 0.6915f, 0.962f }, { 0.5f, 0.5f },
    { 0.6915f, 0.962f }, { 0.5f, 1.0f }, { 0.5f, 0.5f }, { 0.5f, 1.0f }, { 0.3085f, 0.962f }, { 0.5f, 0.5f },
    { 0.3085f, 0.962f }, { 0.14649999f, 0.8535f }, { 0.5f, 0.5f }, { 0.14649999f, 0.8535f }, { 0.037999988f, 0.6915f },
    { 0.5f, 0.5f }, { 0.037999988f, 0.6915f }, { 0.0f, 0.5f }, { 0.5f, 0.5f }, { 0.0f, 0.5f }, { 0.037999988f, 0.3085f },
    { 0.5f, 0.5f }, { 0.037999988f, 0.3085f }, { 0.14649999f, 0.14649999f }, { 0.5f, 0.5f }, { 0.14649999f, 0.14649999f },
    { 0.3085f, 0.037999988f }, { 0.5f, 0.5f }, { 0.3085f, 0.037999988f }, { 0.5f, 0.0f }
};
u32 gPieAngle = 0;
u32 frame_colour = 0xFFFFFF00;
f32 PieScaler = 1.2f;
f32 gSkew1_X = 10.0f;
f32 gSkew1_Y = 0.0f;
f32 gSkew2_X = -10.0f;
f32 gSkew2_Y = 0.0f;
f32 gSkew3_X = 0.0f;
f32 gSkew3_Y = 0.0f;
f32 gSkew4_X = 0.0f;
f32 gSkew4_Y = 0.0f;

/*
================
HudPieRotated

Draws slice t, from 1 to 16, of a round picture. player isn't used
================
*/
void HudPieRotated(sXTexture *pTexture, f32 x, f32 y, sVec4 *pColour, u32 t, u32 player, sSkewInfo *skew)
{
    sXSprite spr;
    f32 cd;
    f32 sd;
    s32 tw;
    s32 th;
    s32 half_tw;
    s32 half_th;
    u32 angle;
    u32 next_angle;

    t += 8;
    if (t > 16) {
        t -= 16;
    }

    angle = (t - 1) * 64;
    next_angle = 0;
    if (t < 16) {
        next_angle = t * 64;
    }

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);
    half_tw = tw / 2;
    half_th = th / 2;

    if (skew) {
        spr.pos[0].x = floorf(x) + skew->v[1].x;
        spr.pos[0].y = floorf(y) + skew->v[1].y;
        spr.pos[0].z = 1.0f;

        cd = gPSysClass.rotateTable[angle].x;
        sd = gPSysClass.rotateTable[angle].y;

        spr.pos[1].x = floorf(x) + half_tw * cd + -skew->v[2].x * sd;
        spr.pos[1].y = floorf(y) + half_th * sd;
        spr.pos[1].z = 1.0f;

        cd = gPSysClass.rotateTable[next_angle].x;
        sd = gPSysClass.rotateTable[next_angle].y;

        spr.pos[2].x = floorf(x) + half_tw * cd + -skew->v[2].x * sd;
        spr.pos[2].y = floorf(y) + half_th * sd;
        spr.pos[2].z = 1.0f;
    } else {
        spr.pos[0].x = floorf(x);
        spr.pos[0].y = floorf(y);
        spr.pos[0].z = 1.0f;

        cd = gPSysClass.rotateTable[angle].x;
        sd = gPSysClass.rotateTable[angle].y;

        spr.pos[1].x = floorf(x) + half_tw * cd;
        spr.pos[1].y = floorf(y) + half_th * sd;
        spr.pos[1].z = 1.0f;

        cd = gPSysClass.rotateTable[next_angle].x;
        sd = gPSysClass.rotateTable[next_angle].y;

        spr.pos[2].x = floorf(x) + half_tw * cd;
        spr.pos[2].y = floorf(y) + half_th * sd;
        spr.pos[2].z = 1.0f;
    }

    // a triangle: the last corner is the second once more
    spr.pos[3].x = spr.pos[1].x;
    spr.pos[3].y = spr.pos[1].y;
    spr.pos[3].z = spr.pos[1].z;

    if (t == 16) {
        t--;
    }

    spr.texture[0].x = gUVs[0].x * tw;
    spr.texture[0].y = gUVs[0].y * th;

    spr.texture[1].x = gUVs[t * 3 + 1].x * tw;
    spr.texture[1].y = gUVs[t * 3 + 1].y * th;

    spr.texture[2].x = gUVs[t * 3 + 2].x * tw;
    spr.texture[2].y = gUVs[t * 3 + 2].y * th;

    spr.texture[3].x = gUVs[t * 3 + 1].x * tw;
    spr.texture[3].y = gUVs[t * 3 + 1].y * th;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

sSkewInfo gSkew = { { { 0.0f, 0.0f }, { -15.0f, 0.0f }, { -15.0f, 0.0f }, { 0.0f, 0.0f } } };
sVec2 gOffsetRotatingFrame = { 0.0f, 0.0f };

/*
================
HudGraphicSonarPie

Draws the sonar on one side of the screen: the bike, as many slices as slice_frac fills, and the turning frame. direction chooses the side and the
way it turns
================
*/
void HudGraphicSonarPie(sSonar *pSonny, f32 pitch, u32 player, f32 slice_frac, sVec4 *pPie_colour, sVec4 *pBike_colour, u32 frame_angle,
        u32 direction, sVec2 *offset, u8 inRange)
{
    sSkewInfo skew = { 0 };
    u32 t;
    s32 verts;
    u32 slices;
    f32 x;
    f32 y;

    verts = slice_frac * 48.0f;
    slices = verts / 3;

    if (!inRange) {
        if (slices == 0) {
            return;
        }
    }

    if (direction == 0) {
        frame_angle = 1024 - frame_angle;
    }

    if (gHudVar.bike[player].firstPersonMode) {
        skew.v[0].x = gSkew.v[0].x;
        skew.v[0].y = gSkew.v[0].y;
        skew.v[1].x = gSkew.v[1].x;
        skew.v[1].y = gSkew.v[1].y;
        skew.v[2].x = gSkew.v[2].x;
        skew.v[2].y = gSkew.v[2].y;
        skew.v[3].x = gSkew.v[3].x;
        skew.v[3].y = gSkew.v[3].y;

        if (direction) {
            skew.v[0].x = -skew.v[0].x;
            skew.v[1].x = -skew.v[1].x;
            skew.v[2].x = -skew.v[2].x;
            skew.v[3].x = -skew.v[3].x;
        }

        pBike_colour->w *= 0.5f;
        pPie_colour->w *= 0.5f;
    }

    x = HudTranslateX(pSonny->pos.x, 0.0f, pSonny->hzAlignment, player);
    y = HudTranslateY(pSonny->pos.y, 0.0f, pSonny->vtAlignment, player);

    HudGraphicRotated(pSonny->pTexture[1], NULL, x, y + pitch, pBike_colour, 512, player, &skew);

    if (direction) {
        for (t = 1; t <= slices; t++) {
            HudPieRotated(pSonny->pTexture[0], x, y + pitch, pPie_colour, t, player, &skew);
        }
    } else {
        for (t = 17 - slices; t < 17; t++) {
            HudPieRotated(pSonny->pTexture[0], x, y + pitch, pPie_colour, t, player, &skew);
        }
    }

    if (gHudVar.bike[player].firstPersonMode) {
        sVec4 colour = pSonny->colour;

        colour.w = 0.15f;
        HudTextureRotated(pSonny->pTexture[2], NULL, x + offset->x, y + pitch + offset->y, &colour, frame_angle + 512, player, &skew);
    }

    HudTextureRotated(pSonny->pTexture[2], NULL, x, y + pitch, &pSonny->colour, frame_angle + 512, player, &skew);
}

/*
================
HudGraphic

Draws a texture with its lower left corner at a position, in its own size or in tex_size
================
*/
void HudGraphic(sXTexture *pTexture, sVec2 *tex_size, f32 x, f32 y, sVec4 *pColour, u32 player)
{
    sXSprite spr;
    s32 tw;
    s32 th;

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    if (tex_size) {
        spr.pos[0].x = floorf(x);
        spr.pos[0].y = floorf(y);
        spr.pos[0].z = 1.0f;

        spr.pos[1].x = floorf(x) + tex_size->x;
        spr.pos[1].y = floorf(y);
        spr.pos[1].z = 1.0f;

        spr.pos[2].x = floorf(x) + tex_size->x;
        spr.pos[2].y = floorf(y) + tex_size->y;
        spr.pos[2].z = 1.0f;

        spr.pos[3].x = floorf(x);
        spr.pos[3].y = floorf(y) + tex_size->y;
        spr.pos[3].z = 1.0f;
    } else {
        spr.pos[0].x = floorf(x);
        spr.pos[0].y = floorf(y);
        spr.pos[0].z = 1.0f;

        spr.pos[1].x = floorf(x) + tw;
        spr.pos[1].y = floorf(y);
        spr.pos[1].z = 1.0f;

        spr.pos[2].x = floorf(x) + tw;
        spr.pos[2].y = floorf(y) + th;
        spr.pos[2].z = 1.0f;

        spr.pos[3].x = floorf(x);
        spr.pos[3].y = floorf(y) + th;
        spr.pos[3].z = 1.0f;
    }

    spr.texture[0].x = 0.0f;
    spr.texture[0].y = th;

    spr.texture[1].x = tw;
    spr.texture[1].y = th;

    spr.texture[2].x = tw;
    spr.texture[2].y = 0.0f;

    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 0.0f;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

/*
================
HudTextureRotated

Draws the middle of a texture in half its size and turns the picture inside this frame. angle is in 1024ths of a turn
================
*/
void HudTextureRotated(sXTexture *pTexture, sVec2 *tex_size, f32 x, f32 y, sVec4 *pColour, u32 angle, u32 player, sSkewInfo *skew)
{
    sXSprite spr;
    f32 cd;
    f32 sd;
    f32 wd;
    f32 ht;
    s32 tw;
    s32 th;
    f32 width;
    f32 height;
    f32 qw;
    f32 qh;

    if (angle > 1024) {
        angle -= 1024;
    }

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    cd = -gPSysClass.rotateTable[angle].x;
    sd = -gPSysClass.rotateTable[angle].y;

    wd = cd + sd;
    ht = cd - sd;

    wd *= 0.5f;
    ht *= 0.5f;

    width = tw * 0.5f;
    height = th * 0.5f;

    qw = width * 0.5f;
    qh = height * 0.5f;

    spr.pos[0].x = floorf(x) - qw;
    spr.pos[0].y = floorf(y) + qh;
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = floorf(x) - qw;
    spr.pos[1].y = floorf(y) - qh;
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = floorf(x) + qw;
    spr.pos[2].y = floorf(y) - qh;
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = floorf(x) + qw;
    spr.pos[3].y = floorf(y) + qh;
    spr.pos[3].z = 1.0f;

    if (skew) {
        spr.pos[0].x += skew->v[0].x;
        spr.pos[0].y += skew->v[0].y;

        spr.pos[1].x += skew->v[1].x;
        spr.pos[1].y += skew->v[1].y;

        spr.pos[2].x += skew->v[2].x;
        spr.pos[2].y += skew->v[2].y;

        spr.pos[3].x += skew->v[3].x;
        spr.pos[3].y += skew->v[3].y;
    }

    spr.texture[0].x = width - width * wd;
    spr.texture[0].y = height + height * ht;

    spr.texture[1].x = width - width * ht;
    spr.texture[1].y = height - height * wd;

    spr.texture[2].x = width + width * wd;
    spr.texture[2].y = height - height * ht;

    spr.texture[3].x = width + width * ht;
    spr.texture[3].y = height + height * wd;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

sVec2 skewy[4] = { { 0.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f } };

/*
================
HudGraphicRotated

Draws a texture turned about its middle. angle is in 1024ths of a turn
================
*/
void HudGraphicRotated(sXTexture *pTexture, sVec2 *tex_size, f32 x, f32 y, sVec4 *pColour, u32 angle, u32 player, sSkewInfo *skew)
{
    sXSprite spr;
    f32 cd;
    f32 sd;
    f32 wd;
    f32 ht;
    s32 tw;
    s32 th;

    if (angle > 1024) {
        angle -= 1024;
    }

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    cd = -gPSysClass.rotateTable[angle].x;
    sd = -gPSysClass.rotateTable[angle].y;

    wd = tw * cd + th * sd;
    ht = th * cd - tw * sd;

    wd *= 0.5f;
    ht *= 0.5f;

    spr.pos[0].x = floorf(x) - wd;
    spr.pos[0].y = floorf(y) + ht;
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = floorf(x) - ht;
    spr.pos[1].y = floorf(y) - wd;
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = floorf(x) + wd;
    spr.pos[2].y = floorf(y) - ht;
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = floorf(x) + ht;
    spr.pos[3].y = floorf(y) + wd;
    spr.pos[3].z = 1.0f;

    if (skew) {
        spr.pos[0].x += skew->v[1].x;
        spr.pos[0].y += skew->v[1].y;

        spr.pos[1].x += skew->v[2].x;
        spr.pos[1].y += skew->v[2].y;

        spr.pos[2].x += skew->v[3].x;
        spr.pos[2].y += skew->v[3].y;

        spr.pos[3].x += skew->v[0].x;
        spr.pos[3].y += skew->v[0].y;
    }

    spr.texture[0].x = 0.0f;
    spr.texture[0].y = th;

    spr.texture[1].x = tw;
    spr.texture[1].y = th;

    spr.texture[2].x = tw;
    spr.texture[2].y = 0.0f;

    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 0.0f;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

/*
================
HudGraphicRotated2

Draws a texture turned about its second corner. rotation is in 1024ths of a turn, and skew moves the two lower corners
================
*/
void HudGraphicRotated2(sXTexture *pTexture, sVec2 *tex_size, f32 x, f32 y, sVec4 *pColour, u32 rotation, u32 player, f32 skew)
{
    sXSprite spr;
    s32 tw;
    s32 th;
    s32 hw;
    s32 hh;
    u32 ang;
    f32 theta;
    sVec2 corner;    // unused in the original as well
    sVec2 hyp;
    sVec2 offset;

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    hw = tw / 2;
    hh = th / 2;

    // the length of the half diagonal
    hyp.x = hyp.y = sqrt(hh * hh + hw * hw);

    if (tex_size) {
        hyp.x *= tex_size->x;
        hyp.y *= tex_size->y;
    }

    theta = atan2(th, tw);
    theta = RAD2DEG(theta);
    theta *= 1024.0f / 360.0f;

    ang = theta + rotation;
    while (ang >= 1024) {
        ang -= 1024;
    }

    spr.pos[0].x = floorf(x) + hyp.x * gPSysClass.rotateTable[ang].y;
    spr.pos[0].y = floorf(y) + hyp.y * gPSysClass.rotateTable[ang].x;
    spr.pos[0].z = 1.0f;

    ang = 512.0f - theta + rotation;
    while (ang >= 1024) {
        ang -= 1024;
    }

    offset.x = hyp.x * gPSysClass.rotateTable[ang].y;
    offset.y = hyp.y * gPSysClass.rotateTable[ang].x;

    spr.pos[1].x = floorf(x);
    spr.pos[1].y = floorf(y);
    spr.pos[1].z = 1.0f;

    ang = theta + 512.0f + rotation;
    while (ang >= 1024) {
        ang -= 1024;
    }

    spr.pos[2].x = floorf(x) + hyp.x * gPSysClass.rotateTable[ang].y;
    spr.pos[2].y = floorf(y) + hyp.y * gPSysClass.rotateTable[ang].x;
    spr.pos[2].z = 1.0f;

    ang = 1024.0f - theta + rotation;
    while (ang >= 1024) {
        ang -= 1024;
    }

    spr.pos[3].x = floorf(x) + hyp.x * gPSysClass.rotateTable[ang].y;
    spr.pos[3].y = floorf(y) + hyp.y * gPSysClass.rotateTable[ang].x;
    spr.pos[3].z = 1.0f;

    // the picture turns about its second corner
    spr.pos[0].x -= offset.x;
    spr.pos[0].y -= offset.y;

    spr.pos[2].x -= offset.x;
    spr.pos[2].y -= offset.y;

    spr.pos[3].x -= offset.x;
    spr.pos[3].y -= offset.y;

    spr.pos[2].x -= skew;
    spr.pos[3].x -= skew;

    spr.texture[0].x = tw;
    spr.texture[0].y = 0.0f;

    spr.texture[1].x = 0.0f;
    spr.texture[1].y = 0.0f;

    spr.texture[2].x = 0.0f;
    spr.texture[2].y = th;

    spr.texture[3].x = tw;
    spr.texture[3].y = th;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

f32 gscroll_value_x = 0.0f;
f32 gscroll_speed = 0.1f;

/*
================
HudGraphicScrolling

Draws half the width of a texture and lets it scroll, to the left with direction 2, otherwise to the right
================
*/
void HudGraphicScrolling(sXTexture *pTexture, u32 direction, sVec2 *scale, f32 x, f32 y, sVec4 *pColour, u32 player)
{
    sXSprite spr;
    s32 tw;
    s32 th;
    f32 scroll_value_x;

    XSetTexture(0, pTexture);
    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    if (scale) {
        spr.pos[0].x = floorf(x);
        spr.pos[0].y = floorf(y);
        spr.pos[0].z = 1.0f;

        spr.pos[1].x = floorf(x) + tw * scale->x;
        spr.pos[1].y = floorf(y);
        spr.pos[1].z = 1.0f;

        spr.pos[2].x = floorf(x) + tw * scale->x;
        spr.pos[2].y = floorf(y) + th * scale->y;
        spr.pos[2].z = 1.0f;

        spr.pos[3].x = floorf(x);
        spr.pos[3].y = floorf(y) + th * scale->y;
        spr.pos[3].z = 1.0f;
    } else {
        spr.pos[0].x = floorf(x);
        spr.pos[0].y = floorf(y);
        spr.pos[0].z = 1.0f;

        spr.pos[1].x = floorf(x) + tw;
        spr.pos[1].y = floorf(y);
        spr.pos[1].z = 1.0f;

        spr.pos[2].x = floorf(x) + tw;
        spr.pos[2].y = floorf(y) + th;
        spr.pos[2].z = 1.0f;

        spr.pos[3].x = floorf(x);
        spr.pos[3].y = floorf(y) + th;
        spr.pos[3].z = 1.0f;
    }

    scroll_value_x = tw * gscroll_value_x;

    if (direction == 2) {
        spr.texture[0].x = scroll_value_x;
        spr.texture[0].y = th;

        spr.texture[1].x = tw * 0.5f + scroll_value_x;
        spr.texture[1].y = th;

        spr.texture[2].x = tw * 0.5f + scroll_value_x;
        spr.texture[2].y = 0.0f;

        spr.texture[3].x = scroll_value_x;
        spr.texture[3].y = 0.0f;
    } else {
        spr.texture[0].x = tw * 0.5f - scroll_value_x;
        spr.texture[0].y = th;

        spr.texture[1].x = tw - scroll_value_x;
        spr.texture[1].y = th;

        spr.texture[2].x = tw - scroll_value_x;
        spr.texture[2].y = 0.0f;

        spr.texture[3].x = tw * 0.5f - scroll_value_x;
        spr.texture[3].y = 0.0f;
    }

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

/*
================
HudBox

Fills a rectangle with a colour
================
*/
void HudBox(f32 x, f32 y, f32 width, f32 height, sVec4 *pColour, u32 player, u8 scaleGraphic)
{
    sXSprite spr;

    XSetTexture(0, NULL);

    spr.pos[0].x = floorf(x);
    spr.pos[0].y = floorf(y);
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = floorf(x + width);
    spr.pos[1].y = floorf(y);
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = floorf(x + width);
    spr.pos[2].y = floorf(y + height);
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = floorf(x);
    spr.pos[3].y = floorf(y + height);
    spr.pos[3].z = 1.0f;

    if (scaleGraphic) {
        HudMultiPlayerScreenOffsets(&spr, player);
    }

    spr.texture[0].x = 0.5f;
    spr.texture[0].y = 0.5f;

    spr.texture[1].x = 0.5f;
    spr.texture[1].y = 0.5f;

    spr.texture[2].x = 0.5f;
    spr.texture[2].y = 0.5f;

    spr.texture[3].x = 0.5f;
    spr.texture[3].y = 0.5f;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

/*
================
HudLine

Draws a line with a thickness
================
*/
void HudLine(f32 sx, f32 sy, f32 ex, f32 ey, f32 thickness, sVec4 *pColour)
{
    sXSprite spr;
    sVec2 v;
    f32 sd;
    f32 cd;
    f32 tx;
    f32 ty;
    f32 angle;

    v.x = ex - sx;
    v.y = ey - sy;
    Vec2_Normalise(&v);

    angle = RAD2DEG((f32) atan2(v.y, v.x));
    angle *= 1024.0f / 360.0f;
    if (angle < 0.0f) {
        angle += 1024.0f;
    }

    sd = gPSysClass.rotateTable[(int) angle].x;
    cd = gPSysClass.rotateTable[(int) angle].y;

    tx = thickness * sd;
    ty = thickness * cd;

    XSetTexture(0, NULL);

    spr.pos[0].x = sx + tx;
    spr.pos[0].y = sy - ty;
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = ex + tx;
    spr.pos[1].y = ey - ty;
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = ex - tx;
    spr.pos[2].y = ey + ty;
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = sx - tx;
    spr.pos[3].y = sy + ty;
    spr.pos[3].z = 1.0f;

    spr.texture[0].x = 0.5f;
    spr.texture[0].y = 0.5f;

    spr.texture[1].x = 0.5f;
    spr.texture[1].y = 0.5f;

    spr.texture[2].x = 0.5f;
    spr.texture[2].y = 0.5f;

    spr.texture[3].x = 0.5f;
    spr.texture[3].y = 0.5f;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);
}

s32 half_screen = 126;
s32 half_screen1 = 126;
s32 half_screen2 = 126;

/*
================
HudTranslateX

Turns a distance from the left edge, the middle or the right edge into a position on the screen, 16 pixels inside the edge. player isn't used
================
*/
f32 HudTranslateX(f32 dx, f32 width, eHzAlignmentMode HzAlignment, u32 player)
{
    s32 sw;
    f32 x;

    sw = 512;

    switch (HzAlignment) {
    case HZ_ALIGNMENT_RIGHT:
        x = dx - width + 496.0f;
        break;

    case HZ_ALIGNMENT_CENTER:
        x = dx - (width - sw) * 0.5f;
        break;

    case HZ_ALIGNMENT_LEFT:
    default:
        x = dx + 16.0f;
        break;
    }

    return x;
}

f32 gYOffsetSplodge = 0.0f;

/*
================
HudTranslateY

Turns a distance from the top, the middle or the bottom into a position on the screen, or in the player's half of it
================
*/
f32 HudTranslateY(f32 dy, f32 height, eVtAlignmentMode VtAlignment, u32 player)
{
    s32 sh;
    f32 y = 0.0f;
    f32 global_offset;

    if (gGameVar.raceInfo.numHumanPlayers < 2) {
        global_offset = 0.0f;
        sh = 512;
    } else {
        sh = 256;
        global_offset = 128.0f;
    }

    switch (VtAlignment) {
    case VT_ALIGNMENT_BOTTOM:
        y = dy - height + (sh - 16);
        if (gGameVar.raceInfo.numHumanPlayers == 2) {
            y += player == 0 ? -sh : sh;
        }
        break;

    case VT_ALIGNMENT_CENTER:
        y = dy - (height - (sh - 16)) * 0.5f;
        break;

    case VT_ALIGNMENT_TOP:
    default:
        y = dy + 16.0f;
        if (gGameVar.raceInfo.numHumanPlayers == 2) {
            y += player == 0 ? -sh : sh;
        }
        break;
    }

    return y + global_offset;
}

/*
================
HudAlignedGraphic

Draws a texture at a distance from the edges or the middle of the screen
================
*/
void HudAlignedGraphic(sXTexture *pTexture, f32 dx, f32 dy, eHzAlignmentMode HzAlignment, eVtAlignmentMode VtAlignment, sVec4 *pColour, u32 player)
{
    s32 tw;
    s32 th;
    f32 x;
    f32 y;

    XDepthMask(false);

    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    x = HudTranslateX(dx, tw, HzAlignment, player);
    y = HudTranslateY(dy, th, VtAlignment, player);

    HudGraphic(pTexture, NULL, x, y, pColour, player);
}

/*
================
HudAlignedRotatedGraphic

Draws a turned texture at a distance from the edges or the middle of the screen
================
*/
void HudAlignedRotatedGraphic(sXTexture *pTexture, sHudCritInfo *res, f32 offset, sVec4 *pColour, u32 player)
{
    s32 tw;
    s32 th;
    f32 x;
    f32 y;

    XDepthMask(false);

    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    x = HudTranslateX(res->pos.x, tw, res->hzAlignment, player);
    y = HudTranslateY(res->pos.y + offset, th, res->vtAlignment, player);

    HudGraphicRotated2(pTexture, NULL, x, y, pColour, res->rotate, player, res->skew);
}

/*
================
HudAlignedGraphicScrolling

Draws a scrolling texture at a distance from the edges or the middle of the screen
================
*/
void HudAlignedGraphicScrolling(sXTexture *pTexture, sVec2 *scale, u32 direction, f32 dx, f32 dy, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, sVec4 *pColour, u32 player)
{
    s32 tw;
    s32 th;
    f32 x;
    f32 y;

    XDepthMask(false);

    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    x = HudTranslateX(dx, tw, HzAlignment, player);
    y = HudTranslateY(dy, th, VtAlignment, player);

    HudGraphicScrolling(pTexture, direction, scale, x, y, pColour, player);
}

/*
================
HudAlignedGraphicStretched

Draws a texture in the size given, at a distance from the edges or the middle of the screen
================
*/
void HudAlignedGraphicStretched(sXTexture *pTexture, sVec2 *size, f32 dx, f32 dy, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, sVec4 *pColour, u32 player)
{
    s32 tw;
    s32 th;
    f32 x;
    f32 y;

    XDepthMask(false);

    tw = XTextureGetWidth(pTexture);
    th = XTextureGetHeight(pTexture);

    x = HudTranslateX(dx, tw, HzAlignment, player);
    y = HudTranslateY(dy, th, VtAlignment, player);

    HudGraphic(pTexture, size, x, y, pColour, player);
}

/*
================
HudBarBlock

Draws the part of a bar's texture that barState, from 0 to 1, fills
================
*/
void HudBarBlock(sHudBarRes *res, f32 x, f32 y, f32 barState, f32 pulse, u32 player)
{
    sXSprite spr;
    f32 tw;
    f32 th;
    f32 dxLeft;
    f32 dxRight;
    f32 dyTop;
    f32 dyBottom;
    f32 barDisplacement;

    dxRight = 0.0f;
    dxLeft = 0.0f;
    dyTop = 0.0f;
    dyBottom = 0.0f;

    barDisplacement = 1.0f - barState;

    switch (res->barDirection) {
    case HUD_BAR_TOP_DOWN:
        dxLeft = 0.0f;
        dxRight = 0.0f;
        dyTop = 0.0f;
        dyBottom = barDisplacement;
        break;

    case HUD_BAR_DOWN_TOP:
        dxLeft = 0.0f;
        dxRight = 0.0f;
        dyTop = barDisplacement;
        dyBottom = 0.0f;
        break;

    case HUD_BAR_LEFT_RIGHT:
        dxLeft = 0.0f;
        dxRight = barDisplacement;
        dyTop = 0.0f;
        dyBottom = 0.0f;
        break;

    case HUD_BAR_RIGHT_LEFT:
        dxLeft = barDisplacement;
        dxRight = 0.0f;
        dyTop = 0.0f;
        dyBottom = 0.0f;
        break;
    }

    XSetTexture(0, res->pTexture);
    tw = XTextureGetWidth(res->pTexture);
    th = XTextureGetHeight(res->pTexture);

    spr.pos[0].x = x + tw * dxLeft;
    spr.pos[0].y = y + th * dyTop;
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = x + tw - tw * dxRight;
    spr.pos[1].y = y + th * dyTop;
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = x + tw - tw * dxRight;
    spr.pos[2].y = y + th - th * dyBottom;
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = x + tw * dxLeft;
    spr.pos[3].y = y + th - th * dyBottom;
    spr.pos[3].z = 1.0f;

    spr.texture[0].x = tw * dxLeft;
    spr.texture[0].y = th - th * dyTop;

    spr.texture[1].x = tw - tw * dxRight;
    spr.texture[1].y = th - th * dyTop;

    spr.texture[2].x = tw - tw * dxRight;
    spr.texture[2].y = th * dyBottom;

    spr.texture[3].x = tw * dxLeft;
    spr.texture[3].y = th * dyBottom;

    spr.r = (u8) (res->colour.x * 255.0f);
    spr.g = (u8) (res->colour.y * 255.0f);
    spr.b = (u8) (res->colour.z * 255.0f);
    spr.a = (u8) (res->colour.w * 255.0f * pulse);

    XSprite(&spr);
}

/*
================
HudAlignedBarBlock

Draws a bar at a distance from the edges or the middle of the screen, moved down by pitch
================
*/
void HudAlignedBarBlock(sHudBarRes *res, f32 barState, f32 pitch, f32 pulse, u32 player)
{
    f32 tw;
    f32 th;
    f32 x;
    f32 y;

    tw = XTextureGetWidth(res->pTexture);
    th = XTextureGetHeight(res->pTexture);

    x = HudTranslateX(res->position.x, tw, res->hzAlignment, player);
    y = HudTranslateY(res->position.y + pitch, th, res->vtAlignment, player);

    HudBarBlock(res, x, y, barState, pulse, player);
}

/*
================
HudDigitWidth

The width of a digit, a point or a space in the font's texture. offsets has where each character begins
================
*/
f32 HudDigitWidth(char digit, sHudNumberFontRes *pFont)
{
    if (digit >= '0' && digit <= '9') {
        return (f32) pFont->offsets[digit - '0' + 1] - (f32) pFont->offsets[digit - '0'];
    } else if (digit == '.') {
        return (f32) pFont->offsets[11] - (f32) pFont->offsets[10];
    } else if (digit == ' ') {
        // BUG: offsets has 12 entries, this reads what stands behind them
        return (f32) pFont->offsets[12] - (f32) pFont->offsets[11];
    }

    return 0.0f;
}

/*
================
HudNumberStringWidth

The width of a number in a proportional font
================
*/
f32 HudNumberStringWidth(char *numberString, sHudNumberFontRes *pFont)
{
    f32 width = 0.0f;
    char *pDigit = numberString;

    while (*pDigit) {
        width += HudDigitWidth(*pDigit, pFont);
        pDigit++;
    }

    return width;
}

/*
================
HudNumberStringWidthMS

The width of a number whose characters all take the same space
================
*/
f32 HudNumberStringWidthMS(char *numberString, sHudNumberFontRes *pFont, f32 space)
{
    f32 width = 0.0f;
    char *pDigit = numberString;

    while (*pDigit) {
        width += space;
        pDigit++;
    }

    return width;
}

/*
================
HudDigit

Draws a character along a line at an angle and moves pPos to its end. skew moves the two upper corners. width and player aren't used
================
*/
void HudDigit(char digit, sVec2 *pPos, sHudNumberFontRes *pFont, sVec4 *pColour, s32 curr_angle, f32 skew, f32 width, u32 player)
{
    sXSprite spr;
    f32 th;
    f32 twidth;
    f32 startOffset;
    f32 endOffset;
    f32 sd;
    f32 cd;
    f32 optValue1;
    f32 optValue2;
    f32 optValue3;
    f32 optValue4;

    XSetTexture(0, pFont->pTexture);

    if (digit >= '0' && digit <= '9') {
        endOffset = pFont->offsets[digit - '0' + 1];
        startOffset = pFont->offsets[digit - '0'];
    } else if (digit == '.') {
        endOffset = pFont->offsets[11];
        startOffset = pFont->offsets[10];
    } else if (digit == ' ') {
        // as wide as a 1, and nothing to draw
        endOffset = pFont->offsets[2];
        startOffset = pFont->offsets[1];

        sd = gPSysClass.rotateTable[curr_angle].x;
        cd = gPSysClass.rotateTable[curr_angle].y;

        pPos->x += cd * (endOffset - startOffset);
        pPos->y += sd * (endOffset - startOffset);
        return;
    } else {
        return;
    }

    XTextureGetWidth(pFont->pTexture);
    th = XTextureGetHeight(pFont->pTexture);

    sd = gPSysClass.rotateTable[curr_angle].x;
    cd = gPSysClass.rotateTable[curr_angle].y;

    twidth = endOffset - startOffset;

    optValue1 = cd * twidth;
    optValue2 = sd * twidth;
    optValue3 = cd * th;
    optValue4 = sd * th;

    spr.pos[0].x = pPos->x;
    spr.pos[0].y = pPos->y;
    spr.pos[0].z = 1.0f;

    spr.pos[1].x = pPos->x + optValue1;
    spr.pos[1].y = pPos->y + optValue2;
    spr.pos[1].z = 1.0f;

    spr.pos[2].x = pPos->x + (optValue1 - optValue4);
    spr.pos[2].y = pPos->y + (optValue3 + optValue2);
    spr.pos[2].z = 1.0f;

    spr.pos[3].x = pPos->x - optValue4;
    spr.pos[3].y = pPos->y + optValue3;
    spr.pos[3].z = 1.0f;

    spr.pos[2].x += skew;
    spr.pos[3].x += skew;

    spr.texture[0].x = startOffset;
    spr.texture[0].y = th;

    spr.texture[1].x = endOffset;
    spr.texture[1].y = th;

    spr.texture[2].x = endOffset;
    spr.texture[2].y = 0.0f;

    spr.texture[3].x = startOffset;
    spr.texture[3].y = 0.0f;

    spr.r = (u8) (pColour->x * 255.0f);
    spr.g = (u8) (pColour->y * 255.0f);
    spr.b = (u8) (pColour->z * 255.0f);
    spr.a = (u8) (pColour->w * 255.0f);

    XSprite(&spr);

    // the next digit stands where this one ends
    pPos->x = spr.pos[1].x;
    pPos->y = spr.pos[1].y;
}

/*
================
HudDigitMS

Draws a character that takes a fixed space, and returns where the next one stands
================
*/
f32 HudDigitMS(char digit, f32 x, f32 y, sHudNumberFontRes *pFont, f32 space, s32 angle, f32 skew, sVec4 *pColour, u32 player)
{
    sVec2 pos = { x - (space + HudDigitWidth(digit, pFont)) * 0.5f, y };

    HudDigit(digit, &pos, pFont, pColour, angle, skew, HudDigitWidth(digit, pFont), player);

    return x + space;
}

s32 g_ANGLE_INCREMENTER = 0;

/*
================
HudNumberString

Draws a number in a proportional font, along a line at an angle. Returns x as it was
================
*/
f32 HudNumberString(char *numberString, f32 x, f32 y, sHudNumberFontRes *pFont, sVec4 *pColour, s32 angle, f32 skew, u32 player)
{
    sVec2 pos = { x, y };
    char *pDigit = numberString;

    while (*pDigit) {
        HudDigit(*pDigit, &pos, pFont, pColour, angle, skew, HudDigitWidth(*pDigit, pFont), player);
        pDigit++;
    }

    return x;
}

/*
================
HudNumberStringMS

Draws a number whose characters all take the same space. Returns where it ends
================
*/
f32 HudNumberStringMS(char *numberString, f32 x, f32 y, sHudNumberFontRes *pFont, f32 space, s32 angle, f32 skew, sVec4 *pColour, u32 player)
{
    f32 cursorX = x;
    char *pDigit = numberString;

    while (*pDigit) {
        cursorX = HudDigitMS(*pDigit, cursorX, y, pFont, space, angle, skew, pColour, player);
        pDigit++;
    }

    return cursorX;
}

/*
================
HudNumberStringAligned

Draws a number at a distance from the edges or the middle of the screen. For the alignment it counts as three digits wide
================
*/
f32 HudNumberStringAligned(char *numberString, f32 dx, f32 dy, sHudNumberFontRes *pFont, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    f32 width;
    f32 height;
    f32 x;
    f32 y;

    width = pFont->offsets[1] * 3.0f;
    height = XTextureGetHeight(pFont->pTexture);

    x = HudTranslateX(dx, width, HzAlignment, player);
    y = HudTranslateY(dy, height, VtAlignment, player);

    return HudNumberString(numberString, x, y, pFont, pColour, angle, skew, player);
}

/*
================
HudNumberStringAlignedMS

The same with a fixed space for each character
================
*/
f32 HudNumberStringAlignedMS(char *numberString, f32 dx, f32 dy, sHudNumberFontRes *pFont, f32 space, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    f32 width;
    f32 height;
    f32 x;
    f32 y;

    width = HudNumberStringWidthMS(numberString, pFont, space);
    height = XTextureGetHeight(pFont->pTexture);

    x = HudTranslateX(dx, width, HzAlignment, player);
    y = HudTranslateY(dy, height, VtAlignment, player);

    return HudNumberStringMS(numberString, x, y, pFont, space, angle, skew, pColour, player);
}

/*
================
HudIntegerAligned

Draws a whole number, filled up with spaces to the given number of slots
================
*/
f32 HudIntegerAligned(int integer, int slots, f32 dx, f32 dy, sHudNumberFontRes *pFont, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    char numberString[16];

    sprintf(numberString, "%*d", slots, integer);

    return HudNumberStringAligned(numberString, dx, dy, pFont, pColour, HzAlignment, VtAlignment, angle, skew, player);
}

/*
================
HudIntegerAlignedMS

Draws a whole number with a fixed space for each character
================
*/
f32 HudIntegerAlignedMS(int integer, f32 dx, f32 dy, sHudNumberFontRes *pFont, f32 space, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    char numberString[16];

    sprintf(numberString, "%d", integer);

    return HudNumberStringAlignedMS(numberString, dx, dy, pFont, space, pColour, HzAlignment, VtAlignment, angle, skew, player);
}

/*
================
HudLapAligned

Draws the number of a lap, with a point behind it if dot is set
================
*/
f32 HudLapAligned(int lap, f32 dx, f32 dy, sHudNumberFontRes *pFont, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player, u8 dot)
{
    char numberString[16];

    if (dot) {
        sprintf(numberString, "%d.", lap);
    } else {
        sprintf(numberString, "%d", lap);
    }

    return HudNumberStringAligned(numberString, dx, dy, pFont, pColour, HzAlignment, VtAlignment, angle, skew, player);
}

/*
================
HudTimeAlignedMS

Draws a time as minutes, seconds and hundredths, with a fixed space for each character
================
*/
f32 HudTimeAlignedMS(int miliseconds, f32 dx, f32 dy, sHudNumberFontRes *pFont, sVec4 *pColour, f32 space, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    char numberString[16];
    int hundredths = miliseconds / 10 % 100;
    int seconds = miliseconds / 1000 % 60;
    int minutes = miliseconds / 60000;

    sprintf(numberString, "%d.%02d.%02d", minutes, seconds, hundredths);

    return HudNumberStringAlignedMS(numberString, dx, dy, pFont, space, pColour, HzAlignment, VtAlignment, angle, skew, player);
}

/*
================
HudTimeAligned

Draws a time as minutes, seconds and hundredths
================
*/
f32 HudTimeAligned(int miliseconds, f32 dx, f32 dy, sHudNumberFontRes *pFont, sVec4 *pColour, eHzAlignmentMode HzAlignment,
        eVtAlignmentMode VtAlignment, s32 angle, f32 skew, u32 player)
{
    char numberString[16];
    int hundredths = miliseconds / 10 % 100;
    int seconds = miliseconds / 1000 % 60;
    int minutes = miliseconds / 60000;

    sprintf(numberString, "%d.%02d.%02d", minutes, seconds, hundredths);

    return HudNumberStringAligned(numberString, dx, dy, pFont, pColour, HzAlignment, VtAlignment, angle, skew, player);
}

/*
================
HudInit

Loads the display's resource and sets the start values of its pulses and glows for each player
================
*/
void HudInit(void)
{
    u32 i;
    u32 player;

    ResLoad("HUD.hud", (void **) &gHudVar.pRes, -1);

    for (i = 0; i < 3; i++) {
        gHudVar.hudPulse[i].time = gGameVar.gameTimeMS;
        gHudVar.hudPulse[i].value = 0.0f;
        gHudVar.hudPulse[i].dir = 1;
    }

    gHudVar.hudPulse[0].speed = 0.005f;
    gHudVar.hudPulse[1].speed = 0.01f;
    gHudVar.hudPulse[2].speed = 0.02f;

    for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
        for (i = 0; i < 4; i++) {
            gHudVar.bike[player].hudGlow[i].target.x = 0.0f;
            gHudVar.bike[player].hudGlow[i].target.y = 0.0f;
            gHudVar.bike[player].hudGlow[i].target.z = 0.5f;
            gHudVar.bike[player].hudGlow[i].target.w = 1.0f;
            gHudVar.bike[player].hudGlow[i].speed = 0.005f;
            gHudVar.bike[player].hudGlow[i].value = 1.0f;
            gHudVar.bike[player].hudGlow[i].direction = 1;
            gHudVar.bike[player].hudGlow[i].timeLast = 0;
            gHudVar.bike[player].hudGlow[i].state = 0;
            gHudVar.bike[player].hudGlow[i].freeze = 0;
            gHudVar.bike[player].hudGlow[i].freeze_max = 30;
        }

        gAIVar.raceAIBikeDetails[player].lapBestTime = XAI_GetBestLapTime(player, 0, 0);
        gHudVar.bike[player].firstPersonMode = 1;
        gHudVar.bike[player].lastPitch = 0.0f;
    }
}

/*
================
HudTerm

Frees the display's resource
================
*/
void HudTerm(void)
{
    ResFree((void **) &gHudVar.pRes);
    gHudVar.pRes = NULL;
}

/*
================
HudUpdate_HudPulse

Moves the three pulses to and fro between 0 and 1, each at its own speed. What blinks takes its brightness from them
================
*/
void HudUpdate_HudPulse(void)
{
    u32 i;
    u32 time;
    f32 diff;

    for (i = 0; i < 3; i++) {
        time = gGameVar.gameTimeMS;
        diff = time - gHudVar.hudPulse[i].time;

        gHudVar.hudPulse[i].value += gHudVar.hudPulse[i].speed * (gHudVar.hudPulse[i].dir ? diff : -diff);

        if (gHudVar.hudPulse[i].value < 0.0f) {
            gHudVar.hudPulse[i].value = 0.0f;
            gHudVar.hudPulse[i].dir = 1;
        } else if (gHudVar.hudPulse[i].value > 1.0f) {
            gHudVar.hudPulse[i].value = 1.0f;
            gHudVar.hudPulse[i].dir = 0;
        }

        gHudVar.hudPulse[i].time = time;
    }
}

/*
================
HudUpdate

Collects for each player what the display shows: speed, energy, position, laps and times, and the selected item
================
*/
void HudUpdate(sGameClass *pGameVar)
{
    sCycle *pCycle = NULL;
    u32 player;

    if (!gHudVar.pRes) {
        return;
    }

    HudUpdate_HudPulse();

    for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
        pCycle = CycleGetCycle(player);

        gHudVar.msTime = pGameVar->gameTimeMS;

        if (pCycle->startBonusBoost != -100 || pCycle->startBonusFlash != 0.0f) {
            // the bonus of the start: all three bars show its flash
            gHudVar.bike[player].cycleRevs = pCycle->startBonusFlash;
            gHudVar.bike[player].weaponsEnergy = pCycle->startBonusFlash;
            gHudVar.bike[player].shieldEnergy = pCycle->startBonusFlash;
        } else {
            gHudVar.bike[player].cycleRevs = pCycle->physics.thrust;
            gHudVar.bike[player].weaponsEnergy = pCycle->status.weaponEnergy / pCycle->status.weaponMax;
            gHudVar.bike[player].shieldEnergy = pCycle->status.shieldEnergy / pCycle->status.shieldMax;
        }

        gHudVar.bike[player].cycleSpeed = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale);

        gHudVar.bike[player].cyclePosition = pCycle->pAIBike->racePos;
        gHudVar.bike[player].numBikes = gAIVar.numBikesAlive;
        gHudVar.bike[player].numKills = pCycle->status.kills;

        gHudVar.numberLaps = gGameVar.raceInfo.numLaps;

        if (gAIVar.raceAIBikeDetails[player].lapNo == 0) {
            gHudVar.bike[player].currentLapTime = 0;
            gHudVar.bike[player].lastLap = 0;
            gHudVar.bike[player].lastLapTime = 0;

            gAIVar.raceAIBikeDetails[player].lapNo++;
        }

        gHudVar.bike[player].currentLap = gAIVar.raceAIBikeDetails[player].lapNo;

        if (gGameVar.gameState == GAME_STATE_RACE) {
            gHudVar.bike[player].currentLapTime = gHudVar.msTime - gAIVar.raceAIBikeDetails[player].lapStartTime;
            gHudVar.bike[player].lastLap = gHudVar.bike[player].currentLap - 1;
            if (gHudVar.bike[player].lastLap > 0) {
                gHudVar.bike[player].lastLapTime = gAIVar.raceAIBikeDetails[player].lapLastTime;
            } else {
                gHudVar.bike[player].lastLapTime = 0;
            }
        } else {
            gHudVar.bike[player].currentLapTime = 0;
        }

        {
            f32 tMarkerPosition;

            gHudVar.bike[player].bestLapTime = gAIVar.raceAIBikeDetails[player].lapBestTime;
            gHudVar.bike[player].bestLap = gAIVar.raceAIBikeDetails[player].lapBestLap;

            gHudVar.bike[player].selectedItem = pCycle->items.secondaryHeld;

            if (pCycle->items.secondaryHeld == WEAPON_DEATHSTRIKE) {
                if (pCycle->items.pSecondary->pWeapon) {
                    if (pCycle->items.pSecondary->pWeapon->misc == 2) {
                        gHudVar.bike[player].isItemActive = 1;
                    } else {
                        gHudVar.bike[player].isItemActive = 0;
                    }
                } else {
                    gHudVar.bike[player].isItemActive = 0;
                }
            } else {
                gHudVar.bike[player].isItemActive = pCycle->items.secondaryActive;
            }

            if (pCycle->items.secondaryHeld == ITEM_NONE || gHudVar.bike[player].isItemActive) {
                tMarkerPosition = HudGetItemPosition(pCycle->items.curr);
            } else {
                tMarkerPosition = HudGetItemPosition(pCycle->items.secondaryHeld);
            }

            // the marker glides to its item
            gHudVar.bike[player].markerPosition = (gHudVar.bike[player].markerPosition + tMarkerPosition) * 0.5f;
        }

        Hud_CompareGlobalColourChangeValues(player);
        Hud_UpdateGlobalColourChangeValues(player);
    }
}

sVec4 gmarkerColourSelected = { 1.0f, 1.0f, 1.0f, 0.65f };

/*
================
HudDrawItemsNamesDisplayRes

Draws the name of the secondary item that the player holds or, without one, of the item the marker is at. Not in a time trial
================
*/
void HudDrawItemsNamesDisplayRes(sItemsNamesDisplayRes *res, u32 player, u32 res_offset, f32 pitch)
{
    sCycle *pCycle = CycleGetCycle(player);

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        return;
    }

    if (gHudVar.bike[player].selectedItem != -1 && !gHudVar.bike[player].isItemActive) {
        sVec4 *pColour;
        sVec4 markerColourSelected;

        if (pCycle->items.secondarySelected != -1) {
            markerColourSelected.x = gmarkerColourSelected.x;
            markerColourSelected.y = gmarkerColourSelected.y;
            markerColourSelected.z = gmarkerColourSelected.z;
            markerColourSelected.w = gmarkerColourSelected.w;
        }

        pColour = &res->info.colour;

        HudAlignedGraphic(res->names[gHudVar.bike[player].selectedItem], res->info.position.x, res->info.position.y + pitch, res->info.hzAlignment,
                res->info.vtAlignment,
                pCycle->items.secondarySelected == -1 ? pColour : &markerColourSelected, player);
        HudAlignedGraphic(res->info.pFrameTexture, res->info.position.x, res->info.position.y + pitch, res->info.hzAlignment,
                res->info.vtAlignment, pColour, player);
    } else if (pCycle->items.curr != ITEM_NONE) {
        sVec4 *pColour;
        sVec4 markerColourSelected;

        if (pCycle->items.secondarySelected != -1) {
            markerColourSelected.x = gmarkerColourSelected.x;
            markerColourSelected.y = gmarkerColourSelected.y;
            markerColourSelected.z = gmarkerColourSelected.z;
            markerColourSelected.w = gmarkerColourSelected.w;
        }

        pColour = &res->info.colour;

        HudAlignedGraphic(res->names[pCycle->items.curr], res->info.position.x, res->info.position.y + pitch, res->info.hzAlignment,
                res->info.vtAlignment, pCycle->items.secondarySelected == -1 ? pColour : &markerColourSelected, player);
        HudAlignedGraphic(res->info.pFrameTexture, res->info.position.x, res->info.position.y + pitch, res->info.hzAlignment,
                res->info.vtAlignment, pColour, player);
    }
}

/*
================
HudRenderMarkers

Draws the marker of a rider who is still in the race. Without a colour it has its own
================
*/
void HudRenderMarkers(sHudMarkerRes *marker, f32 x, f32 y, s32 rider, s32 camera, sVec4 *colour)
{
    f32 th;

    if (gCycleVar.cycle[rider].status.alive) {
        return;
    }

    if (gCycleVar.cycle[rider].raceOver) {
        return;
    }

    th = XTextureGetHeight(marker->pTexture) * 0.5f;

    HudGraphic(marker->pTexture, NULL, x, y - th, colour ? colour : &marker->colour, camera);
}

/*
================
HudRenderMarkersFP

The same, turned by an angle
================
*/
void HudRenderMarkersFP(sHudMarkerRes *marker, f32 x, f32 y, s32 rider, s32 camera, u32 angle, sVec4 *colour)
{
    f32 th;

    if (gCycleVar.cycle[rider].status.alive) {
        return;
    }

    if (gCycleVar.cycle[rider].raceOver) {
        return;
    }

    th = XTextureGetHeight(marker->pTexture) * 0.5f;

    HudGraphicRotated(marker->pTexture, NULL, x, y - th, colour ? colour : &marker->colour, angle, camera, NULL);
}

f32 gyoffset1 = 20.0f;
sVec4 gPlayerColour = { 1.0f, 0.0f, 0.0f, 1.0f };
f32 gYoffsetNum = 5.0f;
f32 gYoffsetNum2 = 12.0f;
u32 gindex = 512;
f32 gHUD_SAFEZONE_CENTRE2 = 16.0f;

/*
================
HudDrawHZ_RacePosLineRes

Draws the line on which all bikes stand according to how far they have got in the lap, for two to four players.

A statement is missing in front of HudTranslateY: there the original works out the address of gGameVar once more, and nothing uses the result.
The empty test of the number of players is our guess at it, and other statements are as likely
================
*/
void HudDrawHZ_RacePosLineRes(sHudRes *pHudRes, s32 camera, f32 pitch)
{
    sRacePosLineRes *res;
    unsigned int ct;
    u32 cycle;
    f32 tw;
    f32 th;
    f32 pos;
    f32 width;
    f32 x;
    f32 y;
    eXGTeam team;

    res = pHudRes->pRacePosLine;

    tw = XTextureGetWidth(res->blob);
    th = XTextureGetHeight(res->blob);

    // one line for all, drawn with the last camera
    if (gGameVar.raceInfo.numHumanPlayers == 4 && camera != 3) {
        return;
    }

    if (gGameVar.raceInfo.numHumanPlayers == 3 && camera != 2) {
        return;
    }

    if (camera == 0) {
        return;
    }

    width = 480.0f;

    x = HudTranslateX(res->position.x, width, res->hzAlignment, camera);
    if (gGameVar.raceInfo.numHumanPlayers == 3) {
        x += 128.0f;
    } else if (gGameVar.raceInfo.numHumanPlayers == 4) {
        x -= 128.0f;
    }

    if (gGameVar.raceInfo.numHumanPlayers == 2) {
        // nothing under this test in the release, and the test itself is a guess: see above
    }

    y = HudTranslateY(res->position.y, 1.0f, res->vtAlignment, camera);
    y -= 16.0f;

    HudBox(x, y, width, 1.0f, &res->colour, 0, 0);

    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        f32 mpos;
        u32 i;

        mpos = GetBikeLapPosition(cycle);
        i = gCycleVar.numCycles - 1;

        if (mpos < 0.0f) {
            mpos = 0.0f;
        }

        if (cycle == camera) {
            // the first bikes are drawn last, on top of the others
            for (ct = 0; ct < gCycleVar.numCycles; ct++, i--) {
                sCycle *pCycle = CycleGetCycle(i);

                if (pCycle->status.alive != CYCLE_DEAD) {
                    team = pCycle->team;
                    pos = GetBikeLapPosition(i);

                    if (pos < 0.0f) {
                        pos = 0.0f;
                    }

                    HudBox(x + pos * width - tw * 0.5f, y - th * 0.5f, tw, th, &res->teamColours[team], camera, 0);
                }
            }
        }

        if (gGameVar.raceInfo.numHumanPlayers == 2) {
            if (cycle == 0) {
                HudRenderMarkersFP(pHudRes->pMarkers, x + mpos * width, y - 5.0f, cycle, camera, 768, &res->teamColours[cycle]);
            } else {
                HudRenderMarkersFP(pHudRes->pMarkers, x + mpos * width, y + 12.0f, cycle, camera, 256, &res->teamColours[cycle]);
            }
        } else {
            if (cycle < 2) {
                HudRenderMarkersFP(&pHudRes->pMarkers[cycle], x + mpos * width, y - 5.0f, cycle, camera, 512, &res->teamColours[cycle]);
            } else {
                HudRenderMarkersFP(&pHudRes->pMarkers[cycle], x + mpos * width, y + 12.0f, cycle, camera, 512, &res->teamColours[cycle]);
            }
        }
    }
}

/*
================
Hud_TargetAdboards

Marks the advertising boards that the player still has to destroy when that is the task of the race. Only for a single player in the career
================
*/
void Hud_TargetAdboards(sHudTargetSystemRes *res, sCycle *pCycle)
{
    u32 ct;
    sDestructEntry *pEntry;
    sVec3 delta;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return;
    }

    if (gScriptVar.pGameVarStruct->GameMode != RACE_TYPE_CAREER) {
        return;
    }

    if (gGameVar.raceInfo.numHumanPlayers > 1) {
        return;
    }

    if (!pCycle->criteria.objectives) {
        return;
    }

    if (pCycle->criteria.objectives != CRITERIA_DESTROY_ADVERTS) {
        return;
    }

    for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

        if (pEntry->criteria && (pEntry->selection & gXG4CameraVar.XG4Camera[0].selset) && !gDestructVar.desFlags[ct]) {
            Vec3_Sub(&delta, &pEntry->pIns->pos, &pCycle->pos);
            Vec3_MulMatTransp(&delta, &delta, &pCycle->mat);

            if (delta.z > 0.0f && delta.z < 250.0f) {
                sVec3 offset;
                sVec4 colour = { 255.0f, 0.0f, 0.0f, 255.0f };
                f32 fade;
                f32 fovFix;

                fovFix = WeatherGetFOVValue(gXG4CameraVar.XG4Camera[0].fov);

                fade = (250.0f - delta.z) * 0.016f;
                if (fade > 1.0f) {
                    fade = 1.0f;
                }

                colour.w *= fade;

                Vec3_Set(&offset, 0.0f, 2.0f, 0.0f);
                Vec3_Scale(&offset, (1.0f - delta.z * -0.012f) / fovFix);

                HudRenderTargetSprite(res->NemesisTarget[0], &pEntry->pIns->pos, &offset, &colour, 1200.0f, pCycle->pPlayer->playerNo);
            }
        }
    }
}

f32 gxoffset1 = 20.0f;
f32 gxoffset2 = 3.0f;
f32 cx = 255.0f;
f32 cy = 255.0f;
f32 cz = 255.0f;
f32 cw = 255.0f;
u32 gBiff_angle = 768;

/*
================
HudRenderMarkerSprites

Draws the markers beside the line of the race: those of the bikes that the player is after, and those of the players themselves
================
*/
void HudRenderMarkerSprites(sHudRes *pHudRes, f32 x, f32 y, f32 height, s32 th, u32 camera)
{
    sRacePosLineRes *res;
    u32 task;
    u32 cycle;
    u32 team;
    f32 pos;
    sVec4 colour;
    sCycle *pCycle = CycleGetCycle(0);

    res = pHudRes->pRacePosLine;

    task = pCycle->criteria.info.task;

    // the bikes that the player is after
    switch (task) {
    case CRITERIA_BEAT_RIDER:
    case CRITERIA_DESTROY_RIDER: {
        u32 rider = pCycle->criteria.info.value.target.U32;

        if (!gCycleVar.cycle[rider].raceOver) {
            team = gCycleVar.cycle[rider].team;

            colour.x = res->teamColours[team].x;
            colour.y = res->teamColours[team].y;
            colour.z = res->teamColours[team].z;
            colour.w = gHudVar.hudPulse[2].value;

            pos = GetBikeLapPosition(rider);
            if (pos < 0.0f) {
                pos = 0.0f;
            }

            HudRenderMarkersFP(&pHudRes->pMarkers[0], x + pHudRes->pMarkers[0].position[1].x,
                    y + (1.0f - pos) * height + pHudRes->pMarkers[0].position[1].y, rider, camera, 0, &colour);

            colour.w = 0.5f;
            HudRenderMarkersFP(&pHudRes->pMarkers[1], x + pHudRes->pMarkers[1].position[1].x,
                    y + (1.0f - pos) * height + pHudRes->pMarkers[1].position[1].y, rider, camera, 0, &colour);
        }
        break;
    }

    case CRITERIA_BEAT_TEAM:
    case CRITERIA_DESTROY_TEAM: {
        u32 rider;

        for (rider = 0; rider < gGameVar.raceInfo.numTotalPlayers; rider++) {
            if (!gCycleVar.cycle[rider].raceOver && rider != pCycle->cycleNo) {
                sCycle *pRider = CycleGetCycle(rider);

                if (pRider->team == pCycle->criteria.info.value.target.U32) {
                    team = gCycleVar.cycle[rider].team;

                    colour.x = res->teamColours[team].x;
                    colour.y = res->teamColours[team].y;
                    colour.z = res->teamColours[team].z;
                    colour.w = gHudVar.hudPulse[2].value;

                    pos = GetBikeLapPosition(rider);
                    if (pos < 0.0f) {
                        pos = 0.0f;
                    }

                    // BUG: the target is a team here, but HudRenderMarkersFP takes a rider
                    HudRenderMarkersFP(&pHudRes->pMarkers[0], x + pHudRes->pMarkers[0].position[1].x,
                            y + (1.0f - pos) * height + pHudRes->pMarkers[0].position[1].y, pCycle->criteria.info.value.target.U32, camera,
                            0, &colour);

                    colour.w = 0.5f;
                    HudRenderMarkersFP(&pHudRes->pMarkers[1], x + pHudRes->pMarkers[1].position[1].x,
                            y + (1.0f - pos) * height + pHudRes->pMarkers[1].position[1].y, pCycle->criteria.info.value.target.U32, camera,
                            0, &colour);
                }
            }
        }
        break;
    }
    }

    // the players
    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        if (!gCycleVar.cycle[cycle].raceOver) {
            team = gCycleVar.cycle[cycle].team;

            colour.x = res->teamColours[team].x;
            colour.y = res->teamColours[team].y;
            colour.z = res->teamColours[team].z;
            colour.w = gHudVar.hudPulse[2].value;

            pos = GetBikeLapPosition(cycle);
            if (pos < 0.0f) {
                pos = 0.0f;
            }

            HudRenderMarkers(&pHudRes->pMarkers[0], x + pHudRes->pMarkers[0].position[0].x,
                    y + (1.0f - pos) * height + pHudRes->pMarkers[0].position[0].y, cycle, camera, &colour);

            colour.w = 0.5f;
            HudRenderMarkers(&pHudRes->pMarkers[1], x + pHudRes->pMarkers[1].position[0].x,
                    y + (1.0f - pos) * height + pHudRes->pMarkers[1].position[0].y, cycle, camera, &colour);
        }
    }
}

f32 gth = 0.0f;

/*
================
HudDrawVT_RacePosLineRes

Draws the upright line on which all bikes stand according to how far they have got in the lap, for a single player
================
*/
void HudDrawVT_RacePosLineRes(sHudRes *pHudRes, f32 height, f32 dx, f32 dy, u32 HzAlignment, u32 VtAlignment, s32 camera, f32 pitch)
{
    sRacePosLineRes *res;
    unsigned int ct;
    u32 cycle;
    s32 tw;
    s32 th;
    f32 half_tw;
    f32 half_th;
    f32 x;
    f32 y;
    f32 pos;
    eXGTeam team;

    res = pHudRes->pRacePosLine;

    XGetInteger(X_INTEGER_WIDTH);

    tw = XTextureGetWidth(res->blob);
    th = XTextureGetHeight(res->blob);

    half_tw = tw * 0.5f;
    half_th = th * 0.5f;

    x = HudTranslateX(dx, tw, HzAlignment, camera);
    y = HudTranslateY(dy, th, VtAlignment, camera);

    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        u32 index = gCycleVar.numCycles - 1;

        for (ct = 0; ct < gCycleVar.numCycles; ct++, index--) {
            sCycle *pCycle = CycleGetCycle(index);

            if (pCycle->raceOver) {
                continue;
            }

            if (pCycle->status.alive == CYCLE_DEAD) {
                continue;
            }

            team = pCycle->team;
            pos = GetBikeLapPosition(index);

            if (pos < 0.0f) {
                pos = 0.0f;
            }

            HudGraphic(res->blob, NULL, x - tw - half_tw, y + (1.0f - pos) * height - th - half_th, &res->teamColours[team], camera);
        }
    }

    HudRenderMarkerSprites(pHudRes, x, y - th, height, th, camera);
}

f32 gScreenHeight = 480.0f;
f32 gdisplayX = 0.0f;
f32 gdisplayY = 0.0f;
f32 gdisplayWidthUrgh = 200.0f;
f32 gdisplayHeightUrgh = 40.0f;
f32 gDisplayX = -60.0f;
f32 gDisplayY = -57.0f;
f32 gWeaponX = 0.0f;
f32 gWeaponY = 0.0f;
f32 gGrudgeScissor = 48.0f;
f32 valuw = 0.0f;
sVec2 gFP_axis2 = { 320.0f, 542.0f };
f32 FP_RADIUS2 = 500.0f;
u32 FP_ARC_START2 = 500;
u32 FP_ARC_END2 = 523;
u32 FP_INCREMENTOR2 = 10;
f32 FP_LINE_THICKNESS2 = 1.0f;
f32 gScissorBoxX = 108.0f;
f32 gScissorBoxY = 43.0f;
f32 gScissorOffsetX = 20.0f;
f32 gScissorOffsetY = 22.0f;
u8 showScissorArea = 0;
f32 fuckwit = 0.0f;
f32 shitY_offset = 3.0f;

/*
================
HudItemsIconsDisplayGraphic

Draws an icon of the list of secondary items, or its marker, at a place counted in icons. What reaches beyond the list is cut off.
In a single player's view from the bike the list lies on an arc, otherwise it is straight
================
*/
void HudItemsIconsDisplayGraphic(sXTexture *pTexture, f32 position, sVec4 *pColour, sItemsIconsDisplayRes *res, u32 player, f32 pitch,
        f32 nudgeX, f32 nudgeY, u32 displayItemNumber)
{
    if (gHudVar.bike[player].firstPersonMode && gGameVar.raceInfo.numHumanPlayers < 2) {
        // on an arc round the driver
        sVec2 s;
        sVec2 e;    // unused in the original as well
        sVec2 axis = gFP_axis2;
        f32 radius = FP_RADIUS2;
        f32 line_thickness = FP_LINE_THICKNESS2;
        u32 arc_length;

        arc_length = (f32) FP_ARC_END2 - (f32) FP_ARC_START2;

        axis.x = XGetInteger(X_INTEGER_WIDTH) * 0.5f;

        {
            s32 index;
            sVec2 scissorStart;
            sVec2 scissorSize;
            u32 items;

            items = displayItemNumber - 1;
            if (items == 0) {
                items = 1;
            }

            index = arc_length - position / items * arc_length;
            index += FP_ARC_START2;

            s.x = gPSysClass.rotateTable[index].x;
            s.y = gPSysClass.rotateTable[index].y;

            s.x *= radius;
            s.y *= radius;

            s.x += axis.x;
            s.y += axis.y;

            {
                sVec4 scissorColour = { 1.0f, 0.0f, 0.0f, 1.0f };

                scissorStart.x = gPSysClass.rotateTable[FP_ARC_END2].x;
                scissorStart.y = gPSysClass.rotateTable[FP_ARC_END2].y;

                scissorStart.x *= radius;
                scissorStart.y *= radius;

                scissorStart.x += axis.x;
                scissorStart.y += axis.y;

                scissorStart.x -= gScissorOffsetX;
                scissorStart.y -= gScissorOffsetY;

                scissorStart.y += pitch;

                scissorSize.x = gScissorBoxX;
                scissorSize.y = gScissorBoxY;

                if (showScissorArea) {
                    HudLine(scissorStart.x, scissorStart.y, scissorStart.x + scissorSize.x, scissorStart.y, line_thickness, &scissorColour);
                    HudLine(scissorStart.x, scissorStart.y + scissorSize.y, scissorStart.x + scissorSize.x, scissorStart.y + scissorSize.y,
                            line_thickness, &scissorColour);
                    HudLine(scissorStart.x, scissorStart.y, scissorStart.x, scissorStart.y + scissorSize.y, line_thickness, &scissorColour);
                    HudLine(scissorStart.x + scissorSize.x, scissorStart.y, scissorStart.x + scissorSize.x, scissorStart.y + scissorSize.y,
                            line_thickness, &scissorColour);
                }
            }

            XScissor(scissorStart.x, scissorStart.y, scissorSize.x, scissorSize.y);

            HudGraphicRotated(pTexture, NULL, s.x, s.y + pitch, pColour, index, player, NULL);

            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
        }
    } else {
        f32 displayX;
        f32 displayY;
        sVec2 size;
        sVec2 pos;
        f32 scaleX;
        f32 scaleY;

        scaleX = XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        scaleY = XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

        if (pTexture) {
            f32 x;
            f32 y;
            f32 displayWidth;

            displayWidth = res->info.width * scaleX * displayItemNumber;

            displayX = HudTranslateX(res->info.position.x, displayWidth, res->info.hzAlignment, player);
            displayY = HudTranslateY(5.0f, res->info.height, res->info.vtAlignment, player);

            HudMultiPlayerScreenXYOffset(&displayX, &displayY, player);

            x = displayX + res->info.width * position + res->info.width * 0.5f - XTextureGetWidth(pTexture) * 0.5f;
            y = displayY + res->info.height * 0.5f - XTextureGetHeight(pTexture) * 0.5f;

            if (gGameVar.raceInfo.numHumanPlayers > 1 && player != 0) {
                displayY -= 128.0f;
            }

            displayY -= shitY_offset;
            y -= shitY_offset;

            if (gGameVar.raceInfo.numHumanPlayers == 1 || player != 0) {
                XScissor(displayX, displayY + pitch, displayWidth, res->info.height);
            } else {
                XScissor(displayX, displayY + pitch, displayWidth, -res->info.height);
            }

            HudGraphic(pTexture, NULL, x + nudgeX + fuckwit, y + pitch + nudgeY, pColour, player);

            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
        }

        {
            sHudRes *pRes = Hud_GetResource(player);

            // BUG: nothing has set pos and size
            pos.x /= scaleX;
            pos.y /= scaleY;

            HudGraphic(pRes->pItemsIconsDisplay->info.pMarkerTexture, &size, pos.x, pos.y, pColour, player);
        }
    }
}

f32 gNudgeX = 12.0f;
f32 gNudgeY = 12.0f;
sVec4 markerColour = { 1.0f, 1.0f, 1.0f, 0.15f };
sVec4 markerColourSelected = { 1.0f, 1.0f, 1.0f, 0.65f };
f32 moreThanOne = 6.0f;
f32 equalsOne = 12.0f;

/*
================
HudDrawItemsIconsDisplayRes

Draws the list of secondary items, three or four at a time, and the marker, which scrolls the list when it comes near an end. What the race doesn't
allow, or the player can't use, is dim
================
*/
void HudDrawItemsIconsDisplayRes(sItemsIconsDisplayRes *res, u32 player, f32 pitch, u32 secondaryCt)
{
    u32 displayedItemNumber;

    if (gGameVar.raceInfo.numHumanPlayers > 2) {
        return;
    }

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        return;
    }

    displayedItemNumber = gHudVar.bike[player].firstPersonMode && gGameVar.raceInfo.numHumanPlayers < 2 ? 3 : 4;

    if (res) {
        f32 fct = 0.0f;
        u32 ct;
        f32 markerPosition;
        sIconDisplayInfo *info = &res->info;
        sCycle *pCycle = CycleGetCycle(player);
        sVec4 colour = { 0.25f, 0.25f, 0.25f, 1.0f };

        if (gHudVar.bike[player].markerPosition < secondaryCt - 2) {
            markerPosition = MIN(gHudVar.bike[player].markerPosition, displayedItemNumber - 2);
        } else {
            markerPosition = gHudVar.bike[player].markerPosition - (secondaryCt - displayedItemNumber);
        }

        if (markerPosition > -0.99999f && markerPosition < displayedItemNumber) {
            gNudgeX = gNudgeY = gGameVar.raceInfo.numHumanPlayers < 2 ? equalsOne : moreThanOne;

            HudItemsIconsDisplayGraphic(res->info.pMarkerTexture, markerPosition,
                    pCycle->items.secondarySelected == -1 ? &markerColour : &markerColourSelected, res, player, pitch, gNudgeX, gNudgeY,
                    displayedItemNumber);
        }

        for (ct = 0; ct < secondaryCt; ct++) {
            sXTexture *pTexture = res->icons[gItemsVar.secondaryList[ct]];

            if (pTexture) {
                f32 itemPosition;

                itemPosition = fct - gHudVar.bike[player].markerPosition;
                itemPosition += markerPosition;

                if (itemPosition > -0.99999f && itemPosition < displayedItemNumber) {
                    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO && gItemsVar.secondaryList[ct] == 23) {    // speed increase
                        sVec4 colourReal;

                        if (XAI_Check4BigWeapons(pCycle, 23) == -1) {
                            Vec4_Copy(&colourReal, &colour);
                            colourReal.w *= 0.25f;
                        } else {
                            Vec4_Copy(&colourReal, &info->colour);
                            colourReal.w *= 0.25f;
                        }

                        HudItemsIconsDisplayGraphic(pTexture, itemPosition, &colourReal, res, player, pitch, 0.0f, 0.0f, displayedItemNumber);
                    } else if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NO_WEAPON) {
                        sVec4 colourReal;

                        Vec4_Copy(&colourReal, &info->colour);
                        colourReal.w *= 0.25f;

                        HudItemsIconsDisplayGraphic(pTexture, itemPosition, &colourReal, res, player, pitch, 0.0f, 0.0f, displayedItemNumber);
                    } else {
                        HudItemsIconsDisplayGraphic(pTexture, itemPosition,
                                XAI_Check4BigWeapons(pCycle, gItemsVar.secondaryList[ct]) == -1 ? &colour : &res->info.colour, res, player,
                                pitch, 0.0f, 0.0f, displayedItemNumber);
                    }
                }
            }

            fct += 1.0f;
        }
    }
}

sVec4 gABColour = { 1.0f, 0.0f, 0.0f, 1.0f };

/*
================
HudDrawScorerRes

Draws one of the numbers: speed, position, laps, times or kills. All of them turn red while the display shows another bike
================
*/
void HudDrawScorerRes(sHudScorerRes *res, u32 player, f32 pitch)
{
    switch (res->content) {
    case HUD_BAR_CYCLE_SPEED:
        if (res->fontSpace != 0.0f) {
            HudIntegerAlignedMS((int) gHudVar.bike[player].cycleSpeed, res->position.x, res->position.y + pitch, res->pFont, res->fontSpace,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        } else {
            HudIntegerAligned((int) gHudVar.bike[player].cycleSpeed, res->slots, res->position.x, res->position.y + pitch, res->pFont,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        }
        break;

    case HUD_BAR_CYCLE_POSITION: {
        sVec4 colour = res->colour;

        Hud_GlobalColourChange(&colour, HUD_BAR_CYCLE_POSITION, player);
        if (res->fontSpace != 0.0f) {
            HudIntegerAlignedMS(gHudVar.bike[player].cyclePosition, res->position.x, res->position.y + pitch, res->pFont, res->fontSpace, &colour,
                    res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        } else {
            HudIntegerAligned(gHudVar.bike[player].cyclePosition, res->slots, res->position.x, res->position.y + pitch, res->pFont, &colour,
                    res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        }
        break;
    }

    case HUD_NUMBER_BIKES:
        if (res->fontSpace != 0.0f) {
            HudIntegerAlignedMS(gHudVar.bike[player].numBikes, res->position.x, res->position.y + pitch, res->pFont, res->fontSpace,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        } else {
            HudIntegerAligned(gHudVar.bike[player].numBikes, res->slots, res->position.x, res->position.y + pitch, res->pFont,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        }
        break;

    case HUD_BAR_CURRENT_LAP: {
        sVec4 colour = res->colour;

        Hud_GlobalColourChange(&colour, HUD_BAR_CURRENT_LAP, player);
        HudLapAligned(gHudVar.bike[player].currentLap, res->position.x, res->position.y + pitch, res->pFont, &colour, res->hzAlignment,
                res->vtAlignment, res->angle, res->skew, player, 0);
        break;
    }

    case HUD_BAR_LAST_LAP:
        HudLapAligned(gHudVar.bike[player].lastLap, res->position.x, res->position.y + pitch, res->pFont,
                gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player, 0);
        break;

    case HUD_BAR_BEST_LAP:
        HudLapAligned(gHudVar.bike[player].bestLap, res->position.x, res->position.y + pitch, res->pFont,
                gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player, 0);
        break;

    case HUD_NUMBER_LAPS:
        HudLapAligned(gHudVar.numberLaps, res->position.x, res->position.y + pitch, res->pFont, gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour,
                res->hzAlignment, res->vtAlignment, res->angle, res->skew, player, 0);
        break;

    case HUD_BAR_CURRENT_LAP_TIME:
        if (res->fontSpace != 0.0f) {
            HudTimeAlignedMS(gHudVar.bike[player].currentLapTime, res->position.x, res->position.y + pitch, res->pFont,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->fontSpace, res->hzAlignment, res->vtAlignment, res->angle,
                    res->skew, player);
        } else {
            HudTimeAligned(gHudVar.bike[player].currentLapTime, res->position.x, res->position.y + pitch, res->pFont,
                    gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
        }
        break;

    case HUD_BAR_LAST_LAP_TIME:
        if (gHudVar.bike[player].lastLapTime > 0) {
            if (res->fontSpace != 0.0f) {
                HudTimeAlignedMS(gHudVar.bike[player].lastLapTime, res->position.x, res->position.y + pitch, res->pFont,
                        gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->fontSpace, res->hzAlignment, res->vtAlignment, res->angle,
                        res->skew, player);
            } else {
                HudTimeAligned(gHudVar.bike[player].lastLapTime, res->position.x, res->position.y + pitch, res->pFont,
                        gXAI_CYCLE_NUM == 0 ? &res->colour : &gABColour, res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
            }
        }
        break;

    case HUD_BAR_BEST_LAP_TIME:
        if (gHudVar.bike[player].bestLapTime > 0) {
            if (res->fontSpace != 0.0f) {
                sVec4 colour = res->colour;

                Hud_GlobalColourChange(&colour, HUD_BAR_BEST_LAP_TIME, player);
                HudTimeAlignedMS(gHudVar.bike[player].bestLapTime, res->position.x, res->position.y + pitch, res->pFont, &colour, res->fontSpace,
                        res->hzAlignment, res->vtAlignment, res->angle, res->skew, player);
            } else {
                sVec4 colour = res->colour;

                Hud_GlobalColourChange(&colour, HUD_BAR_BEST_LAP_TIME, player);
                HudTimeAligned(gHudVar.bike[player].bestLapTime, res->position.x, res->position.y + pitch, res->pFont, &colour, res->hzAlignment,
                        res->vtAlignment, res->angle, res->skew, player);
            }
        }
        break;

    case HUD_NUMBER_KILLS: {
        sVec4 colour = res->colour;

        Hud_GlobalColourChange(&colour, HUD_NUMBER_KILLS, player);
        HudLapAligned(gHudVar.bike[player].numKills, res->position.x, res->position.y + pitch, res->pFont, &colour, res->hzAlignment,
                res->vtAlignment, res->angle, res->skew, player, 0);
        break;
    }
    }
}

/*
================
HudCheckWeaponEnergyRecharge

How bright the bar of the weapon energy is: it glows while a full-weapon item works. The computer announces it once
================
*/
f32 HudCheckWeaponEnergyRecharge(u32 cycle)
{
    if (!CycleGetCycle(cycle)->items.fullWeapon) {
        if (gHudVar.bike[cycle].weaponRegenFlag && gHudVar.hudPulse[2].value < 1.0f) {
            // the bar goes on glowing until the pulse is through
            return gHudVar.hudPulse[2].value;
        }

        gHudVar.bike[cycle].weaponRegenFlag = 0;
        return 1.0f;
    }

    if (!gHudVar.bike[cycle].weaponRegenFlag) {
        SoundBikeComputerSay(6, 1, 1);
    }

    gHudVar.bike[cycle].weaponRegenFlag = 1;

    return gHudVar.hudPulse[2].value;
}

/*
================
HudCheckWeaponShieldRecharge

How bright the bar of the shield is: it glows while a full-shield item works. The computer announces it once
================
*/
f32 HudCheckWeaponShieldRecharge(u32 cycle)
{
    if (!CycleGetCycle(cycle)->items.fullShield) {
        if (gHudVar.bike[cycle].shieldRegenFlag && gHudVar.hudPulse[2].value < 1.0f) {
            // the bar goes on glowing until the pulse is through
            return gHudVar.hudPulse[2].value;
        }

        gHudVar.bike[cycle].shieldRegenFlag = 0;
        return 1.0f;
    }

    if (!gHudVar.bike[cycle].shieldRegenFlag) {
        SoundBikeComputerSay(7, 1, 1);
    }

    gHudVar.bike[cycle].shieldRegenFlag = 1;

    return gHudVar.hudPulse[2].value;
}

f32 gBarResScaler = 0.66f;
f32 gBarResScalerFP = 0.485f;

/*
================
HudDrawBarRes

Draws one of the bars: revs, weapon energy or shield
================
*/
void HudDrawBarRes(sHudBarRes *res, u32 player, f32 pitch)
{
    f32 barState;
    f32 res_scaler;
    f32 pulse;

    pulse = 1.0f;
    barState = 1.0f;

    if (gHudVar.bike[player].firstPersonMode && gGameVar.raceInfo.numHumanPlayers < 2) {
        res_scaler = gBarResScalerFP;
    } else {
        res_scaler = gBarResScaler;
    }

    switch (res->content) {
    case HUD_BAR_CYCLE_REVS:
        barState = gHudVar.bike[player].cycleRevs;
        break;

    case HUD_BAR_WEAPON_ENERGY:
        pulse = HudCheckWeaponEnergyRecharge(player);
        barState = gHudVar.bike[player].weaponsEnergy * res_scaler;
        break;

    case HUD_BAR_SHIELD_ENERGY:
        pulse = HudCheckWeaponShieldRecharge(player);
        barState = gHudVar.bike[player].shieldEnergy * res_scaler;
        break;
    }

    HudAlignedBarBlock(res, barState, pitch, pulse, player);
}

/*
================
HudAlignedGraphicPulsingFrame

Draws the graphic of a frame, blinking
================
*/
void HudAlignedGraphicPulsingFrame(sHudFrameRes *res, sXTexture *pTexture, sVec4 *color, f32 pitch, sVec2 *offset, u32 speed, u32 player)
{
    f32 w;

    w = color->w;
    color->w *= gHudVar.hudPulse[speed].value;

    HudAlignedGraphic(pTexture, res->position.x + offset->x, res->position.y + offset->y + pitch, res->hzAlignment, res->vtAlignment, color, player);

    color->w = w;
}

/*
================
HudAlignedGraphicRotatedPulsing

Draws a turned graphic of the task, blinking. skew isn't used: the one of res counts
================
*/
void HudAlignedGraphicRotatedPulsing(sHudCritInfo *res, sXTexture *pTexture, sVec4 *color, f32 pitch, u32 speed, f32 skew, u32 player)
{
    f32 w;

    w = color->w;
    color->w *= gHudVar.hudPulse[speed].value;

    HudAlignedRotatedGraphic(pTexture, res, pitch, color, player);

    color->w = w;
}

/*
================
HudAlignedGraphicPulsing

Draws a graphic of the task, blinking
================
*/
void HudAlignedGraphicPulsing(sHudCritRes *res, sXTexture *pTexture, sVec4 *color, f32 pitch, u32 speed, u32 player)
{
    f32 w;
    u32 index;

    w = color->w;
    index = gGameVar.raceInfo.numHumanPlayers < 2 ? 0 : 3;
    color->w *= gHudVar.hudPulse[speed].value;

    HudAlignedGraphic(pTexture, res->info[index].pos.x, res->info[index].pos.y + pitch, res->info[index].hzAlignment,
            res->info[index].vtAlignment, color, player);

    color->w = w;
}

/*
================
HudGetCriteriaResource

The graphics of the tasks for the player's view, or NULL
================
*/
sHudCritRes *HudGetCriteriaResource(u32 player)
{
    if (!gHudVar.pRes) {
        return NULL;
    }

    if (gHudVar.bike[player].firstPersonMode) {
        if (gHudVar.pRes->CriteriaFP) {
            return *gHudVar.pRes->CriteriaFP;
        }
    } else {
        if (gHudVar.pRes->Criteria) {
            return *gHudVar.pRes->Criteria;
        }
    }

    return NULL;
}

/*
================
HudDrawCriteriaData

Draws the title of a player's task and what is left to do for it
================
*/
void HudDrawCriteriaData(sCycle *pCycle, sVec4 *color, f32 pitch)
{
    sHudCritRes *crit_res = HudGetCriteriaResource(pCycle->cycleNo);
    u32 criteria;
    u32 offset;

    if (!crit_res) {
        return;
    }

    offset = gGameVar.raceInfo.numHumanPlayers > 1 ? 3 : 0;

    criteria = pCycle->criteria.info.task;

    switch (criteria) {
    case 0:    // done
        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_COMPLETE].pTextures, color, pitch, 0, pCycle->cycleNo);
        break;
    case CRITERIA_SPEED: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->task_info[HUD_INFO_HIGH_SPEED].pTextures, crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);

        offset++;
        HudIntegerAligned(CriteriaGetHighSpeedTarget(pCycle->criteria.info.value.target.U32), 3, crit_res->info[offset].pos.x,
                crit_res->info[offset].pos.y + pitch, pRes->smallFont, color, crit_res->info[offset].hzAlignment,
                crit_res->info[offset].vtAlignment, crit_res->info[offset].rotate, crit_res->info[offset].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_TEAM: {
        u32 team = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->teams[team].team, crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_RIDER: {
        u32 rider = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->players[rider], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEAT_TEAM: {
        u32 team = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->teams[team].team, crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEAT_RIDER: {
        u32 rider = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->players[rider], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_RIDERS: {
        u32 x_num_riders = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->numbers[x_num_riders], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEST_LAP: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->task_info[HUD_INFO_BEST_LAP].pTextures, crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);

        HudTimeAligned(pCycle->criteria.info.value.target.U32 * 1000, crit_res->info[offset + 1].pos.x, crit_res->info[offset + 1].pos.y + pitch,
                pRes->smallFont, color, crit_res->info[offset + 1].hzAlignment, crit_res->info[offset + 1].vtAlignment,
                crit_res->info[offset + 1].rotate, crit_res->info[offset + 1].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEST_RACE: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->task_info[HUD_INFO_BEST_TIME].pTextures, crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);

        HudTimeAligned((pCycle->criteria.info.value.target.U32 + 100) * 1000, crit_res->info[offset + 1].pos.x,
                crit_res->info[offset + 1].pos.y + pitch, pRes->smallFont, color, crit_res->info[offset + 1].hzAlignment,
                crit_res->info[offset + 1].vtAlignment, crit_res->info[offset + 1].rotate, crit_res->info[offset + 1].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_PLACE: {
        u32 racePos;

        if (pCycle->criteria.info.value.target.U32 > 5) {
            pCycle->criteria.info.value.target.U32 = 5;
        }
        racePos = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->numbers[racePos], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_OBJECTS: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->boards[num], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_ADVERTS: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        offset++;
        HudAlignedGraphic(crit_res->boards[num], crit_res->info[offset].pos.x, crit_res->info[offset].pos.y + pitch,
                crit_res->info[offset].hzAlignment, crit_res->info[offset].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_UNUSED: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicPulsing(crit_res, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0, pCycle->cycleNo);

        HudAlignedGraphic(crit_res->boards[num], crit_res->info[offset + 2].pos.x, crit_res->info[offset + 2].pos.y + pitch,
                crit_res->info[offset + 2].hzAlignment, crit_res->info[offset + 2].vtAlignment, color, pCycle->cycleNo);
        break;
    }
    }
}

/*
================
HudDrawCriteriaDataFP

The same for the view from the bike, where the graphics are turned
================
*/
void HudDrawCriteriaDataFP(sCycle *pCycle, sVec4 *color, f32 pitch)
{
    sHudCritRes *crit_res = HudGetCriteriaResource(pCycle->cycleNo);
    u32 criteria;
    u32 offset;

    if (!crit_res) {
        return;
    }

    offset = gGameVar.raceInfo.numHumanPlayers > 1 ? 3 : 0;

    criteria = pCycle->criteria.info.task;

    switch (criteria) {
    case 0:    // done
        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_COMPLETE].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);
        break;
    case CRITERIA_SPEED: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->task_info[HUD_INFO_HIGH_SPEED].pTextures, &crit_res->info[offset], pitch, color, pCycle->cycleNo);

        offset++;
        HudIntegerAligned(CriteriaGetHighSpeedTarget(pCycle->criteria.info.value.target.U32), 3, crit_res->info[offset].pos.x,
                crit_res->info[offset].pos.y + pitch, pRes->smallFont, color, crit_res->info[offset].hzAlignment,
                crit_res->info[offset].vtAlignment, crit_res->info[offset].rotate, crit_res->info[offset].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_TEAM: {
        u32 team = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->teams[team].team, &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_RIDER: {
        u32 rider = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->players[rider], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEAT_TEAM: {
        u32 team = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->teams[team].team, &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEAT_RIDER: {
        u32 rider = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->players[rider], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_RIDERS: {
        u32 x_num_riders = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->numbers[x_num_riders], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEST_LAP: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->task_info[HUD_INFO_BEST_LAP].pTextures, &crit_res->info[offset], pitch, color, pCycle->cycleNo);

        HudTimeAligned(pCycle->criteria.info.value.target.U32 * 1000, crit_res->info[offset + 1].pos.x, crit_res->info[offset + 1].pos.y + pitch,
                pRes->smallFont, color, crit_res->info[offset + 1].hzAlignment, crit_res->info[offset + 1].vtAlignment,
                crit_res->info[offset + 1].rotate, crit_res->info[offset + 1].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_BEST_RACE: {
        sHudRes *pRes = Hud_GetResource(pCycle->cycleNo);

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->task_info[HUD_INFO_BEST_TIME].pTextures, &crit_res->info[offset], pitch, color, pCycle->cycleNo);

        HudTimeAligned((pCycle->criteria.info.value.target.U32 + 100) * 1000, crit_res->info[offset + 1].pos.x,
                crit_res->info[offset + 1].pos.y + pitch, pRes->smallFont, color, crit_res->info[offset + 1].hzAlignment,
                crit_res->info[offset + 1].vtAlignment, crit_res->info[offset + 1].rotate, crit_res->info[offset + 1].skew, pCycle->cycleNo);
        break;
    }
    case CRITERIA_PLACE: {
        u32 racePos;

        if (pCycle->criteria.info.value.target.U32 > 5) {
            pCycle->criteria.info.value.target.U32 = 5;
        }
        racePos = pCycle->criteria.info.value.target.U32;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_BEAT].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->numbers[racePos], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_OBJECTS: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->boards[num], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_DESTROY_ADVERTS: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->boards[num], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    case CRITERIA_UNUSED: {
        u32 num = pCycle->criteria.info.value.target.U32 - pCycle->criteria.info.value.current.U32 - 1;

        HudAlignedGraphicRotatedPulsing(crit_res->info, crit_res->task_title[eCRIT_TASK_DESTROY].pTextures, color, pitch, 0,
                crit_res->info[offset].skew, pCycle->cycleNo);

        offset++;
        HudAlignedRotatedGraphic(crit_res->boards[num], &crit_res->info[offset], pitch, color, pCycle->cycleNo);
        break;
    }
    }
}

/*
================
HudCalcCriteriaAlpha

How solid the frame of the task is while it fades in or out
================
*/
f32 HudCalcCriteriaAlpha(sCycle *pCycle, sHudFrameRes *pRes, sVec4 *color, u32 flicker)
{
    if (pCycle->criteria.status == CRIT_STATUS_COMPLETE) {
        f32 maxTime = CRIT_COMPLETE_FADETIME;

        if (pCycle->criteria.inRangeTimer > CRIT_COMPLETETIMER_FADEIN) {
            if (flicker) {
                return color->w - pCycle->criteria.inRangeTimer / maxTime;
            }
        } else if (pCycle->criteria.inRangeTimer < CRIT_COMPLETETIMER_FADEOUT) {
            if (flicker) {
                return pCycle->criteria.inRangeTimer / maxTime;
            }
        }
    } else if (pCycle->criteria.objectives) {
        return color->w;
    } else {
        f32 maxTime = CRIT_INRANGETIMER;

        if (pCycle->criteria.inRange && pCycle->criteria.inRangeTimer > 0.0f) {
            if (flicker) {
                return color->w - pCycle->criteria.inRangeTimer / maxTime;
            }
        } else if (pCycle->criteria.inRangeTimer > 0.0f) {
            if (flicker) {
                return pCycle->criteria.inRangeTimer / maxTime;
            }
        }
    }

    return color->w;
}

/*
================
HudDrawCriteriaFrameRes

Draws graphic ct of the frame around the task. flicker chooses the set of graphics that is shown while the task comes or goes, and with it the task
itself is drawn
================
*/
void HudDrawCriteriaFrameRes(sCycle *pCycle, sHudRes *res, u32 ct, u32 flicker, f32 pitch)
{
    sHudFrameRes *pRes;
    sVec2 offset = { 0 };

    if (pCycle->criteria.inRangeTimer > 0.0f) {
        pRes = &res->pFrames[(res->framesNumber - res->frameDoublesNumber) * flicker + ct];
    } else {
        pRes = &res->pFrames[ct + (res->framesNumber - res->frameDoublesNumber)];
    }

    if (pRes->pTexture) {
        Hud_GetGhostOffsetsAlpha(pRes, &offset, pCycle->cycleNo);

        if (pCycle->criteria.inRangeTimer <= 0.0f) {
            if (ct == 2 && Hud_GetCriteriaStatusColour(pCycle, &res->pSonar, &gcol, 0)) {
                HudAlignedGraphicPulsingFrame(pRes, pRes->pTexture, &gcol, pitch, &offset, 0, pCycle->cycleNo);

                gcol.w = HudCalcCriteriaAlpha(pCycle, pRes, &gcol, flicker);
                if (gcol.w > pRes->colour.w) {
                    gcol.w = pRes->colour.w;
                }
            } else {
                gcol.w = HudCalcCriteriaAlpha(pCycle, pRes, &gcol, flicker);
                if (gcol.w > pRes->colour.w) {
                    gcol.w = pRes->colour.w;
                }
                HudAlignedGraphic(pRes->pTexture, pRes->position.x + offset.x, pRes->position.y + offset.y + pitch, pRes->hzAlignment,
                        pRes->vtAlignment, &gcol, pCycle->cycleNo);
            }
        } else {
            gcol.w = HudCalcCriteriaAlpha(pCycle, pRes, &gcol, flicker);
            if (gcol.w > pRes->colour.w) {
                gcol.w = pRes->colour.w;
            }
            HudAlignedGraphic(pRes->pTexture, pRes->position.x + offset.x, pRes->position.y + offset.y + pitch, pRes->hzAlignment,
                    pRes->vtAlignment, &gcol, pCycle->cycleNo);
        }

        if (ct == 0 && flicker) {
            gcol.w = pRes->colour.w;

            if (gHudVar.bike[pCycle->cycleNo].firstPersonMode && gGameVar.raceInfo.numHumanPlayers == 1) {
                HudDrawCriteriaDataFP(pCycle, &gcol, pitch);
            } else {
                HudDrawCriteriaData(pCycle, &gcol, pitch);
            }
        }
    }
}

f32 gPITCH_SCALER = 10.0f;

/*
================
Hud_GetGhostOffsetsAlpha

Sets the colour of a frame's graphic, and how far a ghost of it stands beside it in the view from the bike
================
*/
void Hud_GetGhostOffsetsAlpha(sHudFrameRes *res, sVec2 *offset, u32 player)
{
    if (!gHudVar.bike[player].firstPersonMode) {
        gcol = res->colour;

        offset->x = 0.0f;
        offset->y = 0.0f;
        return;
    }

    if (!res->ghost) {
        gcol = res->colour;

        offset->x = 0.0f;
        offset->y = 0.0f;
        return;
    }

    gcol = res->colour;
    gcol.w = res->colour.w * gALPHA;

    if (res->ghost == 1) {
        offset->x = -8.0f;
        offset->y = -2.0f;
        return;
    }

    if (res->ghost == 2) {
        offset->x = 8.0f;
        offset->y = -2.0f;
        return;
    }

    offset->x = 0.0f;
    offset->y = -4.0f;
}

/*
================
HudDrawFrameRes

Draws the graphic of a frame, or its ghost
================
*/
void HudDrawFrameRes(sHudFrameRes *res, u32 player, u32 ct, f32 pitch)
{
    if (res->pTexture) {
        sVec2 offset;

        Hud_GetGhostOffsetsAlpha(res, &offset, player);
        HudAlignedGraphic(res->pTexture, res->position.x + offset.x, res->position.y + offset.y + pitch, res->hzAlignment, res->vtAlignment, &gcol,
                player);
    }
}

f32 FP_PLAYER_RADIUS_SCALER = 0.95f;
f32 FP_NEMESIS_RADIUS_SCALER = 1.025f;
u32 gIndexOffset = 1;

/*
================
HudRenderMarkerSpritesFP

Draws the players, and the rider who is the target, on the arc that stands for the lap
================
*/
void HudRenderMarkerSpritesFP(sHudRes *pHudRes, u32 arc_length, u32 arcStart, f32 radius, sVec2 *axis, f32 pitch, u32 camera)
{
    sRacePosLineRes *res = pHudRes->pRacePosLine;
    sCycle *pCycle = CycleGetCycle(0);
    u32 task = pCycle->criteria.info.task;
    u32 cycle;
    u32 team;
    f32 pos;
    sVec4 colour;

    if (task == CRITERIA_DESTROY_RIDER || task == CRITERIA_BEAT_RIDER) {
        u32 rider = pCycle->criteria.info.value.target.U32;

        if (!gCycleVar.cycle[rider].raceOver) {
            u32 index;
            f32 x;
            f32 y;

            pos = GetBikeLapPosition(rider);
            if (pos < 0.0f) {
                pos = 0.0f;
            }

            index = arc_length - (u32) (pos * arc_length);
            index += arcStart;

            x = gPSysClass.rotateTable[index].x;
            y = gPSysClass.rotateTable[index].y;

            x *= radius;
            y *= radius;

            x *= FP_NEMESIS_RADIUS_SCALER;
            y *= FP_NEMESIS_RADIUS_SCALER;

            x += axis->x;
            y += axis->y;

            team = gCycleVar.cycle[rider].team;

            colour.x = res->teamColours[team].x;
            colour.y = res->teamColours[team].y;
            colour.z = res->teamColours[team].z;
            colour.w = gHudVar.hudPulse[2].value;

            HudRenderMarkersFP(&pHudRes->pMarkers[0], x, y + pitch, pCycle->criteria.info.value.target.U32, 0, index, &colour);

            colour.w = 0.5f;
            HudRenderMarkersFP(&pHudRes->pMarkers[1], x, y + pitch, pCycle->criteria.info.value.target.U32, 0, index, &colour);
        }
    }

    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        if (!gCycleVar.cycle[cycle].raceOver) {
            u32 index;
            f32 x;
            f32 y;

            pos = GetBikeLapPosition(cycle);
            if (pos < 0.0f) {
                pos = 0.0f;
            }

            index = arc_length - (u32) (pos * arc_length);
            index += arcStart;

            index += gIndexOffset;

            x = gPSysClass.rotateTable[index].x;
            y = gPSysClass.rotateTable[index].y;

            index += 512;
            if (index >= 1024) {
                index -= 1024;
            }

            x *= radius;
            y *= radius;

            x *= FP_PLAYER_RADIUS_SCALER;
            y *= FP_PLAYER_RADIUS_SCALER;

            x += axis->x;
            y += axis->y;

            team = gCycleVar.cycle[cycle].team;

            colour.x = res->teamColours[team].x;
            colour.y = res->teamColours[team].y;
            colour.z = res->teamColours[team].z;
            colour.w = gHudVar.hudPulse[2].value;

            HudRenderMarkersFP(&pHudRes->pMarkers[0], x, y + pitch, cycle, camera, index, &colour);

            colour.w = 0.5f;
            HudRenderMarkersFP(&pHudRes->pMarkers[1], x, y + pitch, cycle, camera, index, &colour);
        }
    }
}

sVec2 gFP_axis = { 256.0f, 750.0f };

/*
================
HudDrawFirstPersonFrameRes

Draws the lap as an arc and all bikes on it
================
*/
void HudDrawFirstPersonFrameRes(sHudRes *pHudRes, u32 player, f32 pitch)
{
    sRacePosLineRes *res = pHudRes->pRacePosLine;
    sVec4 colour = { 0.0f, 1.0f, 1.0f, 0.5f };
    sVec2 s;
    sVec2 e;
    sVec2 axis = gFP_axis;
    f32 radius = 320.0f;
    u32 arc_length = 141;
    u32 team;
    u32 cycle;
    u32 ghost;
    u32 i;

    for (ghost = 0; ghost < 2; ghost++) {
        if (ghost) {
            colour.w = 0.15f;
            radius = 315.0f;
        }

        for (i = 440; i < 440 + 141 - 10; i += 10) {
            s.x = gPSysClass.rotateTable[i].x;
            s.y = gPSysClass.rotateTable[i].y;

            s.x *= radius;
            s.y *= radius;

            s.x += axis.x;
            s.y += axis.y;

            e.x = gPSysClass.rotateTable[i + 10].x;
            e.y = gPSysClass.rotateTable[i + 10].y;

            e.x *= radius;
            e.y *= radius;

            e.x += axis.x;
            e.y += axis.y;

            HudLine(s.x, s.y + pitch, e.x, e.y + pitch, 1.0f, &colour);
        }
    }

    colour.w = 0.5f;

    for (cycle = 0; cycle < gGameVar.raceInfo.numHumanPlayers; cycle++) {
        if (!gCycleVar.cycle[cycle].raceOver) {
            u32 index;
            f32 pos;
            u32 j;

            i = gCycleVar.numCycles - 1;

            for (j = 0; j < gCycleVar.numCycles; j++, i--) {
                sCycle *pCycle = CycleGetCycle(i);

                if (pCycle->status.alive != CYCLE_DEAD) {
                    team = pCycle->team;
                    pos = GetBikeLapPosition(i);
                    if (pos < 0.0f) {
                        pos = 0.0f;
                    }

                    index = arc_length - (u32) (pos * arc_length);
                    index += 440;

                    s.x = gPSysClass.rotateTable[index].x;
                    s.y = gPSysClass.rotateTable[index].y;

                    s.x *= 320.0f;
                    s.y *= 320.0f;

                    s.x += axis.x;
                    s.y += axis.y;

                    s.x -= XTextureGetWidth(res->blob) * 0.5f;
                    s.y -= XTextureGetHeight(res->blob) * 0.5f;

                    HudGraphic(res->blob, NULL, s.x, s.y + pitch, &res->teamColours[team], player);
                }
            }
        }
    }

    HudRenderMarkerSpritesFP(pHudRes, arc_length, 440, 320.0f, &axis, pitch, player);
}

/*
================
HudDrawEdgeFrameRes

Draws the edges of the picture, and the line that shows who is where in the race
================
*/
void HudDrawEdgeFrameRes(sHudRes *pRes, u32 player, f32 pitch)
{
    u32 ct;
    sVec2 offset;
    sVec2 size;

    if (Hud_ResourceCounter(player, 3)) {
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XEnable(X_BLEND);

        XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));

        if (gGameVar.raceInfo.numHumanPlayers > 1) {
            HudDrawHZ_RacePosLineRes(pRes, player, pitch);
            return;
        }

        if (gHudVar.bike[player].firstPersonMode) {
            HudDrawFirstPersonFrameRes(pRes, player, pitch);
            return;
        }

        offset.x = 0.0f;
        offset.y = 0.0f;

        for (ct = 0; ct < pRes->edgesNumber; ct++) {
            sHudFrameRes *res = &pRes->pEdgesFrames[ct];

            if (ct < 4) {
                HudAlignedGraphic(res->pTexture, res->position.x + offset.x, res->position.y + offset.y + pitch, res->hzAlignment, res->vtAlignment,
                        &res->colour, player);
            } else {
                sHudFrameRes *res1 = &pRes->pEdgesFrames[1];
                f32 y;

                y = HudTranslateY(res1->position.y + offset.y + pitch, XTextureGetHeight(res1->pTexture), res1->vtAlignment, player);

                size.x = XTextureGetWidth(res1->pTexture);
                size.y = HudTranslateY(res->position.y + offset.y + pitch, XTextureGetHeight(res->pTexture), res->vtAlignment, player);

                size.y = y - size.y;

                HudAlignedGraphicStretched(res->pTexture, &size, res->position.x + offset.x, res->position.y + offset.y + pitch, res->hzAlignment,
                        res->vtAlignment, &res->colour, player);

                if (gGameVar.raceInfo.numHumanPlayers == 1 && ct == 5) {
                    HudDrawVT_RacePosLineRes(pRes, size.y, res->position.x + offset.x, res->position.y + offset.y + pitch, res->hzAlignment,
                            res->vtAlignment, player, pitch);
                }
            }
        }
    }
}

/*
================
HudGetTargetPositionRel

Where a point stands on the screen, from its place relative to the camera
================
*/
void HudGetTargetPositionRel(sVec2 *pTargetScreenPos, sVec3 *pTargetViewerPos)
{
    f32 fov = XGetFloat(X_FLOAT_FOV);
    f32 aspectRatio = XGetFloat(X_FLOAT_ASPECT_RATIO);
    int width = XGetInteger(X_INTEGER_WIDTH);
    int height = XGetInteger(X_INTEGER_HEIGHT);

    if (pTargetViewerPos->z < 0.000797f) {
        pTargetScreenPos->x = 0.0f;
        pTargetScreenPos->y = 0.0f;
    } else {
        f32 invZ = 1.0f / pTargetViewerPos->z;
        f32 invFovSin = 1.0f / tanf(DEG2RAD(fov * 0.5f));

        pTargetScreenPos->x = pTargetViewerPos->x * invZ * invFovSin * 0.5f * width / aspectRatio;
        pTargetScreenPos->y = -pTargetViewerPos->y * invZ * invFovSin * 0.5f * height;
    }
}

/*
================
HudGetTargetPositionAbs

Where a point of the world stands on the screen
================
*/
void HudGetTargetPositionAbs(sVec2 *pTargetScreenPos, sVec3 *pTargetPos)
{
    sMat43 viewMat;
    sVec3 vRelPos;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    Vec3_MulMat43(&vRelPos, pTargetPos, &viewMat);

    HudGetTargetPositionRel(pTargetScreenPos, &vRelPos);
}

/*
================
HudDrawTargetSystemXMD

Draws the sight for the secondary weapon the player holds, made of three models. The large one leans with the bike, the other two against it
================
*/
void HudDrawTargetSystemXMD(sHudTargetSystemRes *res, sCycle *pCycle)
{
    if (pCycle->items.secondaryHeld != ITEM_NONE && pCycle->items.secondaryHeld < ITEM_FULLSHIELD) {
        f32 horizontAngle = HudGetCycleHorizontAngle(pCycle);
        f32 scale;

        switch (gGameVar.raceInfo.numHumanPlayers) {
        case 1:
            scale = 1.0f;
            break;
        case 2:
        case 3:
        case 4:
            scale = 0.5f;
            break;
        }

        XMatrixMode(X_MODEL);
        XLoadIdentity();

        XMatrixMode(X_VIEW);
        XPushMatrix();
        XLoadIdentity();

        XTranslate(0.0f, 0.0f, 0.32f);
        XScale(scale, scale, scale);
        XRotate(horizontAngle, 0.0f, 0.0f, 1.0f);

        XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 0.0f, 0.0f, 0, 128, 128);
        XLight(X_LIGHT0, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        XLight(X_LIGHT1, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        XLight(X_LIGHT2, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0);

        XEnable(X_LIGHTING);
        XRenderObject(res->pLargeTargetXMD);
        XDisable(X_LIGHTING);

        XMatrixMode(X_VIEW);
        XLoadIdentity();

        XTranslate(0.0f, 0.0f, 0.32f);
        XScale(scale, scale, scale);
        XRotate(-horizontAngle, 0.0f, 0.0f, 1.0f);

        XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 0.0f, 0.0f, 0, 255, 255);

        XEnable(X_LIGHTING);
        XRenderObject(res->pOuterTargetXMD);
        XRenderObject(res->pInnerTargetXMD);
        XDisable(X_LIGHTING);

        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
HudPlayerInit

Clears what the display knows about each player's items
================
*/
void HudPlayerInit(void)
{
    u32 ct;

    for (ct = 0; ct < 4; ct++) {
        gHudVar.bike[ct].markerPosition = -1.0f;
        gHudVar.bike[ct].selectedItem = -1;
        gHudVar.bike[ct].isItemActive = 0;
    }
}

/*
================
HudRenderTargetSprite

Draws a graphic at a place of the world, turned to the camera. z gives its size: the further away, the smaller
================
*/
void HudRenderTargetSprite(sXTexture *pTexture, sVec3 *pos, sVec3 *offset, sVec4 *colour, f32 z, u32 camNum)
{
    sVec3 vector;
    sMat43 viewMat;
    sVec2 originOffset;
    u32 HudColour;
    f32 fovScale;

    fovScale = WeatherGetFOVValue(gXG4CameraVar.XG4Camera[camNum].fov);
    z *= fovScale;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    XPushMatrix();
    XLoadIdentity();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    XEnable(X_CLIPPING);
    XDisable(X_DEPTH_TEST);

    Vec3_Add(&vector, offset, pos);
    Vec3_MulMat43(&vector, &vector, &viewMat);

    XSetTexture(0, pTexture);

    originOffset.x = XTextureGetWidth(pTexture) * 0.5f;
    originOffset.y = XTextureGetHeight(pTexture) * 0.5f;

    vector.x = vector.x * (z / vector.z);
    vector.y = vector.y * (z / vector.z);

    HudXYZs[0].x = vector.x - originOffset.x;
    HudXYZs[0].y = vector.y + originOffset.y;
    HudXYZs[0].z = z;

    HudXYZs[1].x = vector.x - originOffset.y;
    HudXYZs[1].y = vector.y - originOffset.x;
    HudXYZs[1].z = z;

    HudXYZs[2].x = vector.x + originOffset.y;
    HudXYZs[2].y = vector.y + originOffset.x;
    HudXYZs[2].z = z;

    HudXYZs[3].x = vector.x + originOffset.x;
    HudXYZs[3].y = vector.y - originOffset.y;
    HudXYZs[3].z = z;

    HudColour = (int) colour->x | ((int) colour->y << 8) | ((int) colour->z << 16) | ((int) colour->w << 24);

    HudRGBAs[0] = HudColour;
    HudRGBAs[1] = HudColour;
    HudRGBAs[2] = HudColour;
    HudRGBAs[3] = HudColour;

    HudUVs[0].x = 0.0f;
    HudUVs[0].y = 1.0f;

    HudUVs[1].x = 0.0f;
    HudUVs[1].y = 0.0f;

    HudUVs[2].x = 1.0f;
    HudUVs[2].y = 1.0f;

    HudUVs[3].x = 1.0f;
    HudUVs[3].y = 0.0f;

    HudEdges[0] = 1;
    HudEdges[1] = 0;
    HudEdges[2] = 0;
    HudEdges[3] = 0;

    XVertexPointer((f32 *) HudXYZs, sizeof(sVec3));
    XColorPointer((u8 *) HudRGBAs, sizeof(s32));
    XTexCoordPointer(0, (f32 *) HudUVs, sizeof(sVec2));
    XEdgeFlagPointer((s8 *) HudEdges, sizeof(u8));

    XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XEnable(X_DEPTH_TEST);
    XPopMatrix();
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
HudRenderTargetSpriteRotated

The same, turned by an angle in 1024ths of a turn
================
*/
void HudRenderTargetSpriteRotated(sXTexture *pTexture, sVec3 *pos, sVec3 *offset, sVec4 *colour, f32 z, u32 angle, u32 camNum)
{
    sVec3 vector;
    sMat43 viewMat;
    sVec2 originOffset;
    f32 sizeX;
    f32 sizeY;
    f32 sd;
    f32 cd;
    u32 HudColour;
    f32 fovScale;

    fovScale = WeatherGetFOVValue(gXG4CameraVar.XG4Camera[camNum].fov);
    z *= fovScale;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    XPushMatrix();
    XLoadIdentity();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    XEnable(X_CLIPPING);
    XDisable(X_DEPTH_TEST);
    XEnable(X_BLEND);

    Vec3_Add(&vector, offset, pos);
    Vec3_MulMat43(&vector, &vector, &viewMat);

    XSetTexture(0, pTexture);
    XTexClamp(X_CLAMP_CLAMP);

    sizeX = XTextureGetWidth(pTexture) * 0.5f;
    sizeY = XTextureGetHeight(pTexture) * 0.5f;

    sd = gPSysClass.rotateTable[angle].x;
    cd = gPSysClass.rotateTable[angle].y;

    originOffset.x = cd * sizeX + -sd * sizeX;
    originOffset.y = sd * sizeY + cd * sizeY;

    vector.x = vector.x * (z / vector.z);
    vector.y = vector.y * (z / vector.z);

    HudXYZs[0].x = vector.x - originOffset.x;
    HudXYZs[0].y = vector.y + originOffset.y;
    HudXYZs[0].z = z;

    HudXYZs[1].x = vector.x - originOffset.y;
    HudXYZs[1].y = vector.y - originOffset.x;
    HudXYZs[1].z = z;

    HudXYZs[2].x = vector.x + originOffset.y;
    HudXYZs[2].y = vector.y + originOffset.x;
    HudXYZs[2].z = z;

    HudXYZs[3].x = vector.x + originOffset.x;
    HudXYZs[3].y = vector.y - originOffset.y;
    HudXYZs[3].z = z;

    HudColour = (u8) colour->x | ((u8) colour->y << 8) | ((u8) colour->z << 16) | ((u8) colour->w << 24);

    HudRGBAs[0] = HudColour;
    HudRGBAs[1] = HudColour;
    HudRGBAs[2] = HudColour;
    HudRGBAs[3] = HudColour;

    HudUVs[0].x = 0.0f;
    HudUVs[0].y = 0.0f;

    HudUVs[1].x = 1.0f;
    HudUVs[1].y = 0.0f;

    HudUVs[2].x = 0.0f;
    HudUVs[2].y = 1.0f;

    HudUVs[3].x = 1.0f;
    HudUVs[3].y = 1.0f;

    HudEdges[0] = 1;
    HudEdges[1] = 0;
    HudEdges[2] = 0;
    HudEdges[3] = 0;

    XVertexPointer((f32 *) HudXYZs, sizeof(sVec3));
    XColorPointer((u8 *) HudRGBAs, sizeof(s32));
    XTexCoordPointer(0, (f32 *) HudUVs, sizeof(sVec2));
    XEdgeFlagPointer((s8 *) HudEdges, sizeof(u8));

    XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XEnable(X_DEPTH_TEST);
    XPopMatrix();
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

f32 Xoffset = 6.0f;
f32 Yoffset = 3.0f;
f32 Zoffset = 20.0f;
f32 gAB_rotationSpeed = 0.5f;
f32 gyoffset = 2.0f;
f32 gTargetScaler = 850.0f;

/*
================
HudDrawTargetBikeIcon

Marks a bike in front of the player, unless it is the first bike: white for a grudge (index 1), red for the target of the task (index 0)
================
*/
void HudDrawTargetBikeIcon(sHudTargetSystemRes *res, sCycle *pCycle, u32 target, u32 index)
{
    if (target) {
        sVec3 pos = { gCycleVar.cycle[target].pos.x, gCycleVar.cycle[target].pos.y, gCycleVar.cycle[target].pos.z };
        f32 distance = Vec3_SquareDistance(&pos, &gXG4CameraVar.XG4Camera[0].pos);

        if (distance > CRIT_INRANGE_DISTANCE) {
            return;
        } else {
            sVec3 dir = { 0.0f, 0.0f, 1.0f };
            sVec3 bike2target;

            Vec3_Sub(&bike2target, &pos, &pCycle->pos);
            Vec3_Norm(&bike2target);

            Vec3_MulMat(&dir, &dir, &pCycle->weaponInfo.mat);

            if (Vec3_Dot(&dir, &bike2target) > 0.0f) {
                sVec4 colour;
                sVec3 offset;
                f32 targetZ = gTargetScaler;
                f32 cull_dist = 100.0f;

                if (index) {
                    colour.x = 255.0f;
                    colour.y = 255.0f;
                    colour.z = 255.0f;
                    colour.w = 255.0f;
                } else {
                    colour.x = 255.0f;
                    colour.y = 0.0f;
                    colour.z = 0.0f;
                    colour.w = 255.0f;
                }

                if (distance > cull_dist) {
                    colour.w *= 1.0f - (distance - cull_dist) / (CRIT_INRANGE_DISTANCE - cull_dist);
                }
                targetZ += targetZ * (distance / CRIT_INRANGE_DISTANCE) * 3.0f;

                Vec3_Copy(&offset, &gAIVar.raceAIBikeDetails[target].track_normal);
                Vec3_Scale(&offset, gyoffset);

                HudRenderTargetSprite(res->NemesisTarget[0], &pos, &offset, &colour, targetZ, pCycle->pPlayer->playerNo);
            }
        }
    }
}

/*
================
Hud_TargetNemisis

Marks the riders that the player's task is about
================
*/
void Hud_TargetNemisis(sHudTargetSystemRes *res, sCycle *pCycle)
{
    f32 timeLastDiff;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER) {
        if (gGameVar.raceInfo.numHumanPlayers < 2) {
            timeLastDiff = gGameVar.gameTimeMS - pCycle->targetInfo.targetLastTime[0];
            pCycle->targetInfo.angle[0] += gAB_rotationSpeed * timeLastDiff;
            while (pCycle->targetInfo.angle[0] > 1024.0f) {
                pCycle->targetInfo.angle[0] -= 1024.0f;
            }

            if (pCycle->criteria.objectives) {
                if (pCycle->criteria.objectives == CRITERIA_DESTROY_RIDER || pCycle->criteria.objectives == CRITERIA_DESTROY_TEAM
                        || pCycle->criteria.objectives == CRITERIA_BEAT_RIDER || pCycle->criteria.objectives == CRITERIA_BEAT_TEAM) {
                    switch (pCycle->criteria.info.task) {
                    case 0x80:
                    case 0x200:
                        HudDrawTargetBikeIcon(res, pCycle, pCycle->criteria.info.value.target.U32, 0);
                        break;
                    case 0x40:
                    case 0x100: {
                        u32 i;

                        for (i = 0; i < gGameVar.raceInfo.numTotalPlayers; i++) {
                            sCycle *pTarget = CycleGetCycle(i);

                            if (!pTarget->status.alive) {
                                if (pTarget->team == pCycle->criteria.info.value.target.U32) {
                                    HudDrawTargetBikeIcon(res, pCycle, i, 0);
                                }
                            }
                        }
                        break;
                    }
                    }
                }
            }
        }
    }
}

f32 gHudHeatSeekerAngle = 0.0f;

/*
================
Hud_InitHeatSeekerTargets

Puts one of the six marks of the heat seekers on its place in the circle in front of the camera
================
*/
void Hud_InitHeatSeekerTargets(sHudTargetSystemRes *res, sCycle *pCycle, u32 i, f32 pitch)
{
    if (!pCycle->targetInfo.info[i].flag) {
        sVec3 vector = { gXG4CameraVar.XG4Camera[pCycle->cycleNo].pos.x, gXG4CameraVar.XG4Camera[pCycle->cycleNo].pos.y,
                         gXG4CameraVar.XG4Camera[pCycle->cycleNo].pos.z };
        sMat33 mat;
        sVec3 pos;
        f32 cd;
        f32 sd;
        f32 circle_size = 2.5f;
        f32 angle;

        angle = i * (1024.0f / 6.0f) + gHudHeatSeekerAngle;

        while (angle >= 1024.0f) {
            angle -= 1024.0f;
        }

        circle_size = circle_size / WeatherGetFOVValue(gXG4CameraVar.XG4Camera[pCycle->cycleNo].fov);

        sd = gPSysClass.rotateTable[(int) angle].x;
        cd = gPSysClass.rotateTable[(int) angle].y;

        memcpy(&mat, &gXG4CameraVar.XG4Camera[pCycle->cycleNo].mat, sizeof(mat));
        Mat33_Transpose(&mat);

        pos.x = circle_size * cd;
        pos.y = circle_size * sd + pitch * -0.05f;
        pos.z = 20.0f;

        Vec3_MulMat(&pCycle->targetInfo.info[i].currpos, &pos, &mat);
        Vec3_Add(&pCycle->targetInfo.info[i].currpos, &vector, &pCycle->targetInfo.info[i].currpos);

        pCycle->targetInfo.info[i].flag = 1;
    }
}

f32 gHudTargetScaleFactor = 10.0f;
f32 HudHS_Scaler = 1.5f;
sVec4 gtgt = { 255.0f, 255.0f, 255.0f, 255.0f };

/*
================
HudDrawTargetHeatSeekers

Moves a mark towards its target and draws it: red on the target, else in the colour for a mark on its way
================
*/
void HudDrawTargetHeatSeekers(sHudTargetSystemRes *res, sCycle *pCycle, sVec3 *target, u32 index, f32 pitch)
{
    sVec4 colour;
    sVec3 offset = { 0 };
    f32 dot = 0.0f;

    if (target) {
        sVec3 dir = { 0.0f, 0.0f, 1.0f };
        sVec3 bike2target;

        Vec3_Sub(&bike2target, target, &pCycle->pos);
        Vec3_Norm(&bike2target);

        Vec3_MulMat(&dir, &dir, &pCycle->weaponInfo.mat);

        dot = Vec3_Dot(&dir, &bike2target);

        if (dot > 0.0f) {
            sVec3 dir;

            Vec3_Sub(&dir, target, &pCycle->targetInfo.info[index].currpos);

            if (Vec3_LenSquared(&dir) > gHudTargetScaleFactor * gHudTargetScaleFactor) {
                colour = gtgt;

                Vec3_Norm(&dir);
                Vec3_Scale(&dir, gHudTargetScaleFactor);
                Vec3_Add(&pCycle->targetInfo.info[index].currpos, &pCycle->targetInfo.info[index].currpos, &dir);
            } else {
                colour.x = 128.0f;
                colour.y = 0.0f;
                colour.z = 0.0f;
                colour.w = 128.0f;

                Vec3_Copy(&pCycle->targetInfo.info[index].currpos, target);
            }
        }
    }

    if (dot <= 0.0f) {
        colour.x = 0.0f;
        colour.y = 128.0f;
        colour.z = 128.0f;
        colour.w = 128.0f;

        pCycle->targetInfo.info[index].flag = 0;
        Hud_InitHeatSeekerTargets(res, pCycle, index, pitch);
    }

    HudRenderTargetSpriteRotated(res->pSmallTargets[pCycle->items.primaryHeld], &pCycle->targetInfo.info[index].currpos, &offset, &colour,
            HudHS_Scaler * 500.0f, (int) pCycle->targetInfo.angle[1], pCycle->pPlayer->playerNo);
}

f32 gHudDebugScaler = 2.0f;

/*
================
HudDraw_DebugCycleRacePos

Marks each bike in sight with its place in the race
================
*/
void HudDraw_DebugCycleRacePos(sHudCritRes *res, sCycle *pCycle)
{
    sVec4 colour;
    sVec3 offset = { 0 };
    u32 i;

    for (i = 0; i < CycleGetNumCycles(); i++) {
        sVec3 dir = { 0.0f, 0.0f, 1.0f };
        sVec3 bike2target;
        sVec3 *target;

        target = &CycleGetCycle(gAIVar.raceOrder[i])->pos;

        Vec3_Sub(&bike2target, target, &pCycle->pos);
        Vec3_Norm(&bike2target);

        Vec3_MulMat(&dir, &dir, &pCycle->weaponInfo.mat);

        if (Vec3_Dot(&dir, &bike2target) > 0.0f) {
            colour.x = 255.0f;
            colour.y = 255.0f;
            colour.z = 255.0f;
            colour.w = 255.0f;

            HudRenderTargetSprite(res->debug[i], target, &offset, &colour, gHudDebugScaler * 500.0f, pCycle->pPlayer->playerNo);
        }
    }
}

/*
================
HudDraw_DebugCycleNumbering

Marks each bike in sight with its number
================
*/
void HudDraw_DebugCycleNumbering(sHudCritRes *res, sCycle *pCycle)
{
    sVec4 colour;
    u32 i;

    if (res) {
        for (i = 0; i < CycleGetNumCycles(); i++) {
            if (!CycleGetCycle(i)->status.alive) {
                sVec3 dir = { 0.0f, 0.0f, 1.0f };
                sVec3 bike2target;

                Vec3_Sub(&bike2target, &CycleGetCycle(i)->pos, &pCycle->pos);
                Vec3_Norm(&bike2target);

                Vec3_MulMat(&dir, &dir, &pCycle->weaponInfo.mat);

                if (Vec3_Dot(&dir, &bike2target) > 0.0f) {
                    colour.x = 255.0f;
                    colour.y = 0.0f;
                    colour.z = 0.0f;
                    colour.w = 255.0f;

                    HudRenderTargetSprite(res->debug[i], &CycleGetCycle(i)->pos, &gAIVar.raceAIBikeDetails[i].track_normal, &colour,
                            gHudDebugScaler * 500.0f, pCycle->pPlayer->playerNo);
                }
            }
        }
    }
}

f32 gHudHeatSeekerRotSpeed = 0.25f;

/*
================
Hud_TargetHeatSeeker

Draws the six marks of the heat seekers. Those without a target circle in front of the camera
================
*/
void Hud_TargetHeatSeeker(sHudTargetSystemRes *res, sCycle *pCycle, f32 pitch)
{
    sVec3 *pTargetPos;
    u32 i;
    f32 timeLastDiff;

    timeLastDiff = gGameVar.gameTimeMS - pCycle->targetInfo.targetLastTime[0];

    if (pCycle->targetInfo.info[0].flag) {
        Hud_CheckFireDelay(pCycle, 0);
    }

    for (i = 0; i < 6; i++) {
        pTargetPos = NULL;

        Hud_InitHeatSeekerTargets(res, pCycle, i, pitch);

        if (pCycle->weaponInfo.lockOnHim[i].pTarget) {
            switch (pCycle->weaponInfo.lockOnHim[i].type) {
            case 0: {
                sDestructInstance *pInstance = pCycle->weaponInfo.lockOnHim[i].pTarget;

                pTargetPos = &pInstance->pos;
                break;
            }
            case 1: {
                sObject *pObject = pCycle->weaponInfo.lockOnHim[i].pTarget;

                pTargetPos = &pObject->pos;
                break;
            }
            case 2: {
                sWeaponLev_Instance *pInstance = pCycle->weaponInfo.lockOnHim[i].pTarget;

                pTargetPos = &pInstance->pos;
                break;
            }
            case 3: {
                sCycle *pTarget = pCycle->weaponInfo.lockOnHim[i].pTarget;

                pTargetPos = &pTarget->pos;
                break;
            }
            }
        }

        HudDrawTargetHeatSeekers(res, pCycle, pTargetPos, i, pitch);
    }

    gHudHeatSeekerAngle += gHudHeatSeekerRotSpeed * timeLastDiff;
    if (gHudHeatSeekerAngle >= 1024.0f) {
        gHudHeatSeekerAngle = 0.0f;
    }
}

f32 gHudDS_ColScaler = 0.0f;
f32 gHudDS_SizeScaler = 0.0f;
sVec3 *pLastDeathStrikeTarget = NULL;

/*
================
HudTargetDeathStrike

The mark on the target of a death strike grows and comes up again and again
================
*/
void HudTargetDeathStrike(sHudTargetSystemRes *res, sCycle *pCycle)
{
    sVec3 *pTargetPos = pCycle->items.pSecondary->pTargetPos;

    if (pTargetPos) {
        sVec3 dir = { 0.0f, 0.0f, 1.0f };
        sVec3 bike2target;

        if (pTargetPos != pLastDeathStrikeTarget) {
            gHudDS_ColScaler = 0.0f;
            gHudDS_SizeScaler = 0.05f;
        }

        pLastDeathStrikeTarget = pTargetPos;

        Vec3_Sub(&bike2target, pTargetPos, &pCycle->pos);
        Vec3_Norm(&bike2target);

        Vec3_MulMat(&dir, &dir, &pCycle->weaponInfo.mat);

        if (Vec3_Dot(&dir, &bike2target) > 0.0f) {
            sVec3 offset = { 0 };
            sVec4 colour;
            f32 targetZ = gHudDS_SizeScaler * 500.0f;

            colour.x = 150.0f;
            colour.y = 150.0f;
            colour.z = 205.0f;
            colour.w = 255.0f;

            if (gHudDS_ColScaler <= 1.0f) {
                colour.w = gHudDS_ColScaler * 255.0f;
            }

            HudRenderTargetSpriteRotated(res->pSmallTargets[pCycle->items.primaryHeld], pTargetPos, &offset, &colour, targetZ,
                    (int) pCycle->targetInfo.angle[0], pCycle->pPlayer->playerNo);
        }

        gHudDS_SizeScaler += 0.075f;
        if (gHudDS_SizeScaler >= 1.5f) {
            gHudDS_SizeScaler = 1.5f;
        }

        gHudDS_ColScaler += 0.05f;
        if (gHudDS_ColScaler >= 100.0f) {
            gHudDS_ColScaler = 0.0f;
        }
    }
}

/*
================
Hud_CheckFireDelay

Turns the mark of the primary (0) or secondary (1) weapon while the weapon can fire
================
*/
void Hud_CheckFireDelay(sCycle *pCycle, u8 PrimSec)
{
    u32 time = gGameVar.gameTimeMS;
    u32 interval;

    if (PrimSec && pCycle->items.pSecondary) {
        interval = time - pCycle->items.pSecondary->timeFirePressedPrev;

        if (interval > pCycle->items.pSecondary->fireInterval) {
            f32 timeLastDiff = time - pCycle->targetInfo.targetLastTime[2];

            pCycle->targetInfo.angle[2] += gAB_rotationSpeed * timeLastDiff;
            while (pCycle->targetInfo.angle[2] > 1024.0f) {
                pCycle->targetInfo.angle[2] -= 1024.0f;
            }

            pCycle->targetInfo.targetLastTime[2] = gGameVar.gameTimeMS;
        } else {
            pCycle->targetInfo.targetLastTime[2] = time;
        }
    } else if (pCycle->items.pPrimary) {
        interval = time - pCycle->items.pPrimary->timeFirePressedPrev;

        if (interval > pCycle->items.pPrimary->fireInterval) {
            f32 timeLastDiff = gGameVar.gameTimeMS - pCycle->targetInfo.targetLastTime[1];

            pCycle->targetInfo.angle[1] += gAB_rotationSpeed * timeLastDiff;
            while (pCycle->targetInfo.angle[1] > 1024.0f) {
                pCycle->targetInfo.angle[1] -= 1024.0f;
            }

            pCycle->targetInfo.targetLastTime[1] = gGameVar.gameTimeMS;
        } else {
            pCycle->targetInfo.targetLastTime[1] = time;
        }
    }
}

/*
================
HudDrawTargetSystem

Draws the sight of the weapon that is ready
================
*/
void HudDrawTargetSystem(sHudTargetSystemRes *res, sCycle *pCycle, f32 pitch)
{
    u8 scissor = 1;

    Hud_TargetNemisis(res, pCycle);
    Hud_TargetAdboards(res, pCycle);

    if (pCycle->items.active) {
        switch (gGameVar.raceInfo.numHumanPlayers) {
        case 2:
            if (pCycle->cycleNo != 0) {
                XScissor(0, XGetInteger(X_INTEGER_HEIGHT) / 2, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT) / 2);
            }
            break;
        case 3:
            if (pCycle->cycleNo == 2) {
                XScissor(0, XGetInteger(X_INTEGER_HEIGHT) / 2, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT) / 2);
            }
            break;
        case 4:
            if (pCycle->cycleNo > 1) {
                XScissor(0, XGetInteger(X_INTEGER_HEIGHT) / 2, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT) / 2);
            }
            break;
        default:
            scissor = 0;
            break;
        }

        if (!gScriptVar.pGameVarStruct->HudCompass) {
            if (pCycle->items.secondaryHeld == WEAPON_DEATHSTRIKE && pCycle->items.secondaryActive) {
                Hud_CheckFireDelay(pCycle, 1);
                HudTargetDeathStrike(res, pCycle);
            } else if (pCycle->items.secondaryActive && pCycle->items.secondaryHeld < ITEM_FULLSHIELD
                    && res->pSmallTargets[pCycle->items.secondaryHeld]) {
                sVec4 colour = gtgt;
                sVec3 offset = { 0.0f, 0.0f, 60.0f };

                Vec3_MulMat(&offset, &offset, &pCycle->weaponInfo.mat);

                if (res->pSmallTargets[pCycle->items.secondaryHeld]) {
                    Hud_CheckFireDelay(pCycle, 1);

                    HudRenderTargetSpriteRotated(res->pSmallTargets[pCycle->items.secondaryHeld], &pCycle->pos, &offset, &colour, 500.0f,
                            (int) pCycle->targetInfo.angle[2], pCycle->pPlayer->playerNo);
                }
            } else if (pCycle->items.primaryHeld == WEAPON_ROCKET3) {
                Hud_TargetHeatSeeker(res, pCycle, pitch);
            } else if (pCycle->items.primaryHeld != ITEM_NONE) {
                sVec4 colour = gtgt;
                sVec3 offset;

                if (pCycle->items.targetMode == 2) {
                    offset.x = 0.0f;
                    offset.y = 0.0f;
                    offset.z = gHudVar.bike[pCycle->cycleNo].targetOffset
                               + gHudVar.bike[pCycle->cycleNo].targetOffsetStep * gHudVar.bike[pCycle->cycleNo].targetStep;
                } else if (pCycle->items.targetMode == 1) {
                    sVec3 offset2 = { 0.0f, 0.0f, 200.0f };

                    Vec3_Sub(&offset, &CycleGetCycle(pCycle->items.target)->pos, &pCycle->pos);
                    Vec3_MulMatTransp(&offset, &offset, &pCycle->weaponInfo.mat);

                    Vec3_SubEq(&offset2, &offset);
                    Vec3_Scale(&offset2, gHudVar.bike[pCycle->cycleNo].targetStep);
                    Vec3_AddEq(&offset, &offset2);

                    offset.x = 0.0f;
                    offset.y = 0.0f;
                } else if (pCycle->items.targetMode == 3) {
                    Vec3_Sub(&offset, &CycleGetCycle(pCycle->items.target)->pos, &pCycle->pos);
                    Vec3_MulMatTransp(&offset, &offset, &pCycle->weaponInfo.mat);

                    offset.x = 0.0f;
                    offset.y = 0.0f;
                } else {
                    Vec3_Set(&offset, 0.0f, 0.0f, 200.0f);
                }

                Vec3_MulMat(&offset, &offset, &pCycle->weaponInfo.mat);

                XDepthMask(false);

                if (res->pSmallTargets[pCycle->items.primaryHeld]) {
                    Hud_CheckFireDelay(pCycle, 0);

                    HudRenderTargetSpriteRotated(res->pSmallTargets[pCycle->items.primaryHeld], &pCycle->pos, &offset, &colour,
                            gGameVar.raceInfo.numHumanPlayers > 1 ? 700.0f : 500.0f, (int) pCycle->targetInfo.angle[1],
                            pCycle->pPlayer->playerNo);
                }
            }
        }

        if (pCycle->items.secondaryHeld != WEAPON_DEATHSTRIKE) {
            pLastDeathStrikeTarget = NULL;
        }

        pCycle->targetInfo.targetLastTime[0] = gGameVar.gameTimeMS;

        if (scissor) {
            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
        }
    }
}

f32 translateX = 0.055f;
f32 translateY = 0.06f;
f32 translateZ = 0.32f;
f32 scale2 = 0.0125f;
f32 angle = 0.0f;
f32 gRotateSpeedIncrementor = 0.1f;
u32 gHudTimeLast = 0;
f32 gCounter = 0.0f;
u32 HUD_SONAR_FADE_TIME = 2500;

/*
================
Hud_GetPlayerSonarColour

Red, orange or green by the energy of the shield. The answer is 1 for orange only, and nobody reads it
================
*/
u8 Hud_GetPlayerSonarColour(sCycle *pCycle, sVec4 *colour)
{
    f32 frac = pCycle->status.shieldEnergy * 0.2f;

    if (frac <= 30.0f) {
        colour->x = 1.0f;
        colour->y = 0.0f;
        colour->z = 0.0f;
        colour->w = 1.0f;
    } else if (frac <= 60.0f) {
        colour->x = 1.0f;
        colour->y = 0.5f;
        colour->z = 0.0f;
        colour->w = 1.0f;

        return 1;
    } else {
        colour->x = 0.0f;
        colour->y = 1.0f;
        colour->z = 0.0f;
        colour->w = 1.0f;
    }

    return 0;
}

f32 gFRAC_TASK_SCALER = 0.8f;

/*
================
Hud_GetPieColour

Red, orange or green by how much of the target is destroyed. The answer is 1 for red
================
*/
u8 Hud_GetPieColour(sCycle *pCycle, f32 frac_damage, sHudSonarRes *res, sVec4 *colour, s32 player)
{
    if (frac_damage >= 0.6f) {
        colour->x = 1.0f;
        colour->y = 0.0f;
        colour->z = 0.0f;
        colour->w = 1.0f;

        return 1;
    } else if (frac_damage >= 0.3f) {
        colour->x = 1.0f;
        colour->y = 0.5f;
        colour->z = 0.0f;
        colour->w = 1.0f;
    } else {
        colour->x = 0.0f;
        colour->y = 1.0f;
        colour->z = 0.0f;
        colour->w = 1.0f;
    }

    return 0;
}

/*
================
Hud_GetCriteriaStatusColour

Red, orange or green by how much of the task is done. The answer is 1 for red
================
*/
u8 Hud_GetCriteriaStatusColour(sCycle *pCycle, sHudSonarRes *res, sVec4 *colour, s32 player)
{
    f32 frac_task_complete = 0.0f;
    sCriteriaInfo *info = &pCycle->criteria.info;

    switch (info->task) {
    case 1:
    case 2:
    case 8:
    case 0x100:
    case 0x400:
    case 0x800:
    case 0x1000:
    case 0x2000:
    case 0x4000: {
        f32 current = info->value.current.U32;
        f32 target = info->value.target.U32;

        if (target == 0.0f) {
            frac_task_complete = 0.0f;
        } else {
            frac_task_complete = current / target;
        }
        break;
    }
    case 0x10: {
        f32 current = info->value.current.U32;
        f32 target = CriteriaGetHighSpeedTarget(info->value.target.U32);

        frac_task_complete = target != 0.0f ? current / target : 0.0f;
        frac_task_complete *= gFRAC_TASK_SCALER;
        break;
    }
    case 0x200: {
        sCycle *pTarget = CycleGetCycle(info->value.target.U32);

        frac_task_complete = 1.0f - pTarget->status.shieldEnergy / pTarget->status.shieldMax;
        break;
    }
    case 0x40:
    case 0x80:
        frac_task_complete = (f32) gAIVar.raceAIBikeDetails[pCycle->cycleNo].lapNo / (f32) gGameVar.raceInfo.numLaps;
        break;
    case 4:
    case 0x20:
        break;
    }

    if (frac_task_complete >= 0.6f) {
        colour->x = 1.0f;
        colour->y = 0.0f;
        colour->z = 0.0f;
        colour->w = 0.5f;

        return 1;
    } else if (frac_task_complete >= 0.3f) {
        colour->x = 1.0f;
        colour->y = 0.5f;
        colour->z = 0.0f;
        colour->w = 0.5f;
    } else {
        colour->x = 0.0f;
        colour->y = 1.0f;
        colour->z = 0.0f;
        colour->w = 1.0f;
    }

    return 0;
}

/*
================
Hud_GetCriteriaStatusFrac

How much of the task is done, from 0 to 1
================
*/
f32 Hud_GetCriteriaStatusFrac(sCycle *pCycle, sHudSonarRes *res)
{
    f32 frac_task_complete = 0.0f;
    sCriteriaInfo *info = &pCycle->criteria.info;

    switch (info->task) {
    case 1:
    case 2:
    case 8:
    case 0x400:
    case 0x800:
    case 0x1000:
    case 0x2000:
    case 0x4000: {
        f32 current = info->value.current.U32;
        f32 target = info->value.target.U32;

        if (target == 0.0f) {
            frac_task_complete = 0.0f;
        } else {
            frac_task_complete = current / target;
        }
        break;
    }
    case 0x100: {
        f32 shieldTotal = 0.0f;
        f32 shieldMax = 0.0f;
        u32 i;
        u32 team = info->value.target.U32;

        for (i = 0; i < gGameVar.raceInfo.numTotalPlayers; i++) {
            sCycle *pTarget = CycleGetCycle(i);

            if (team == pTarget->team && !pTarget->status.alive) {
                shieldTotal += pTarget->status.shieldEnergy;
                shieldMax += pTarget->status.shieldMax;
            }
        }

        frac_task_complete = 1.0f - shieldTotal / shieldMax;
        break;
    }
    case 0x10: {
        f32 current = info->value.current.U32;
        f32 target = CriteriaGetHighSpeedTarget(info->value.target.U32);

        frac_task_complete = target != 0.0f ? current / target : 0.0f;
        frac_task_complete *= gFRAC_TASK_SCALER;
        break;
    }
    case 0x200: {
        sCycle *pTarget = CycleGetCycle(info->value.target.U32);

        frac_task_complete = 1.0f - pTarget->status.shieldEnergy / pTarget->status.shieldMax;
        break;
    }
    case 0x40:
    case 0x80:
        frac_task_complete = (f32) gAIVar.raceAIBikeDetails[pCycle->cycleNo].lapNo / (f32) gGameVar.raceInfo.numLaps;
        break;
    case 4:
    case 0x20:
        break;
    }

    if (frac_task_complete > 1.0f) {
        frac_task_complete = 1.0f;
    }
    return frac_task_complete;
}

/*
================
HudGetTeamColours

The colour of a team, from the resource of the criteria
================
*/
void HudGetTeamColours(u32 team, sVec4 *out_colour, u32 player)
{
    sHudCritRes *crit_res = HudGetCriteriaResource(player);

    if (crit_res) {
        out_colour->x = crit_res->teams[team].colour.x;
        out_colour->y = crit_res->teams[team].colour.y;
        out_colour->z = crit_res->teams[team].colour.z;
        out_colour->w = crit_res->teams[team].colour.w;
    }
}

/*
================
HudGetBikeColour

The colour of a bike's team, or of the team that the player's task is about
================
*/
void HudGetBikeColour(sCycle *pCycle, sCycle *pTarget, sVec4 *in_colour, sVec4 *out_colour)
{
    u32 task = pCycle->criteria.info.task;

    if (pTarget) {
        HudGetTeamColours(pTarget->team, out_colour, pCycle->cycleNo);
        return;
    }

    switch (task) {
    case CRITERIA_DESTROY_TEAM:
        HudGetTeamColours(pCycle->criteria.info.value.target.U32, out_colour, pCycle->cycleNo);
        return;
    case CRITERIA_DESTROY_RIDER:
        HudGetTeamColours(CycleGetCycle(pCycle->criteria.info.value.target.U32)->team, out_colour, pCycle->cycleNo);
        return;
    case CRITERIA_DESTROY_RIDERS:
        if (pCycle->status.currentlyAttacking >= 0 && pCycle->status.currentlyAttacking < (s32) gGameVar.raceInfo.numTotalPlayers) {
            HudGetTeamColours(CycleGetCycle(pCycle->status.currentlyAttacking)->team, out_colour, pCycle->cycleNo);
            return;
        }
        break;
    }

    out_colour->x = in_colour->x;
    out_colour->y = in_colour->y;
    out_colour->z = in_colour->z;
    out_colour->w = in_colour->w;
}

/*
================
HudDisplayAlertMessage

Draws a warning, which pulses at one of three speeds
================
*/
void HudDisplayAlertMessage(sHudWarning *res, u32 player, f32 pitch, u32 speed)
{
    sVec4 colour;

    Vec4_Copy(&colour, &res->colour);
    colour.w *= gHudVar.hudPulse[speed].value;

    HudAlignedGraphic(res->pTexture, res->pos.x, res->pos.y + pitch, res->hzAlignment, res->vtAlignment, &colour, player);
}

u32 gHudCriteriaAlert = 8000;
u32 ABTESTDISTANCE = 35;
u32 gPieDirection = 1;
f32 gPieFracDamage = 0.65f;
u32 rotation_angle = 0;

/*
================
HudDrawSonarSystemCriteria

The pie for a task that is about destroying: how much is done
================
*/
void HudDrawSonarSystemCriteria(sHudSonarRes *pRes, s32 player, u32 flicker, f32 pitch)
{
    sVec4 def_colour = { 255.0f, 255.0f, 255.0f, 255.0f };
    sVec4 bike_colour;
    sVec4 pie_colour;
    sCycle *pCycle = CycleGetCycle(player);
    f32 frac_damage;

    if (show_all_hud_componants) {
        pCycle->criteria.inRange = 1;
    }

    switch (pCycle->criteria.info.task) {
    case 8:
    case 0x100:
    case 0x200:
    case 0x400:
        if (pCycle->criteria.inRange) {
            sVec2 offset = { -8.0f, -2.0f };
            u8 inRange = 0;

            frac_damage = Hud_GetCriteriaStatusFrac(pCycle, pRes);

            if (show_all_hud_componants) {
                frac_damage = 0.2f;
            }

            if (Hud_GetPieColour(pCycle, frac_damage, pRes, &pie_colour, player)) {
                HudDisplayAlertMessage(&pRes->alert[HUD_ALERT_GO_FOR_IT], player, pitch, 0);
            }

            HudGetBikeColour(pCycle, NULL, &def_colour, &bike_colour);

            pie_colour.w *= 0.5f;

            if (pCycle->criteria.inRangeTimer <= 0.0f) {
                inRange = 1;
            }

            HudGraphicSonarPie(&pRes->pAI, pitch, player, frac_damage, &pie_colour, &bike_colour, pCycle->targetInfo.angle[3], 1, &offset,
                    inRange);
        }
        break;
    }
}

/*
================
HudDrawSonarSystemAIBikes

Draws the criteria on the sonar, with one player and not in a time trial
================
*/
void HudDrawSonarSystemAIBikes(sHudSonarRes *pRes, sCycle *pCycle, f32 pitch, u32 camera)
{
    if (gScriptVar.pGameVarStruct->GameMode != RACE_TYPE_TIMETRIAL) {
        gcol.w = 1.0f;

        if (gGameVar.raceInfo.numHumanPlayers < 2) {
            HudDrawSonarSystemCriteria(pRes, pCycle->cycleNo, 1, pitch);
        }
    }
}

/*
================
HudDrawSonarSystemPlayer

The pie for the player's own shield, for a time after an attack
================
*/
void HudDrawSonarSystemPlayer(sHudSonarRes *pRes, s32 player, f32 pitch)
{
    if (gScriptVar.pGameVarStruct->GameMode != RACE_TYPE_TIMETRIAL) {
        if (gGameVar.raceInfo.numHumanPlayers < 3) {
            u32 time = gGameVar.gameTimeMS;
            sVec4 pie_colour;
            sVec4 bike_colour;
            sVec4 def_colour = { 1.0f, 1.0f, 1.0f, 1.0f };
            sCycle *pCycle = CycleGetCycle(player);

            if (time >= HUD_SONAR_FADE_TIME) {
                if (show_all_hud_componants) {
                    pCycle->status.lastAttackTime = time;
                }

                if (time - pCycle->status.lastAttackTime < HUD_SONAR_FADE_TIME) {
                    sVec2 offset = { 8.0f, -2.0f };

                    Hud_GetPlayerSonarColour(pCycle, &pie_colour);
                    HudGetBikeColour(pCycle, NULL, &def_colour, &bike_colour);

                    pie_colour.w *= 0.5f;

                    HudGraphicSonarPie(&pRes->pPlayer, pitch, player, 1.0f - pCycle->status.shieldEnergy / pCycle->status.shieldMax, &pie_colour,
                            &bike_colour, pCycle->targetInfo.angle[3], 0, &offset, 0);
                }
            }
        }
    }
}

/*
================
Hud_GetResource

The display that fits the number of players, the kind of race and the view
================
*/
sHudRes *Hud_GetResource(u32 player)
{
    sHudRes *pRes;

    switch (gGameVar.raceInfo.numHumanPlayers) {
    case 0:
    case 1:
        switch (gScriptVar.pGameVarStruct->GameMode) {
        case RACE_TYPE_CAREER:
            if (gHudVar.bike[player].firstPersonMode) {
                if (!gHudVar.pRes->CareerFP) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->CareerFP;
            } else {
                if (!gHudVar.pRes->Career) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->Career;
            }
            break;
        case RACE_TYPE_ARCADE:
        case RACE_TYPE_COVERDEMO:
            if (gHudVar.bike[player].firstPersonMode) {
                if (!gHudVar.pRes->ArcadeFP) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->ArcadeFP;
            } else {
                if (!gHudVar.pRes->Arcade) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->Arcade;
            }
            break;
        case RACE_TYPE_TIMETRIAL:
        case RACE_TYPE_BOOSTMODE:
            if (gHudVar.bike[player].firstPersonMode) {
                if (!gHudVar.pRes->TimeFP) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->TimeFP;
            } else {
                if (!gHudVar.pRes->Time) {
                    return NULL;
                }
                pRes = *gHudVar.pRes->Time;
            }
            break;
        default:
            return NULL;
        }
        break;
    case 2:
        switch (gScriptVar.pGameVarStruct->GameMode) {
        case RACE_TYPE_ARCADE:
        case RACE_TYPE_COVERDEMO:
            if (!gHudVar.pRes->Arcade2) {
                return NULL;
            }
            pRes = *gHudVar.pRes->Arcade2;
            break;
        case RACE_TYPE_TIMETRIAL:
        case RACE_TYPE_BOOSTMODE:
            if (!gHudVar.pRes->Time2) {
                return NULL;
            }
            pRes = *gHudVar.pRes->Time2;
            break;
        case RACE_TYPE_CAREER:
        default:
            return NULL;
        }
        break;
    case 3:
    case 4:
        switch (gScriptVar.pGameVarStruct->GameMode) {
        case RACE_TYPE_ARCADE:
        case RACE_TYPE_COVERDEMO:
            if (!gHudVar.pRes->Arcade3) {
                return NULL;
            }
            pRes = *gHudVar.pRes->Arcade3;
            break;
        case RACE_TYPE_TIMETRIAL:
        case RACE_TYPE_BOOSTMODE:
            if (!gHudVar.pRes->Time3) {
                return NULL;
            }
            pRes = *gHudVar.pRes->Time3;
            break;
        case RACE_TYPE_CAREER:
        default:
            return NULL;
        }
        break;
    }

    return pRes;
}

/*
================
HudAddFlicker

0 or 1: whether the frame of the task is drawn now. It flickers when the task begins and when it is done
================
*/
u32 HudAddFlicker(sCycle *pCycle, u8 flag)
{
    u32 flicker = 1;

    if (flag) {
        return 0;
    }

    if (pCycle->criteria.status == CRIT_STATUS_COMPLETE) {
        if (pCycle->criteria.inRangeTimer > CRIT_COMPLETETIMER_FADEIN || pCycle->criteria.inRangeTimer < CRIT_COMPLETETIMER_FADEOUT) {
            return RandomGetNDRange2(0, 1);
        }
    } else if (pCycle->criteria.inRangeTimer > 0.0f) {
        if (!pCycle->criteria.objectives) {
            return RandomGetNDRange2(0, 1);
        }
    }

    return flicker;
}

/*
================
Hud_CalcPitchAngle

How far the display moves up or down in the view from the bike
================
*/
int Hud_CalcPitchAngle(sCycle *pCycle)
{
    if (!gHudVar.bike[pCycle->cycleNo].firstPersonMode) {
        return 0;
    }

    if (gGameVar.raceInfo.numHumanPlayers > 1) {
        return 0;
    } else {
        f32 pitchDampener = 0.15f;
        f32 currPitch = pCycle->physics.pitch + 127.0f;
        f32 lastPitch = gHudVar.bike[pCycle->cycleNo].lastPitch + 127.0f;

        gHudVar.bike[pCycle->cycleNo].lastPitch += (currPitch - lastPitch) * pitchDampener;
        return gHudVar.bike[pCycle->cycleNo].lastPitch * (gPITCH_SCALER / 127.0f);
    }
}

f32 gPopupLine_sx = 20.0f;
f32 gPopupLine_sy = 20.0f;
f32 gPopupLine_ex = 200.0f;
f32 gPopupLine_ey = 200.0f;
f32 gPopupLineThickness = 1.0f;
f32 gPopupLineThicknessFP = 1.0f;
f32 gPopupAlpha = 0.5f;
f32 gPopupAlphaFP = 0.25f;

/*
================
HudDrawPopupFrame

Four lines around a box, or a single line
================
*/
void HudDrawPopupFrame(f32 sx, f32 sy, f32 ex, f32 ey, u8 square_box)
{
    sVec4 colour = { 0.0f, 1.0f, 1.0f, gPopupAlpha };

    if (square_box) {
        f32 t = gPopupLineThickness;
        f32 w = ex - sx + t * 2.0f;
        f32 h = ey - sy;

        HudBox(sx - t, sy, w, -t, &colour, 0, 0);
        HudBox(sx - t, ey, w, t, &colour, 0, 0);

        HudBox(sx, sy, -t, h, &colour, 0, 0);
        HudBox(ex, sy, t, h, &colour, 0, 0);
    } else {
        colour.w = gPopupAlphaFP;
        HudLine(sx, sy, ex, ey, gPopupLineThicknessFP, &colour);
    }
}

static HudPopupBlocks blocks[6] = {
    {
        { { 5.0f, 296.0f }, { 71.0f, 266.0f }, { 95.0f, 304.0f }, { 35.0f, 332.0f } },
        { { 0.0f, 0.0f }, { 64.0f, 0.0f }, { 64.0f, 42.666668f }, { 0.0f, 42.666668f } }
    },
    {
        { { 35.0f, 332.0f }, { 95.0f, 304.0f }, { 111.0f, 339.0f }, { 54.0f, 364.0f } },
        { { 0.0f, 42.666668f }, { 64.0f, 42.666668f }, { 64.0f, 85.333336f }, { 0.0f, 85.333336f } }
    },
    {
        { { 54.0f, 364.0f }, { 111.0f, 339.0f }, { 121.0f, 374.0f }, { 68.0f, 398.0f } },
        { { 0.0f, 85.333336f }, { 64.0f, 85.333336f }, { 64.0f, 128.0f }, { 0.0f, 128.0f } }
    },
    {
        { { 71.0f, 266.0f }, { 133.0f, 244.0f }, { 148.0f, 285.0f }, { 95.0f, 304.0f } },
        { { 64.0f, 0.0f }, { 128.0f, 0.0f }, { 128.0f, 42.666668f }, { 64.0f, 42.666668f } }
    },
    {
        { { 95.0f, 304.0f }, { 148.0f, 285.0f }, { 158.0f, 322.0f }, { 111.0f, 339.0f } },
        { { 64.0f, 42.666668f }, { 128.0f, 42.666668f }, { 128.0f, 85.333336f }, { 64.0f, 85.333336f } }
    },
    {
        { { 111.0f, 339.0f }, { 158.0f, 322.0f }, { 166.0f, 360.0f }, { 121.0f, 374.0f } },
        { { 64.0f, 85.333336f }, { 128.0f, 85.333336f }, { 128.0f, 128.0f }, { 64.0f, 128.0f } }
    }
};
static sVec2 HudPopupLines[11] = {
    { 68.0f, 398.0f }, { 54.0f, 364.0f }, { 35.0f, 332.0f }, { 5.0f, 296.0f }, { 71.0f, 266.0f }, { 133.0f, 244.0f },
    { 148.0f, 285.0f }, { 158.0f, 322.0f }, { 166.0f, 360.0f }, { 121.0f, 374.0f }, { 68.0f, 398.0f }
};
u32 gi = 0;
f32 gPopFracScaler = 0.75f;
f32 gPopMin = 0.01f;

/*
================
HudDispPopupCharFP

The picture of the rider who speaks, in six bent pieces that open one half after the other
================
*/
void HudDispPopupCharFP(sXTexture *pTex, f32 pitch)
{
    u32 i;
    sXSprite spr;
    f32 scaler;

    if (pTex) {
        spr.r = 255;
        spr.g = 255;
        spr.b = 255;
        spr.a = hudDamage[0].flag ? 50 : 200;

        for (i = 0; i < 6; i++) {
            scaler = 1.0f - gPopFrac;

            if (i < 3) {
                scaler *= 2.0f;
                if (scaler >= 1.0f) {
                    scaler = 1.0f;
                }
            } else if (scaler > 0.5f) {
                scaler -= 0.5f;
                scaler *= 2.0f;
            } else {
                scaler = 0.0f;
            }

            spr.pos[0].x = blocks[i].pos[0].x;
            spr.pos[0].y = blocks[i].pos[0].y + pitch;
            spr.pos[1].x = blocks[i].pos[0].x + (blocks[i].pos[1].x - blocks[i].pos[0].x) * scaler;
            spr.pos[1].y = blocks[i].pos[0].y + (blocks[i].pos[1].y - blocks[i].pos[0].y) * scaler + pitch;
            spr.pos[2].x = blocks[i].pos[3].x + (blocks[i].pos[2].x - blocks[i].pos[3].x) * scaler;
            spr.pos[2].y = blocks[i].pos[3].y + (blocks[i].pos[2].y - blocks[i].pos[3].y) * scaler + pitch;
            spr.pos[3].x = blocks[i].pos[3].x;
            spr.pos[3].y = blocks[i].pos[3].y + pitch;

            spr.texture[0].x = blocks[i].tex[0].x;
            spr.texture[0].y = blocks[i].tex[0].y;
            spr.texture[1].x = blocks[i].tex[1].x;
            spr.texture[1].y = blocks[i].tex[1].y;
            spr.texture[2].x = blocks[i].tex[2].x;
            spr.texture[2].y = blocks[i].tex[2].y;
            spr.texture[3].x = blocks[i].tex[3].x;
            spr.texture[3].y = blocks[i].tex[3].y;

            spr.pos[0].z = 0.0f;
            spr.pos[1].z = 0.0f;
            spr.pos[2].z = 0.0f;
            spr.pos[3].z = 0.0f;

            XSetTexture(0, pTex);
            XSprite(&spr);
        }

        for (i = 0; i < 10; i++) {
            scaler = 1.0f - gPopFrac;

            switch (i) {
            case 0:
            case 1:
            case 2:
            case 5:
            case 6:
            case 7:
                if (i < 5 || gPopFrac == 0.0f) {
                    HudDrawPopupFrame(HudPopupLines[i].x, HudPopupLines[i].y + pitch, HudPopupLines[i + 1].x, HudPopupLines[i + 1].y + pitch, 0);
                }
                break;
            case 3:
            case 4:
            case 8:
            case 9: {
                u32 j = i;
                u32 k = i + 1;

                if (i == 3 || i == 9) {
                    scaler *= 2.0f;
                    if (scaler >= 1.0f) {
                        scaler = 1.0f;
                    }
                } else if (scaler > 0.5f) {
                    scaler -= 0.5f;
                    scaler *= 2.0f;
                } else {
                    break;
                }

                if (i > 4) {
                    j = i + 1;
                    k = i;
                }

                HudDrawPopupFrame(HudPopupLines[j].x, HudPopupLines[j].y + pitch,
                        HudPopupLines[j].x + (HudPopupLines[k].x - HudPopupLines[j].x) * scaler,
                        HudPopupLines[j].y + (HudPopupLines[k].y - HudPopupLines[j].y) * scaler + pitch, 0);
                break;
            }
            }
        }
    }
}

f32 gPopSizeX = 90.0f;
f32 gPopSizeY = 94.0f;

/*
================
HudDispPopupChar

The picture of the rider who speaks, which opens to the right
================
*/
void HudDispPopupChar(f32 pitch, u32 camera)
{
    sXTexture *pTex;
    sXSprite spr;

    if (gGameVar.raceInfo.numHumanPlayers < 2) {
        pTex = PopupCharGetTexture();
        if (!pTex) {
            gPopFrac = 1.0f;
            return;
        }

        if (gHudVar.bike[camera].firstPersonMode) {
            gPopFracScaler = 0.45f;
        } else {
            gPopFracScaler = 0.75f;
        }

        gPopFrac *= gPopFracScaler;
        if (gPopFrac < gPopMin) {
            gPopFrac = 0.0f;
        }

        if (gHudVar.bike[camera].firstPersonMode) {
            HudDispPopupCharFP(pTex, pitch);
        } else {
            f32 x = 21.0f;
            f32 y = HudTranslateY(246.0f, 94.0f, VT_ALIGNMENT_TOP, camera);

            HudDrawPopupFrame(x, y + pitch, x + gPopSizeX * (1.0f - gPopFrac), y + gPopSizeY + pitch, 1);

            spr.pos[0].x = x;
            spr.pos[0].y = y + pitch;
            spr.pos[0].z = 0.0f;
            spr.pos[1].x = x + gPopSizeX * (1.0f - gPopFrac);
            spr.pos[1].y = y + pitch;
            spr.pos[1].z = 0.0f;
            spr.pos[2].x = x + gPopSizeX * (1.0f - gPopFrac);
            spr.pos[2].y = y + gPopSizeY + pitch;
            spr.pos[2].z = 0.0f;
            spr.pos[3].x = x;
            spr.pos[3].y = y + gPopSizeY + pitch;
            spr.pos[3].z = 0.0f;

            spr.texture[0].x = 0.0f;
            spr.texture[0].y = 0.0f;
            spr.texture[1].x = 128.0f;
            spr.texture[1].y = 0.0f;
            spr.texture[2].x = 128.0f;
            spr.texture[2].y = 128.0f;
            spr.texture[3].x = 0.0f;
            spr.texture[3].y = 128.0f;

            spr.r = 255;
            spr.g = 255;
            spr.b = 255;
            spr.a = hudDamage[camera].flag ? 64 : 255;

            XDisable(X_BLEND);
            XSetTexture(0, pTex);
            XSprite(&spr);
        }
    }
}

s32 gDamageDelay = 4;

/*
================
Hud_ResourceCounter

Whether a part of the display is drawn in this frame: always
================
*/
u8 Hud_ResourceCounter(u32 camera, u32 ct)
{
    return 1;
}

f32 gBike2BikeMaxDistance = 2500.0f;

/*
================
HudCalcPlayerRearViewPositionMarkers

Marks the next bike behind the player: with one of three arrows at the foot of the screen, by the side it is on
================
*/
void HudCalcPlayerRearViewPositionMarkers(sHudRes *pRes, u32 player, f32 pitch)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[player];
    u32 i;
    u32 numCycles = CycleGetNumCycles();

    if (numCycles > 1) {
        if (Hud_ResourceCounter(player, pRes->pPlayerMarkers.res_counter)) {
            for (i = pBikeDetails->racePos + 1; i < pBikeDetails->racePos + 4; i++) {
                sHudPlayerMarkersRes *pMarker;

                if (i > numCycles) {
                    return;
                }

                pMarker = &pRes->pPlayerMarkers;

                if (pBikeDetails->bike2bike[gAIVar.raceOrder[i - 1]].sqDist < gBike2BikeMaxDistance) {
                    sCycle *pTarget = CycleGetCycle(gAIVar.raceOrder[i - 1]);

                    if (!pTarget->status.alive) {
                        sCycle *pCycle = CycleGetCycle(player);
                        sVec3 player2bike;
                        sVec3 dirVect;
                        sVec3 sideVector;
                        f32 side;
                        f32 dist;

                        Vec3_NormCopy(&dirVect, &pCycle->physics.baseVel);
                        Vec3_Normalise(&dirVect);

                        Vec3_Cross(&sideVector, &dirVect, &pBikeDetails->track_normal);
                        Vec3_Normalise(&sideVector);

                        Vec3_Sub(&player2bike, &pCycle->pos, &pTarget->pos);
                        dist = Vec3_Len(&player2bike);
                        Vec3_Normalise(&player2bike);

                        if (Vec3_Dot(&player2bike, &dirVect) >= 0.0f) {
                            f32 x;
                            f32 y;
                            f32 ymax = -100.0f;
                            f32 xscaler = 100.0f;
                            f32 opp;
                            u32 index = 0;
                            sRacePosLineRes *res = pRes->pRacePosLine;
                            f32 screen_width = XGetInteger(X_INTEGER_WIDTH);

                            screen_width -= 12.0f;
                            screen_width *= 0.5f;

                            side = Vec3_Dot(&sideVector, &player2bike);
                            opp = dist * side * xscaler;

                            if (side <= 0.0f) {
                                if (-opp > screen_width) {
                                    x = screen_width;
                                    y = x + opp < ymax ? pMarker->position.y + ymax : pMarker->position.y + (x + opp);
                                    index = 4;
                                } else {
                                    x = -dist * side * xscaler;
                                    y = pMarker->position.y;
                                }
                            } else {
                                if (opp > screen_width) {
                                    index = 2;
                                    x = -screen_width;
                                    y = screen_width - opp < ymax ? pMarker->position.y + ymax : pMarker->position.y + (screen_width - opp);
                                } else {
                                    x = -dist * side * xscaler;
                                    y = pMarker->position.y;
                                }
                            }

                            if (gAIVar.raceAIBikeDetails[gAIVar.raceOrder[i - 1]].bike2bike[player].angle > gXAI_LOCKON_RADIUS) {
                                sVec4 colour;

                                Vec4_Copy(&colour, &res->teamColours[pTarget->team]);
                                colour.w *= gHudVar.hudPulse[2].value;

                                HudAlignedGraphic(pMarker->pTexture[index], x, y, pMarker->hzAlignment, pMarker->vtAlignment, &colour, player);
                                HudAlignedGraphic(pMarker->pTexture[index + 1], x, y, pMarker->hzAlignment, pMarker->vtAlignment, &colour, player);
                                return;
                            }

                            HudAlignedGraphic(pMarker->pTexture[index], x, y, pMarker->hzAlignment, pMarker->vtAlignment,
                                    &res->teamColours[pTarget->team], player);
                            HudAlignedGraphic(pMarker->pTexture[index + 1], x, y, pMarker->hzAlignment, pMarker->vtAlignment, &pMarker->colour,
                                    player);
                        }
                    }
                }
            }
        }
    }
}

u8 ABTestRes = 0;
u32 showDoubleframes = 0;
u8 gCompleteFlag = 0;
sVec3 gCanopyOffset = { 0.0f, 0.0f, -15.0f };
f32 gCanopyScale = 1.0f;
f32 mjatemp = 0.0f;
f32 mjatemp2 = 0.1f;
s32 mja[5] = { 0 };
sVec3 mjavec = { 0.0f, 1.0f, 0.0f };
u32 HUD_DAMAGE_FADE_TIME = 100;
f32 gHudDamage2Pitch = 5.0f;
u32 rand_res_range = 3;

/*
================
Hud_AlertMessages

Warns of a shield below 30 percent, and pulses faster below 20 and 10
================
*/
void Hud_AlertMessages(sHudRes *pRes, sCycle *pCycle, f32 pitch, u32 camera)
{
    if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.3f) {
        u32 speed;

        if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.1f) {
            speed = 2;
        } else if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.2f) {
            speed = 1;
        } else {
            speed = 0;
        }

        HudDisplayAlertMessage(&pRes->pSonar.alert[HUD_ALERT_LOW_SHEILD], camera, pitch, speed);
    }
}

f32 gShieldSizeX = 0.56f;
f32 gShieldSizeY = 0.75f;

/*
================
Hud_AlertLowShield

Draws the elements of the shield display when the shield is below 30 percent
================
*/
void Hud_AlertLowShield(sHudRes *pRes, sCycle *pCycle, f32 pitch, u32 camera)
{
    u32 speed;
    u32 ct;

    if (pCycle->status.shieldEnergy > pCycle->status.shieldMax * 0.3f) {
        return;
    }

    if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.1f) {
        speed = 2;
    } else if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.2f) {
        speed = 1;
    } else {
        speed = 0;
    }

    gscroll_value_x += gscroll_speed;
    if (gscroll_value_x > 0.5f) {
        gscroll_value_x = 0.0f;
    }

    for (ct = 0; ct < pRes->shieldNumber; ct++) {
        sHudShieldRes *res = &pRes->pShieldElements[ct];

        if (Hud_ResourceCounter(camera, res->res_counter)) {
            switch (res->type) {
            case 0:
                HudAlignedGraphic(res->pTexture, res->position.x, res->position.y + pitch, res->hzAlignment, res->vtAlignment, &res->colour, camera);
                break;
            case 1: {
                sVec4 colour;

                Vec4_Copy(&colour, &res->colour);
                colour.w *= gHudVar.hudPulse[speed].value;
                HudAlignedGraphic(res->pTexture, res->position.x, res->position.y + pitch, res->hzAlignment, res->vtAlignment, &colour, camera);
                break;
            }
            case 2:
            case 3: {
                sVec2 scale = { gShieldSizeX, gShieldSizeY };

                HudAlignedGraphicScrolling(res->pTexture, &scale, res->type, res->position.x, res->position.y + pitch, res->hzAlignment,
                        res->vtAlignment, &res->colour, camera);
                break;
            }
            }
        }
    }
}

/*
================
Hud_UpdateGlobalColourChangeValues

Keeps the values of this frame. The display glows when they change
================
*/
void Hud_UpdateGlobalColourChangeValues(u32 player)
{
    gHudVar.bike[player].hudGlow[0].lastValue = gHudVar.bike[player].cyclePosition;
    gHudVar.bike[player].hudGlow[1].lastValue = gHudVar.bike[player].currentLap;
    gHudVar.bike[player].hudGlow[2].lastValue = gHudVar.bike[player].bestLapTime;
    gHudVar.bike[player].hudGlow[3].lastValue = gHudVar.bike[player].numKills;
}

/*
================
Hud_CompareGlobalColourChangeValues

A number that has changed begins to glow
================
*/
void Hud_CompareGlobalColourChangeValues(u32 player)
{
    if (!gHudVar.bike[player].hudGlow[0].state) {
        if (gHudVar.bike[player].hudGlow[0].lastValue != gHudVar.bike[player].cyclePosition) {
            gHudVar.bike[player].hudGlow[0].state = 1;
        }
    }
    if (!gHudVar.bike[player].hudGlow[1].state) {
        if (gHudVar.bike[player].hudGlow[1].lastValue != gHudVar.bike[player].currentLap) {
            gHudVar.bike[player].hudGlow[1].state = 1;
        }
    }
    if (!gHudVar.bike[player].hudGlow[2].state) {
        if (gHudVar.bike[player].hudGlow[2].lastValue != gHudVar.bike[player].bestLapTime) {
            gHudVar.bike[player].hudGlow[2].state = 1;
        }
    }
    if (!gHudVar.bike[player].hudGlow[3].state) {
        if (gHudVar.bike[player].hudGlow[3].lastValue != gHudVar.bike[player].numKills) {
            gHudVar.bike[player].hudGlow[3].state = 1;
        }
    }
}

sVec4 gHudFrameColour = { 0.0f, 1.0f, 1.0f, 1.0f };

/*
================
Hud_GlobalColourChange

A number that glows goes to its other colour, stays there for some frames and comes back
================
*/
void Hud_GlobalColourChange(sVec4 *colour, eHudScorerContent scorer, u32 player)
{
    u32 index;
    u32 time;
    f32 diff;

    switch (scorer) {
    case HUD_BAR_CYCLE_POSITION: index = 0; break;
    case HUD_BAR_CURRENT_LAP: index = 1; break;
    case HUD_BAR_BEST_LAP_TIME: index = 2; break;
    case HUD_NUMBER_KILLS: index = 3; break;
    }

    time = gGameVar.gameTimeMS;
    diff = (f32) time - (f32) gHudVar.bike[player].hudGlow[index].timeLast;

    if (gHudVar.bike[player].hudGlow[index].value > 1.0f) {
        gHudVar.bike[player].hudGlow[index].value = 1.0f;
    } else if (gHudVar.bike[player].hudGlow[index].value < 0.0f) {
        gHudVar.bike[player].hudGlow[index].value = 0.0f;
    }

    if (gHudVar.bike[player].hudGlow[index].state) {
        if (gHudVar.bike[player].hudGlow[index].direction == 1) {
            gHudVar.bike[player].hudGlow[index].value -= gHudVar.bike[player].hudGlow[index].speed * diff;
            if (gHudVar.bike[player].hudGlow[index].value < 0.0f) {
                gHudVar.bike[player].hudGlow[index].value = 0.0f;
                gHudVar.bike[player].hudGlow[index].direction = 2;
                gHudVar.bike[player].hudGlow[index].freeze = 0;
            }

            colour->x = gHudFrameColour.x - (gHudFrameColour.x - gHudVar.bike[player].hudGlow[index].target.x)
                                                * (1.0f - gHudVar.bike[player].hudGlow[index].value);
            colour->y = gHudFrameColour.y - (gHudFrameColour.y - gHudVar.bike[player].hudGlow[index].target.y)
                                                * (1.0f - gHudVar.bike[player].hudGlow[index].value);
            colour->z = gHudFrameColour.z - (gHudFrameColour.z - gHudVar.bike[player].hudGlow[index].target.z)
                                                * (1.0f - gHudVar.bike[player].hudGlow[index].value);
            colour->w = gHudFrameColour.w - (gHudFrameColour.w - gHudVar.bike[player].hudGlow[index].target.w)
                                                * (1.0f - gHudVar.bike[player].hudGlow[index].value);
        } else if (gHudVar.bike[player].hudGlow[index].direction == 2) {
            gHudVar.bike[player].hudGlow[index].freeze++;
            if (gHudVar.bike[player].hudGlow[index].freeze > gHudVar.bike[player].hudGlow[index].freeze_max) {
                gHudVar.bike[player].hudGlow[index].direction = 0;
            }

            colour->x = gHudVar.bike[player].hudGlow[index].target.x;
            colour->y = gHudVar.bike[player].hudGlow[index].target.y;
            colour->z = gHudVar.bike[player].hudGlow[index].target.z;
            colour->w = gHudVar.bike[player].hudGlow[index].target.w;
        } else {
            gHudVar.bike[player].hudGlow[index].value += gHudVar.bike[player].hudGlow[index].speed * diff;
            if (gHudVar.bike[player].hudGlow[index].value > 1.0f) {
                gHudVar.bike[player].hudGlow[index].value = 1.0f;
                gHudVar.bike[player].hudGlow[index].direction = 1;
                gHudVar.bike[player].hudGlow[index].state = 0;
            }

            colour->x = gHudVar.bike[player].hudGlow[index].target.x
                        + (gHudFrameColour.x - gHudVar.bike[player].hudGlow[index].target.x) * gHudVar.bike[player].hudGlow[index].value;
            colour->y = gHudVar.bike[player].hudGlow[index].target.y
                        + (gHudFrameColour.y - gHudVar.bike[player].hudGlow[index].target.y) * gHudVar.bike[player].hudGlow[index].value;
            colour->z = gHudVar.bike[player].hudGlow[index].target.z
                        + (gHudFrameColour.z - gHudVar.bike[player].hudGlow[index].target.z) * gHudVar.bike[player].hudGlow[index].value;
            colour->w = gHudVar.bike[player].hudGlow[index].target.w
                        + (gHudFrameColour.w - gHudVar.bike[player].hudGlow[index].target.w) * gHudVar.bike[player].hudGlow[index].value;
        }
    }

    gHudVar.bike[player].hudGlow[index].timeLast = time;
}

f32 gPieSpeed = 1.0f;

/*
================
HudUpdate_SonarTimer

Turns the sonar
================
*/
void HudUpdate_SonarTimer(sCycle *pCycle)
{
    f32 timeLastDiff;

    timeLastDiff = gGameVar.gameTimeMS - pCycle->targetInfo.targetLastTime[3];
    pCycle->targetInfo.angle[3] += gPieSpeed * timeLastDiff;
    while (pCycle->targetInfo.angle[3] > 1024.0f) {
        pCycle->targetInfo.angle[3] -= 1024.0f;
    }

    pCycle->targetInfo.targetLastTime[3] = gGameVar.gameTimeMS;
}

u32 gMessageTime = 2000;

/*
================
Hud_WeaponUpgrade

The text about a better weapon, for some time
================
*/
void Hud_WeaponUpgrade(sHudRes *pRes, f32 pitch, u32 player)
{
    sVec4 defaultColour = { 0.0f, 1.0f, 1.0f, 1.0f };
    u32 messageTime = gMessageTime;

    if (gAIVar.raceAIBikeDetails[player].weaponUpdgradeTimer) {
        if (gHudVar.msTime - gAIVar.raceAIBikeDetails[player].weaponUpdgradeTimer < messageTime) {
            HudAlignedGraphic(pRes->pWeaponUpgradeText, 0.0f, pitch + 80.0f, HZ_ALIGNMENT_CENTER, VT_ALIGNMENT_TOP, &defaultColour, player);
        } else {
            gAIVar.raceAIBikeDetails[player].weaponUpdgradeTimer = 0;
        }
    }

    if (show_all_hud_componants) {
        HudAlignedGraphic(pRes->pWeaponUpgradeText, 0.0f, pitch + 80.0f, HZ_ALIGNMENT_CENTER, VT_ALIGNMENT_TOP, &defaultColour, player);
    }
}

s32 gShoulderDamageDelay = 10;
u8 forcePickUp = 0;
u8 frame_step = 0;

/*
================
HudRender

Draws the whole display of a player
================
*/
void HudRender(s32 camera, u32 human_bikes)
{
    int ct;
    f32 pitch;
    u32 time = gGameVar.gameTimeMS;
    sCycle *pCycle;
    sHudRes *pRes;
    s32 sw;
    s32 sh;

    sw = XGetInteger(X_INTEGER_WIDTH);
    sh = XGetInteger(X_INTEGER_HEIGHT);

    gSpriteTransform_SCALEX = sw / 512.0f;
    gSpriteTransform_SCALEY = sh / 512.0f;

    pCycle = CycleGetCycle(camera);

    if (forcePickUp) {
        ItemsCycleUpdate(&pCycle->items, camera, 1, time);
        forcePickUp = 0;
    }

    if (!gHudVar.pRes) {
        return;
    }

    if (gGameVar.gameState != GAME_STATE_COUNTDOWN && gGameVar.gameState != GAME_STATE_RACE) {
        return;
    }

    if (gGameVar.bIsReplay) {
        return;
    }

    pRes = Hud_GetResource(camera);
    if (!pRes) {
        return;
    }

    if (pCycle->status.dyingState == 1 || pCycle->raceOver) {
        if (human_bikes && camera == gGameVar.raceInfo.numHumanPlayers - 1) {
            HudDrawEdgeFrameRes(pRes, camera, pitch);    // BUG: pitch has no value yet
        }
        return;
    }

    if (show_all_hud_componants) {
        if (!pCycle->criteria.objectives) {
            Criteria_Init(pCycle);
        }
    }

    if (gHudVar.bike[camera].firstPersonMode && gGameVar.raceInfo.numHumanPlayers == 1) {
        sMat33 mat;

        XMatrixMode(X_VIEW);
        XPushMatrix();
        XRotate(mjatemp, 1.0f, 0.0f, 0.0f);

        if (!gGameVar.bRacePaused) {
            if (mjatemp > 360.0f) {
                mjatemp -= 360.0f;
            }
            mjatemp += gCycleVar.cycle[0].physics.speed;
        }

        XGetMatrix33(&mat);
        XLoadMatrix33(&mat);
        XMatrixMode(X_MODEL);
        XPushMatrix();
        Mat33_Transpose(&mat);
        XLoadIdentity();
        XMultMatrix33(&mat);
        XTranslate(gCanopyOffset.x, gCanopyOffset.y, gCanopyOffset.z);

        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XDisable(X_FOG);
        XDisable(X_ALPHA_TEST);
        XDisable(X_DEPTH_TEST);
        XDepthMask(false);
        XEnable(X_TEXTURE_PASS_0);
        XDepthOffset(0.0f);

        XEnable(X_CLIPPING);
        XRenderObject(pRes->pCanopy);

        XDepthMask(true);

        XPopMatrix();
        XMatrixMode(X_VIEW);
        XPopMatrix();
    }

    hudDamage[camera].flag = 0;

    if (hudDamage[camera].direction) {
        if (hudDamage[camera].resource_counter > 0) {
            hudDamage[camera].resource_counter = -1;
            hudDamage[camera].direction = 0;
            hudDamage[camera].delay = gShoulderDamageDelay;
        }
    }

    if (hudDamage[camera].delay > 0) {
        hudDamage[camera].delay--;
    } else {
        hudDamage[camera].flag = time - pCycle->status.lastAttackTime < HUD_DAMAGE_FADE_TIME;
        if (time < HUD_DAMAGE_FADE_TIME) {
            hudDamage[camera].flag = 0;
        }

        if (hudDamage[camera].flag) {
            hudDamage[camera].direction = 0;
            pCycle->physics.pitch = -127.0f;
            hudDamage[camera].resource_counter = 1;
        } else {
            hudDamage[camera].direction = 1;
        }
    }

    pitch = Hud_CalcPitchAngle(pCycle);

    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);
    XDisable(X_FOG);

    XTexClamp(X_CLAMP_CLAMP);

    XDisable(X_DEPTH_TEST);

    XDepthMask(false);

    XSpriteTransform(0.0f, 0.0f, gSpriteTransform_SCALEX, gSpriteTransform_SCALEY);
    XEnable(X_SPRITE_TRANSFORM);

    if (gCompleteFlag) {
        CriteriaComplete(pCycle);
        gCompleteFlag = 0;
    }

    HudDrawItemsIconsDisplayRes(pRes->pItemsIconsDisplay, camera, pitch, pCycle->items.secondaryListCt);
    HudDrawItemsNamesDisplayRes(pRes->pItemsNamesDisplay, camera, 0, pitch);

    for (ct = 0; ct < pRes->barNumber; ct++) {
        if (Hud_ResourceCounter(camera, pRes->pBars[ct].res_counter)) {
            HudDrawBarRes(&pRes->pBars[ct], camera, pitch);
        }
    }

    for (ct = 0; ct < pRes->framesNumber - pRes->frameDoublesNumber; ct++) {
        gcol.x = 0.0f;
        gcol.y = 1.0f;
        gcol.z = 1.0f;
        gcol.w = 1.0f;

        if (Hud_ResourceCounter(camera, pRes->pFrames[ct].res_counter)) {
            if (show_all_hud_componants) {
                pCycle->criteria.inRangeTimer = 1.0f;
                pCycle->criteria.inRange = 1;
                hudDamage[camera].flag = 0;
            }

            if (ct < pRes->frameDoublesNumber && (pCycle->criteria.inRangeTimer > 0.0f || pCycle->criteria.inRange || pCycle->criteria.objectives)) {
                HudDrawCriteriaFrameRes(pCycle, pRes, ct, HudAddFlicker(pCycle, hudDamage[camera].flag), pitch);
            } else {
                HudDrawFrameRes(&pRes->pFrames[ct], camera, ct, pitch);
            }
        }
    }

    if (hudDamage[camera].resource_counter > 0 || hudDamage[camera].delay > 0) {
        gcol.x = 1.0f;
        gcol.y = 1.0f;
        gcol.z = 1.0f;
        gcol.w = 1.0f;

        for (ct = 0; ct < pRes->shoulderNumber - pRes->shoulderDoublesNumber; ct++) {
            sHudFrameRes *res = &pRes->pShoulders[ct];

            if (hudDamage[camera].delay) {
                gcol.w = hudDamage[camera].delay * 0.05f;
            } else {
                gcol.w = 1.0f;
            }

            HudAlignedGraphic(res->pTexture, res->position.x, res->position.y + pitch, res->hzAlignment, res->vtAlignment, &gcol, camera);
        }
    }

    if (show_all_hud_componants) {
        gcol.x = 1.0f;
        gcol.y = 1.0f;
        gcol.z = 1.0f;
        gcol.w = 1.0f;

        for (ct = 0; ct < pRes->shoulderNumber - pRes->shoulderDoublesNumber; ct++) {
            sHudFrameRes *res = &pRes->pShoulders[ct];

            HudAlignedGraphic(res->pTexture, res->position.x, res->position.y + pitch, res->hzAlignment, res->vtAlignment, &gcol, camera);
        }

        pCycle->status.shieldEnergy = 150.0f;
    }

    HudCalcPlayerRearViewPositionMarkers(pRes, camera, pitch);

    HudDrawEdgeFrameRes(pRes, camera, pitch);

    for (ct = 0; ct < pRes->scorersNumber; ct++) {
        if (Hud_ResourceCounter(camera, pRes->pScorers[ct].res_counter)) {
            HudDrawScorerRes(&pRes->pScorers[ct], camera, pitch);
        }
    }

    Hud_WeaponUpgrade(pRes, pitch, camera);

    if (Hud_ResourceCounter(camera, RandomGetNDRange2(1, 5))) {
        HudDispPopupChar(pitch, camera);
    }

    XEnable(X_BLEND);

    Hud_AlertLowShield(pRes, pCycle, pitch, camera);

    XDisable(X_BLEND);
    XTexClamp(X_CLAMP_REPEAT);
    XEnable(X_DEPTH_TEST);

    if (gGrudgeBike[pCycle->cycleNo] >= 0) {
        sFrontEndClass *pG = &gFrontEndVar;

        if (pG->gameData.grudgeList[pCycle->cycleNo][gGrudgeBike[pCycle->cycleNo]] > 5) {
            if (!CycleGetCycle(gGrudgeBike[pCycle->cycleNo])->status.alive) {
                HudDrawTargetBikeIcon(pRes->pTargetSystemRes, pCycle, gGrudgeBike[pCycle->cycleNo], 1);
            }
        }
    }

    if (Hud_ResourceCounter(camera, RandomGetNDRange2(1, 5))) {
        if (gScriptVar.pGameVarStruct->GameMode != RACE_TYPE_TIMETRIAL) {
            if (!gHudFreeCamera) {
                HudDrawTargetSystem(pRes->pTargetSystemRes, pCycle, pitch);
            }
        }
    }

    HudUpdate_SonarTimer(pCycle);

    XSpriteTransform(0.0f, 0.0f, 1.0f, 1.0f);

    Criteria_DecrementInRangeTimer(pCycle);

    gHudTimeLast = gGameVar.gameTimeMS;

    if (frame_step) {
        XAIDEBUG_STOP_ALL_BIKES = 1;
    }
}
