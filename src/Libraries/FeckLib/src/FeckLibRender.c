// FeckLibRender.c -- draws the menu library's sprites, texts, animations, models and layers, between two of their states

#include "common.h"
#include "maths/inc/qtn.h"
#include "maths/inc/maths.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "utility/inc/Utility.h"

sFeckLibRenderClass gFeckLibRenderVar;

// the original does this on one line
#define LERP_BYTE(from, to, frac) (((from) / 255.0f + ((to) / 255.0f - (from) / 255.0f) * (frac)) * 255.0f)
#define LERP_COLOUR(dst, from, to, frac) \
    COLOUR_B(dst) = LERP_BYTE(COLOUR_B(from), COLOUR_B(to), frac); \
    COLOUR_G(dst) = LERP_BYTE(COLOUR_G(from), COLOUR_G(to), frac); \
    COLOUR_R(dst) = LERP_BYTE(COLOUR_R(from), COLOUR_R(to), frac); \
    COLOUR_A(dst) = LERP_BYTE(COLOUR_A(from), COLOUR_A(to), frac)

/*
================
FeckLibRenderLERPVerts

The corners between two sets. frac goes from 0 for pFromVerts to 1 for pToVerts, as in all functions here
================
*/
void FeckLibRenderLERPVerts(sVec2 *pDstVerts, sVec2 *pToVerts, sVec2 *pFromVerts, f32 frac)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        pDstVerts[i].x = pFromVerts[i].x + (pToVerts[i].x - pFromVerts[i].x) * frac;
        pDstVerts[i].y = pFromVerts[i].y + (pToVerts[i].y - pFromVerts[i].y) * frac;
    }
}

/*
================
FeckLibRenderLERPFeckObject

The colour between those of two objects
================
*/
void FeckLibRenderLERPFeckObject(sFeckObject *pDstObject, sFeckObject *pToObj, sFeckObject *pFromObj, f32 frac)
{
    LERP_COLOUR(pDstObject->colour, pFromObj->colour, pToObj->colour, frac);
}

/*
================
FeckLibRenderLERPSpriteStates

A sprite's state between two others
================
*/
void FeckLibRenderLERPSpriteStates(sFeckObjectSpriteState *pDstState, sFeckObjectSpriteState *pToState,
        sFeckObjectSpriteState *pFromState, f32 frac)
{
    FeckLibRenderLERPVerts(pDstState->vert, pToState->vert, pFromState->vert, frac);

    LERP_COLOUR(pDstState->colour, pFromState->colour, pToState->colour, frac);

    pDstState->aboutX = pFromState->aboutX + (pToState->aboutX - pFromState->aboutX) * frac;
    pDstState->aboutY = pFromState->aboutY + (pToState->aboutY - pFromState->aboutY) * frac;
    pDstState->height = pFromState->height + (int) ((pToState->height - pFromState->height) * frac);
    pDstState->rotAngle = pFromState->rotAngle + (pToState->rotAngle - pFromState->rotAngle) * frac;

    pDstState->uOffset = pFromState->uOffset + (pToState->uOffset - pFromState->uOffset) * frac;
    pDstState->vOffset = pFromState->vOffset + (pToState->vOffset - pFromState->vOffset) * frac;

    pDstState->pTexture = pToState->pTexture;
}

/*
================
FeckLibRenderLERPAnimStates

An animation's state between two others
================
*/
void FeckLibRenderLERPAnimStates(sFeckObjectAnimState *pDstState, sFeckObjectAnimState *pToState,
        sFeckObjectAnimState *pFromState, f32 frac)
{
    LERP_COLOUR(pDstState->colour, pFromState->colour, pToState->colour, frac);

    pDstState->origin.x = pFromState->origin.x + (pToState->origin.x - pFromState->origin.x) * frac;
    pDstState->origin.y = pFromState->origin.y + (pToState->origin.y - pFromState->origin.y) * frac;
    pDstState->origin.z = pFromState->origin.z + (pToState->origin.z - pFromState->origin.z) * frac;

    pDstState->rotMat.Xx = pFromState->rotMat.Xx + (pToState->rotMat.Xx - pFromState->rotMat.Xx) * frac;
    pDstState->rotMat.Xy = pFromState->rotMat.Xy + (pToState->rotMat.Xy - pFromState->rotMat.Xy) * frac;
    pDstState->rotMat.Xz = pFromState->rotMat.Xz + (pToState->rotMat.Xz - pFromState->rotMat.Xz) * frac;
    pDstState->rotMat.Yx = pFromState->rotMat.Yx + (pToState->rotMat.Yx - pFromState->rotMat.Yx) * frac;
    pDstState->rotMat.Yy = pFromState->rotMat.Yy + (pToState->rotMat.Yy - pFromState->rotMat.Yy) * frac;
    pDstState->rotMat.Yz = pFromState->rotMat.Yz + (pToState->rotMat.Yz - pFromState->rotMat.Yz) * frac;
    pDstState->rotMat.Zx = pFromState->rotMat.Zx + (pToState->rotMat.Zx - pFromState->rotMat.Zx) * frac;
    pDstState->rotMat.Zy = pFromState->rotMat.Zy + (pToState->rotMat.Zy - pFromState->rotMat.Zy) * frac;
    pDstState->rotMat.Zz = pFromState->rotMat.Zz + (pToState->rotMat.Zz - pFromState->rotMat.Zz) * frac;
}

/*
================
FeckLibRenderLERPTextStates

A text's state between two others
================
*/
void FeckLibRenderLERPTextStates(sFeckObjectTextState *pDstState, sFeckObjectTextState *pToState,
        sFeckObjectTextState *pFromState, f32 frac)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        pDstState->vert[i].x = pFromState->vert[i].x + (pToState->vert[i].x - pFromState->vert[i].x) * frac;
        pDstState->vert[i].y = pFromState->vert[i].y + (pToState->vert[i].y - pFromState->vert[i].y) * frac;
    }
    LERP_COLOUR(pDstState->colour, pFromState->colour, pToState->colour, frac);

    pDstState->zoom = pFromState->zoom + (int) ((pToState->zoom - pFromState->zoom) * frac);

    pDstState->scrollRate.x = pFromState->scrollRate.x + (pToState->scrollRate.x - pFromState->scrollRate.x) * frac;
    pDstState->scrollRate.y = pFromState->scrollRate.y + (pToState->scrollRate.y - pFromState->scrollRate.y) * frac;
}

/*
================
FeckLibRenderLERPSpriteState

The state in which a sprite is drawn, between its old and its new one. The state can also have a fraction itself
================
*/
void FeckLibRenderLERPSpriteState(sFeckObjectSpriteState *pDstState, sFeckObjectSprite *pSprite, f32 renderFrac)
{
    f32 frac;

    if (renderFrac == 0.0f) {
        memcpy(pDstState, &pSprite->state[(int) pSprite->objHead.prevState], sizeof(*pDstState));
    } else if (renderFrac >= 1.0f) {
        if ((int) pSprite->objHead.state != pSprite->objHead.state) {
            sFeckObjectSpriteState *pStateFrom;
            sFeckObjectSpriteState *pStateTo;

            pStateFrom = &pSprite->state[(int) pSprite->objHead.prevState];
            pStateTo = &pSprite->state[(int) (pSprite->objHead.state + 1.0f)];

            // BUG: the whole of state, where only the part behind its point is meant
            frac = pSprite->objHead.state;
            FeckLibRenderLERPSpriteStates(pDstState, pStateTo, pStateFrom, frac);
        } else {
            memcpy(pDstState, &pSprite->state[(int) pSprite->objHead.state], sizeof(*pDstState));
        }
    } else {
        sFeckObjectSpriteState *pStateFrom;
        sFeckObjectSpriteState *pStateTo;

        pStateFrom = &pSprite->state[(int) pSprite->objHead.prevState];
        pStateTo = &pSprite->state[(int) pSprite->objHead.state];

        frac = renderFrac;
        FeckLibRenderLERPSpriteStates(pDstState, pStateTo, pStateFrom, frac);
    }
}

/*
================
FeckLibRenderLERPAnimState

The state in which an animation is drawn, between its old and its new one
================
*/
void FeckLibRenderLERPAnimState(sFeckObjectAnimState *pDstState, sFeckObjectAnim *pAnim, f32 renderFrac)
{
    f32 frac;

    if (renderFrac == 0.0f) {
        memcpy(pDstState, &pAnim->state[(int) pAnim->objHead.prevState], sizeof(*pDstState));
    } else {
        if (renderFrac >= 1.0f) {
            memcpy(pDstState, &pAnim->state[(int) pAnim->objHead.state], sizeof(*pDstState));
        } else {
            sFeckObjectAnimState *pStateFrom;
            sFeckObjectAnimState *pStateTo;

            pStateFrom = &pAnim->state[(int) pAnim->objHead.prevState];
            pStateTo = &pAnim->state[(int) pAnim->objHead.state];

            frac = renderFrac;

            FeckLibRenderLERPAnimStates(pDstState, pStateTo, pStateFrom, frac);
        }
    }
}

/*
================
FeckLibRenderLERPLayerStates

A layer's state between two others
================
*/
void FeckLibRenderLERPLayerStates(sFeckObjectLayerState *pDstState, sFeckObjectLayerState *pToState,
        sFeckObjectLayerState *pFromState, f32 frac)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        pDstState->vert[i].x = pFromState->vert[i].x + (pToState->vert[i].x - pFromState->vert[i].x) * frac;
        pDstState->vert[i].y = pFromState->vert[i].y + (pToState->vert[i].y - pFromState->vert[i].y) * frac;
    }
    LERP_COLOUR(pDstState->colour, pFromState->colour, pToState->colour, frac);

    pDstState->pTexture = pToState->pTexture;
}

/*
================
FeckLibRenderLERPLayerState

The state in which a layer is drawn, between its old and its new one
================
*/
void FeckLibRenderLERPLayerState(sFeckObjectLayerState *pDstState, sFeckObjectLayer *pLayer, f32 renderFrac)
{
    f32 frac;

    if (renderFrac == 0.0f) {
        memcpy(pDstState, &pLayer->state[(int) pLayer->objHead.prevState], sizeof(*pDstState));
    } else {
        if (renderFrac >= 1.0f) {
            memcpy(pDstState, &pLayer->state[(int) pLayer->objHead.state], sizeof(*pDstState));
        } else {
            sFeckObjectLayerState *pStateFrom;
            sFeckObjectLayerState *pStateTo;

            pStateFrom = &pLayer->state[(int) pLayer->objHead.prevState];
            pStateTo = &pLayer->state[(int) pLayer->objHead.state];

            frac = renderFrac;
            FeckLibRenderLERPLayerStates(pDstState, pStateTo, pStateFrom, frac);
        }
    }
}

/*
================
FeckLibRenderLERPTextState

The state in which a text is drawn, between its old and its new one
================
*/
void FeckLibRenderLERPTextState(sFeckObjectTextState *pDstState, sFeckObjectText *pText, f32 renderFrac)
{
    f32 frac;

    if (renderFrac == 0.0f) {
        memcpy(pDstState, &pText->state[(int) pText->objHead.prevState], sizeof(*pDstState));
    } else {
        if (renderFrac >= 1.0f) {
            memcpy(pDstState, &pText->state[(int) pText->objHead.state], sizeof(*pDstState));
        } else {
            sFeckObjectTextState *pStateFrom;
            sFeckObjectTextState *pStateTo;

            pStateFrom = &pText->state[(int) pText->objHead.prevState];
            pStateTo = &pText->state[(int) pText->objHead.state];

            frac = renderFrac;
            FeckLibRenderLERPTextStates(pDstState, pStateTo, pStateFrom, frac);
        }
    }
}

/*
================
FeckLibRenderLERPSprite

A sprite between that of the old menu and that of the new one
================
*/
void FeckLibRenderLERPSprite(sFeckObjectSprite *pDstSprite, sFeckObjectSpriteState *pDstState,
        sFeckObjectSprite *pToSprite, sFeckObjectSprite *pFromSprite, f32 frac)
{
    sFeckObjectSpriteState stateTo;
    sFeckObjectSpriteState stateFrom;

    // BUG: pToSprite without the & is meant. This copies what stands on the stack
    memcpy(pDstSprite, &pToSprite, sizeof(*pDstSprite));
    memcpy(pDstState, &pToSprite->state[(int) pToSprite->objHead.state], sizeof(*pDstState));

    FeckLibRenderLERPFeckObject((sFeckObject *) pDstSprite, (sFeckObject *) pToSprite, (sFeckObject *) pFromSprite,
            frac);

    FeckLibRenderLERPSpriteState(&stateTo, pToSprite, pToSprite->objHead.renderFrac);
    FeckLibRenderLERPSpriteState(&stateFrom, pFromSprite, pFromSprite->objHead.renderFrac);

    FeckLibRenderLERPSpriteStates(pDstState, &stateTo, &stateFrom, frac);
}

/*
================
FeckLibRenderLERPLayer

A layer between that of the old menu and that of the new one
================
*/
void FeckLibRenderLERPLayer(sFeckObjectLayer *pDstLayer, sFeckObjectLayerState *pDstState, sFeckObjectLayer *pToLayer,
        sFeckObjectLayer *pFromLayer, f32 frac)
{
    sFeckObjectLayerState stateTo;
    sFeckObjectLayerState stateFrom;

    if (pDstLayer) {
        FeckLibRenderLERPFeckObject((sFeckObject *) pDstLayer, (sFeckObject *) pToLayer, (sFeckObject *) pFromLayer,
                frac);
    }

    FeckLibRenderLERPLayerState(&stateTo, pToLayer, pToLayer->objHead.renderFrac);
    FeckLibRenderLERPLayerState(&stateFrom, pFromLayer, pFromLayer->objHead.renderFrac);

    FeckLibRenderLERPLayerStates(pDstState, &stateTo, &stateFrom, frac);
}

/*
================
FeckLibRenderMoveVerts

Moves four corners
================
*/
void FeckLibRenderMoveVerts(sVec2 *pVerts, f32 x, f32 y)
{
    pVerts->x += x;
    pVerts->y += y;
    pVerts++;
    pVerts->x += x;
    pVerts->y += y;
    pVerts++;
    pVerts->x += x;
    pVerts->y += y;
    pVerts++;
    pVerts->x += x;
    pVerts->y += y;
}

/*
================
FeckLibRenderSpriteUV

Draws a texture with the given corners and texture coordinates
================
*/
void FeckLibRenderSpriteUV(sFeckColour colour, sFeckTexture *pTexture, sVec2 *verts, sVec2 *texCoords)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    sXSprite sprite;

    MODULATE_COLOUR(colour, pG->objectColour);

    sprite.pos[0].x = verts[0].x;
    sprite.pos[0].y = verts[0].y;
    sprite.pos[0].z = 0.1f;
    sprite.texture[0].x = texCoords[0].x;
    sprite.texture[0].y = texCoords[0].y;

    sprite.pos[1].x = verts[1].x;
    sprite.pos[1].y = verts[1].y;
    sprite.pos[1].z = 0.1f;
    sprite.texture[1].x = texCoords[1].x;
    sprite.texture[1].y = texCoords[1].y;

    sprite.pos[2].x = verts[3].x;
    sprite.pos[2].y = verts[3].y;
    sprite.pos[2].z = 0.1f;
    sprite.texture[2].x = texCoords[3].x;
    sprite.texture[2].y = texCoords[3].y;

    sprite.pos[3].x = verts[2].x;
    sprite.pos[3].y = verts[2].y;
    sprite.pos[3].z = 0.1f;
    sprite.texture[3].x = texCoords[2].x;
    sprite.texture[3].y = texCoords[2].y;

    sprite.r = COLOUR_R(colour);
    sprite.g = COLOUR_G(colour);
    sprite.b = COLOUR_B(colour);
    sprite.a = COLOUR_A(colour);

    XSetTexture(0, NULL);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);
    XSetTexture(0, (sXTexture *) pTexture);

    if (FontCharOnScreen(sprite.pos)) {
        XSprite(&sprite);
    }
}

/*
================
FeckLibRenderSpriteX

Draws a texture with the given corners. bTiledTexture repeats it at its own size, otherwise it is stretched
================
*/
void FeckLibRenderSpriteX(sFeckColour colour, sFeckTexture *pTexture, sVec2 *verts, bool bTiledTexture, f32 uOffset,
        f32 vOffset)
{
    int i;

    // a tag that can't be a texture's width is the address of the texture itself
    if (pTexture) {
        if (pTexture->tag == 0 || pTexture->tag > 2048) {
            pTexture = (sFeckTexture *) pTexture->tag;
        }
    }

    if (bTiledTexture == false || !pTexture) {
        sVec2 texCoords[4] = {
            { 0.0f, 1.0f },
            { 1.0f, 1.0f },
            { 0.0f, 0.0f },
            { 1.0f, 0.0f }
        };

        if (pTexture) {
            texCoords[0].y = ((sXTexture *) pTexture)->height;
            texCoords[1].y = ((sXTexture *) pTexture)->height;
            texCoords[1].x = ((sXTexture *) pTexture)->width;
            texCoords[3].x = ((sXTexture *) pTexture)->width;

            if (uOffset != 0.0f || vOffset != 0.0f) {
                bTiledTexture = true;
                for (i = 0; i < 4; i++) {
                    texCoords[i].x += uOffset * ((sXTexture *) pTexture)->width;
                    texCoords[i].y += vOffset * ((sXTexture *) pTexture)->height;
                }
            }
        }

        XTexClamp(bTiledTexture ? X_CLAMP_REPEAT : X_CLAMP_CLAMP);

        FeckLibRenderSpriteUV(colour, pTexture, verts, texCoords);
    } else {
        sVec2 tiled[4];
        f32 texX;
        f32 texY;

        texX = verts[1].x - verts[0].x;
        texY = (verts[2].y - verts[0].y) * 1.5f;

        XTexClamp(X_CLAMP_REPEAT);

        tiled[0].x = 0.0f;
        tiled[0].y = texY;
        tiled[1].x = texX;
        tiled[1].y = texY;
        tiled[2].x = 0.0f;
        tiled[2].y = 0.0f;
        tiled[3].x = texX;
        tiled[3].y = 0.0f;

        for (i = 0; i < 4; i++) {
            tiled[i].x += uOffset * ((sXTexture *) pTexture)->width;
            tiled[i].y += vOffset * ((sXTexture *) pTexture)->height;
        }

        FeckLibRenderSpriteUV(colour, pTexture, verts, tiled);
    }
}

/*
================
FeckLibRenderSubScissor

Cuts off what is drawn at this box, but no further out than that of the layer
================
*/
void FeckLibRenderSubScissor(s32 left, s32 top, s32 right, s32 bottom)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    s32 temp;
    s32 height;
    s32 width;

    left = MAX(pG->left, left);
    top = MAX(pG->top, top);

    right += 15;

    right = MIN(pG->right, right);
    bottom = MIN(pG->bottom, bottom);

    if (right < left) {
        temp = right;
        right = left;
        left = temp;
    }
    if (bottom < top) {
        temp = bottom;
        bottom = top;
        top = temp;
    }

    // keep it on the screen
    if (top < 0) {
        bottom += top;
        top = 0;
    } else if (top > XGetInteger(X_INTEGER_HEIGHT) - 2) {
        top = XGetInteger(X_INTEGER_HEIGHT) - 2;
    }
    if (left < 0) {
        right += left;
        left = 0;
    } else if (left > XGetInteger(X_INTEGER_WIDTH) - 2) {
        left = XGetInteger(X_INTEGER_WIDTH) - 2;
    }

    height = bottom - top;
    if (height > XGetInteger(X_INTEGER_HEIGHT) - 2) {
        height = XGetInteger(X_INTEGER_HEIGHT) - 2;
    }
    width = right - left;
    if (width > XGetInteger(X_INTEGER_WIDTH) - 2) {
        width = XGetInteger(X_INTEGER_WIDTH) - 2;
    }

    // BUG: top + height is meant
    if (left + width <= 0 || right + height <= 0 || width <= 0 || height <= 0) {
        XScissor(0, 0, 1, 1);
        return;
    }

    XScissor(left, top, width, height);
}

/*
================
FeckLibRenderLayer

Draws a layer with its objects
================
*/
void FeckLibRenderLayer(sFeckObjectLayer *pLayer)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    sFeckObjectLayerState layerState;
    s32 state;
    bool bFullScreenDontUseOffset;
    bool bGreyedOutObject;
    f32 smoothMenuFrac;
    f32 smoothRenderFrac;
    u32 storeGlobalColour;

    state = (int) pLayer->objHead.state;
    bFullScreenDontUseOffset = false;
    bGreyedOutObject = false;

    if (gFeckLibVar.menuFrac < 1.0f) {
        smoothMenuFrac = (sinf((gFeckLibVar.menuFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothMenuFrac = 1.0f;
    }
    if (pLayer->objHead.renderFrac < 1.0f) {
        smoothRenderFrac = (sinf((pLayer->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothRenderFrac = 1.0f;
    }

    pG->pLayer = pLayer;
    pG->pObj = &pLayer->objHead;
    gFeckLibVar.pCurrentLayer = pLayer;

    // this one fills the screen
    if (pLayer->objHead.objectFlags & FECK_OBJ_FULL_SCREEN) {
        f32 xScale = 1.0f;
        f32 yScale = 1.0f;
        f32 x = 0.0f;

        bFullScreenDontUseOffset = true;

        xScale /= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        yScale /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

        pLayer->state[state].vert[0].x = x;
        pLayer->state[state].vert[0].y = 0.0f;
        pLayer->state[state].vert[1].x = xScale * XGetInteger(X_INTEGER_WIDTH);
        pLayer->state[state].vert[1].y = 0.0f;
        pLayer->state[state].vert[2].x = x;
        pLayer->state[state].vert[2].y = yScale * XGetInteger(X_INTEGER_HEIGHT);
        pLayer->state[state].vert[3].x = xScale * XGetInteger(X_INTEGER_WIDTH);
        pLayer->state[state].vert[3].y = yScale * XGetInteger(X_INTEGER_HEIGHT);
    }

    if (pLayer->objHead.pFadeObject && gFeckLibVar.menuFrac < 1.0f) {
        FeckLibRenderLERPLayer(NULL, &layerState, pLayer, (sFeckObjectLayer *) pLayer->objHead.pFadeObject,
                smoothMenuFrac);
    } else {
        FeckLibRenderLERPLayerState(&layerState, pLayer, smoothRenderFrac);
    }

    if (pLayer->objHead.objectFlags & FECK_OBJ_GREYED) {
        bGreyedOutObject = true;
        if (pLayer->objHead.numStates < 3) {
            COLOUR_R(pG->objectColour) >>= 1;
            COLOUR_G(pG->objectColour) >>= 1;
            COLOUR_B(pG->objectColour) >>= 1;
        }
    }

    MODULATE_COLOUR(layerState.colour, pG->objectColour);

    if ((pLayer->objHead.objectFlags & FECK_OBJ_TEXTURED) && COLOUR_A(layerState.colour)) {
        if (gFeckLibResVar.pFeckProject->m_altY == 61) {
            if (bFullScreenDontUseOffset) {
                layerState.vert[0].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
                layerState.vert[1].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);

                layerState.vert[0].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
                layerState.vert[1].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
            }
        } else if (!(pLayer->objHead.objectFlags & FECK_OBJ_HIDDEN)) {
            if (bFullScreenDontUseOffset) {
                layerState.vert[0].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
                layerState.vert[2].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
                layerState.vert[0].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
                layerState.vert[1].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
            }

            gFeckLibVar.pCurrentObj = &pLayer->objHead;

            FeckLibRenderSpriteX(layerState.colour, layerState.pTexture, layerState.vert,
                    (pLayer->objHead.objectFlags & FECK_OBJ_TILED) != 0, 0.0f, 0.0f);

            if (bFullScreenDontUseOffset) {
                layerState.vert[0].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
                layerState.vert[2].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
                layerState.vert[0].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
                layerState.vert[1].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
            }
        }
    }

    pG->layerX = layerState.vert[0].x;
    pG->layerY = layerState.vert[0].y;

    // to the screen's coordinates
    layerState.vert[0].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
    layerState.vert[1].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
    layerState.vert[0].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
    layerState.vert[1].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
    layerState.vert[0].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
    layerState.vert[3].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
    layerState.vert[0].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    layerState.vert[3].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);

    pG->left = (int) layerState.vert[0].x;
    pG->right = (int) layerState.vert[1].x;
    pG->top = (int) layerState.vert[0].y;
    pG->bottom = (int) layerState.vert[3].y;

    FeckLibRenderSubScissor((int) layerState.vert[0].x, (int) layerState.vert[0].y, (int) layerState.vert[3].x,
            (int) layerState.vert[3].y);

    // BUG: only y goes back, so the test of the objects below has x and y in different coordinates
    layerState.vert[0].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    layerState.vert[3].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    layerState.vert[0].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
    layerState.vert[3].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

    storeGlobalColour = pG->objectColour;
    if (pLayer->objHead.objectFlags & FECK_OBJ_COLOURS_CHILDREN) {
        MODULATE_COLOUR(pG->objectColour, layerState.colour);
    }

    if (pLayer->pObjectLst) {
        sVec3 vec3[4];

        vec3[0].x = layerState.vert[0].x;
        vec3[1].x = layerState.vert[1].x;
        vec3[2].x = layerState.vert[2].x;
        vec3[3].x = layerState.vert[3].x;
        vec3[0].y = layerState.vert[0].y;
        vec3[1].y = layerState.vert[1].y;
        vec3[2].y = layerState.vert[2].y;
        vec3[3].y = layerState.vert[3].y;
        if (FontCharOnScreen(vec3)) {
            FeckLibRenderObjects(pLayer->pObjectLst);
        }
    }

    pG->objectColour = storeGlobalColour;

    gFeckLibVar.pCurrentObj = &pLayer->objHead;

    FeckLibProcessObjectScripts(&pLayer->objHead, FECKLIB_EVENT_PER_FRAME_POST_DISPLAY);

    XScissor(0, 0, (int) pG->renderWidth, (int) pG->renderHeight);

    if (bGreyedOutObject) {
        if (pLayer->objHead.numStates < 3) {
            COLOUR_R(pG->objectColour) <<= 1;
            COLOUR_G(pG->objectColour) <<= 1;
            COLOUR_B(pG->objectColour) <<= 1;
        }
    }
}

/*
================
FeckLibRenderSprite

Draws a sprite, with its shadow
================
*/
void FeckLibRenderSprite(sFeckObjectSprite *pSprite)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    sFeckObjectSprite sprite;
    sFeckObjectSpriteState state;
    bool bTiled;
    f32 smoothMenuFrac;
    f32 smoothRenderFrac;

    if (gFeckLibVar.menuFrac < 1.0f) {
        smoothMenuFrac = (sinf((gFeckLibVar.menuFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothMenuFrac = 1.0f;
    }
    if (pSprite->objHead.renderFrac < 1.0f) {
        smoothRenderFrac = (sinf((pSprite->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothRenderFrac = 1.0f;
    }

    if (pSprite->objHead.objectFlags & FECK_OBJ_HIDDEN) {
        return;
    }

    XDepthMask(false);

    // a film hides what is behind it
    if (strncmp(pSprite->objHead.name, "AVI_", 4) == 0) {
        XBlendFunc(0, X_BLEND_NONE);
    } else {
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    }

    if (pSprite->objHead.pFadeObject && gFeckLibVar.menuFrac < 1.0f) {
        FeckLibRenderLERPSprite(&sprite, &state, pSprite, (sFeckObjectSprite *) pSprite->objHead.pFadeObject,
                smoothMenuFrac);
    } else {
        FeckLibRenderLERPSpriteState(&state, pSprite, smoothRenderFrac);
    }

    if (COLOUR_A(state.colour) == 0) {
        return;
    }

    FeckLibRotateSpriteStateVerts(&state, state.vert);
    FeckLibRenderMoveVerts(state.vert, pG->layerX, pG->layerY);

    bTiled = (pSprite->objHead.objectFlags & FECK_OBJ_TILED) != 0;

    // the shadow
    if (state.height) {
        sFeckMenu *pMenu = FeckLibCurrentMenu();
        sFeckColour colour = state.colour;
        f32 x = 2.0f;
        f32 y = 2.0f;

        if (pMenu) {
            f32 shadowDir = pMenu->shadowDirection;
            sFeckMenu *pPrev = FeckLibPrevMenu();

            if (pPrev && gFeckLibVar.menuFrac < 1.0f) {
                shadowDir = pPrev->shadowDirection
                        + (pMenu->shadowDirection - pPrev->shadowDirection) * smoothMenuFrac;
            }

            x = state.height * sinf(shadowDir * ONE_DEGREE);
            y = -state.height * cosf(shadowDir * ONE_DEGREE);
        }

        FeckLibRenderMoveVerts(state.vert, x, y);
        COLOUR_R(state.colour) = 0;
        COLOUR_G(state.colour) = 0;
        COLOUR_B(state.colour) = 0;
        COLOUR_A(state.colour) /= 2;
        FeckLibRenderSpriteX(state.colour, state.pTexture, state.vert, bTiled, state.uOffset, state.vOffset);
        FeckLibRenderMoveVerts(state.vert, -x, -y);
        state.colour = colour;
    }

    if (pG->bFlashCurrentOption) {
        FeckLibRenderSpriteX(FeckLibRenderOptionColour(&pSprite->objHead, state.colour, pG->flashOptionColour),
                state.pTexture, state.vert, bTiled, state.uOffset, state.vOffset);
    } else {
        FeckLibRenderSpriteX(state.colour, state.pTexture, state.vert, bTiled, state.uOffset, state.vOffset);
    }

    XDepthMask(true);
}

/*
================
FeckLibRenderSetFlashOption

Sets whether the option that is chosen flashes, and in which colour
================
*/
void FeckLibRenderSetFlashOption(bool bEnableFlashCurrentOption, u32 colourOfFlash)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;

    pG->bFlashCurrentOption = bEnableFlashCurrentOption;
    pG->flashOptionColour = colourOfFlash;
}

/*
================
FeckLibRenderOptionColour

The colour of an object now if it belongs to the option that is chosen, which flashes. Otherwise colour
================
*/
u32 FeckLibRenderOptionColour(sFeckObject *pObj, u32 colour, u32 colour2)
{
    sFeckMenu *pMenu = FeckLibCurrentMenu();

    if (pMenu) {
        sFeckOptions *pOptions = &pMenu->pCurrentLayer->layerOptions;
        bool bChangeIt = false;

        if (pOptions->numOptions) {
            int i;

            for (i = 0; i < 8; i++) {
                if (pObj == pOptions->options[pOptions->currentOption].pObject[i]) {
                    bChangeIt = true;
                    break;
                }
            }

            if (bChangeIt) {
                u32 newColour = colour;
                f32 timer = gFeckLibVar.optionFrac + 3.9f;

                if (pObj->type == FECK_OBJ_TYPE_SPRITE) {
                    if (pObj->numStates > 1) {
                        newColour = ((sFeckObjectSprite *) pObj)->state[1].colour;
                    }
                }

                timer = timer / 2.9f;
                timer = fmodf(timer, 2.0f);

                // to the other colour in the first half, and back in the second. The macro is four statements,
                // so newColour gets the value of its first one before the other three
                if (timer > 0.0f && timer < 1.0f) {
                    newColour = LERP_COLOUR(newColour, colour, colour2, timer);
                } else if (timer >= 1.0f && timer < 2.0f) {
                    timer = 2.0f - timer;
                    newColour = LERP_COLOUR(newColour, colour, colour2, timer);
                }

                return newColour;
            }
        }
    }

    return colour;
}

/*
================
FeckLibRenderText

Draws a text
================
*/
void FeckLibRenderText(sFeckObjectText *pText)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    f32 smoothRenderFrac;
    sFeckObjectTextState textState;

    if (!pText) {
        return;
    }

    if (pText->objHead.renderFrac < 1.0f) {
        smoothRenderFrac = (sinf((pText->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothRenderFrac = 1.0f;
    }

    memcpy(&textState, &pText->state[(int) pText->objHead.state], sizeof(textState));

    FeckLibRenderLERPTextState(&textState, pText, smoothRenderFrac);

    MODULATE_COLOUR(textState.colour, pG->objectColour);

    if (pG->bFlashCurrentOption) {
        textState.colour = FeckLibRenderOptionColour(&pText->objHead, textState.colour, pG->flashOptionColour);
    }

    FontSetColour(textState.colour);

    FeckLibRenderMoveVerts(textState.vert, pG->layerX, pG->layerY);

    FontSetResidentFont(pText->fontNum);
    FontSetZoom(textState.zoom / 100.0f);
    FontSetWidthScale(pText->widthScale / 100.0f);
    FontSetNonProportional(pText->bNonProportional > 0);
    FontSetHorizSpacing(pText->horizSpacing);
    FontSetVertSpacing(pText->vertSpacing);
    FontSetJustify(pText->horizJustify, pText->vertJustify);
    FontSetBox((int) textState.vert[0].x, (int) textState.vert[0].y, (int) textState.vert[3].x,
            (int) textState.vert[3].y);
    FontSetScissor(false);

    if (pText->translationNumber == 0) {
        return;
    }
    if (COLOUR_A(textState.colour) == 0) {
        return;
    }

    if (pText->bScissor) {
        // to the screen's coordinates
        textState.vert[0].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[3].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[0].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[3].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[0].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[3].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[0].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[3].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

        FeckLibRenderSubScissor((int) textState.vert[0].x, (int) textState.vert[0].y, (int) textState.vert[3].x,
                (int) textState.vert[3].y);

        // and back
        textState.vert[0].x /= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[3].x /= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[0].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[3].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[0].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[3].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[0].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[3].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    }

    if (textState.zoom == 1.0f) {
        XTexFilter(X_FILTER_NEAREST, X_FILTER_NEAREST);
    }

    // the numbers from 100000 are texts of the project itself, for tests
    if (pText->translationNumber > 99999) {
        u32 idx = pText->translationNumber - 100000;

        if (gFeckLibResVar.pFeckProject && gFeckLibResVar.pFeckProject->pDebugTextRes
                && idx < gFeckLibResVar.pFeckProject->pDebugTextRes->numStrings) {
            char *pMsg = gFeckLibResVar.pFeckProject->pDebugTextRes->pStrings[idx].text;

            if (pMsg) {
                FontUpdateScrollAsc(textState.scrollRate.x, textState.scrollRate.y, &pText->scrollOffset.x,
                        &pText->scrollOffset.y, pMsg);
                FontSetOffset(pText->scrollOffset.x, pText->scrollOffset.y);
                FontPrintAsc(textState.vert[0].x, textState.vert[0].y, true, pMsg);
            }
        }
    } else if (pText->translationNumber) {
        char *pMsg = StringTableGetString(pText->translationNumber);

        if (pMsg && *pMsg) {
            FontUpdateScrollAsc(textState.scrollRate.x, textState.scrollRate.y, &pText->scrollOffset.x,
                    &pText->scrollOffset.y, pMsg);
            FontSetOffset(pText->scrollOffset.x, pText->scrollOffset.y);
            FontPrintAsc(textState.vert[0].x, textState.vert[0].y, true, pMsg);
        } else {
            char msgBuf[256];

            sprintf(msgBuf, "Text %d Not Found", pText->translationNumber);
            FontUpdateScrollAsc(textState.scrollRate.x, textState.scrollRate.y, &pText->scrollOffset.x,
                    &pText->scrollOffset.y, msgBuf);
            FontSetOffset(pText->scrollOffset.x, pText->scrollOffset.y);
            FontPrintAsc(textState.vert[0].x, textState.vert[0].y, true, msgBuf);
        }
    }

    if (pText->bScissor) {
        XScissor(pG->left, pG->top, pG->right - pG->left, pG->bottom - pG->top);
    }

    if (textState.zoom == 1.0f) {
        XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);
    }
}

f32 gFeckFOV = 55.0f;

/*
================
FeckLibRenderAnim

Does nothing any more
================
*/
void FeckLibRenderAnim(sFeckObjectAnim *pAnim)
{
    sFeckObjectAnimState state;                            // unused, like animOut: what drew the animation is gone
    static sAnimOutput animOut;

    sinf((pAnim->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE);    // the result isn't used
}

/*
================
FeckLibRenderLERPModelStates

A model's state between two others
================
*/
void FeckLibRenderLERPModelStates(sFeckObjectModelState *pDstState, sFeckObjectModelState *pToState,
        sFeckObjectModelState *pFromState, f32 frac)
{
    sQtn qTo;
    sQtn qFrom;
    sQtn qDst;

    pDstState->origin.x = pFromState->origin.x + (pToState->origin.x - pFromState->origin.x) * frac;
    pDstState->origin.y = pFromState->origin.y + (pToState->origin.y - pFromState->origin.y) * frac;
    pDstState->origin.z = pFromState->origin.z + (pToState->origin.z - pFromState->origin.z) * frac;

    Qtn_FromMat(&qTo, &pToState->rotMat);
    Qtn_FromMat(&qFrom, &pFromState->rotMat);
    Qtn_Slerp(&qDst, &qFrom, &qTo, frac);
    Qtn_ToMat(&pDstState->rotMat, &qDst);
}

/*
================
FeckLibRenderLERPModelState

The state in which a model is drawn, between its old and its new one
================
*/
void FeckLibRenderLERPModelState(sFeckObjectModelState *pDstState, sFeckObjectModel *pModel, f32 renderFrac)
{
    f32 frac;

    if (renderFrac == 0.0f) {
        memcpy(pDstState, &pModel->state[(int) pModel->objHead.prevState], sizeof(*pDstState));
    } else {
        if (renderFrac >= 1.0f) {
            memcpy(pDstState, &pModel->state[(int) pModel->objHead.state], sizeof(*pDstState));
        } else {
            sFeckObjectModelState *pStateFrom;
            sFeckObjectModelState *pStateTo;

            pStateFrom = &pModel->state[(int) pModel->objHead.prevState];
            pStateTo = &pModel->state[(int) pModel->objHead.state];

            frac = renderFrac;
            FeckLibRenderLERPModelStates(pDstState, pStateTo, pStateFrom, frac);
        }
    }
}

u32 gTVColour = 0xA8B8B8FF;
f32 fake_left = 15.0f;
f32 fake_right = 625.0f;
f32 fake_top = 15.0f;
f32 fake_bottom = 450.0f;
f32 LEFT_left = 16.0f;
f32 LEFT_Top = 61.0f;
f32 LEFT_Right = 40.0f;
f32 LEFT_bottom = 416.0f;
f32 RIGHT_left = 600.0f;
f32 RIGHT_Top = 61.0f;
f32 RIGHT_Right = 632.0f;
f32 RIGHT_bottom = 416.0f;
f32 TOP_left = 16.0f;
f32 TOP_Top = 32.0f;
f32 TOP_Right = 632.0f;
f32 TOP_bottom = 61.0f;
f32 BOTTOM_left = 16.0f;
f32 BOTTOM_Top = 416.0f;
f32 BOTTOM_Right = 632.0f;
f32 BOTTOM_bottom = 448.0f;

float TEST_BikeScale = 1.0f;
int TEST_Light1I = 30;
int TEST_Light2I = 220;
int TEST_Light3I = 170;
int TEST_Light4I = 140;

/*
================
FeckLibRenderModel

Draws a model. All of them turn
================
*/
void FeckLibRenderModel(sFeckObjectModel *pModel)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    sFeckObjectModelState state;
    f32 smoothRenderFrac;
    sXMD *pModelData[2] = { 0 };
    static f32 rotateAllObjects = 0.0f;
    static f32 rotateAllObjectsSpeed = 0.04f;

    // each bike sets the animated texture to its own frame
    if (strncmp(pModel->objHead.name, "Terranova_Bike", 14) == 0) {
        X_ATXSetToFrame(1, 1);
    }
    if (strncmp(pModel->objHead.name, "Vixen_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 2);
    }
    if (strncmp(pModel->objHead.name, "Pallus_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 3);
    }
    if (strncmp(pModel->objHead.name, "Starcom_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 4);
    }
    if (strncmp(pModel->objHead.name, "Talon_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 5);
    }
    if (strncmp(pModel->objHead.name, "Mantis_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 6);
    }
    if (strncmp(pModel->objHead.name, "Scarecrow_Bike", 14) == 0) {
        X_ATXSetToFrame(1, 7);
    }
    if (strncmp(pModel->objHead.name, "Templar_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 8);
    }

    if (pModel->objHead.renderFrac < 1.0f) {
        smoothRenderFrac = (sinf((pModel->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;
    } else {
        smoothRenderFrac = 1.0f;
    }

    if (pModel->pModelData[0]) {
        pModelData[0] = (sXMD *) pModel->pModelData[0]->triangles;
    }
    if (pModel->pModelData[1]) {
        pModelData[1] = (sXMD *) pModel->pModelData[1]->triangles;
    }
    if (!pModel->pModelData[0]) {
        return;
    }

    FeckLibRenderLERPModelState(&state, pModel, smoothRenderFrac);

    XEnable(X_DEPTH_TEST);
    XDepthMask(true);

    XProjection(gFeckFOV, (float) (pG->right - pG->left) / (pG->bottom - pG->top), feckZNear, 1000.0f);
    XMatrixMode(X_VIEW);
    XLoadIdentity();
    XMatrixMode(X_MODEL);
    XLoadIdentity();

    XBlendFunc(0, X_BLEND_NONE);
    XDisable(X_BLEND);

    XEnable(X_LIGHTING);
    XLightingMode(X_LIGHT_DIRECTIONAL);

    XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 0.0f, 0.0f, TEST_Light1I, TEST_Light1I, TEST_Light1I);
    XEnable(X_LIGHT_0);

    XLight(X_LIGHT0, 10000.0f, 0.0f, -0.3f, 0.6f, TEST_Light2I, TEST_Light2I, TEST_Light2I);
    XEnable(X_LIGHT_1);

    XLight(X_LIGHT1, 10000.0f, 0.0f, -0.8f, -0.2f, TEST_Light3I, TEST_Light3I, TEST_Light3I);
    XEnable(X_LIGHT_2);

    // BUG: the third light replaces the second, X_LIGHT2 was meant
    XLight(X_LIGHT1, 10000.0f, 0.4f, -0.5f, 0.2f, TEST_Light4I, TEST_Light4I, TEST_Light4I);

    XPushMatrix();

    XTranslate(state.origin.x, state.origin.y, state.origin.z);
    XMultMatrix33(&state.rotMat);

    XRotate(rotateAllObjects, 0.0f, 1.0f, 0.0f);
    rotateAllObjects += rotateAllObjectsSpeed;

    XScale(TEST_BikeScale, TEST_BikeScale, TEST_BikeScale);

    if (pModel->pModelData[0]) {
        XRenderObject(pModelData[0]);
    }
    if (pModel->pModelData[1]) {
        XRenderObject(pModelData[1]);
    }

    XPopMatrix();

    XDisable(X_LIGHTING);

    XDepthMask(false);
    XDisable(X_DEPTH_TEST);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);
}

/*
================
FeckLibRenderDemoFakeTV

Draws a television round the picture. Nothing calls it
================
*/
void FeckLibRenderDemoFakeTV(void)
{
    if (gppTVTextures) {
        sXTexture *pXTX;
        sVec2 verts[4];
        u32 colour;
        float ScreenOffsetX = 0.0f;

        colour = gTVColour;

        pXTX = gppTVTextures[0];
        verts[0].x = LEFT_left + ScreenOffsetX;
        verts[0].y = LEFT_Top;
        verts[1].x = LEFT_Right + ScreenOffsetX;
        verts[1].y = LEFT_Top;
        verts[2].x = LEFT_left + ScreenOffsetX;
        verts[2].y = LEFT_bottom;
        verts[3].x = LEFT_Right + ScreenOffsetX;
        verts[3].y = LEFT_bottom;
        FeckLibRenderSpriteX(colour, (sFeckTexture *) pXTX, verts, false, 0.0f, 0.0f);

        pXTX = gppTVTextures[1];
        verts[0].x = TOP_left + ScreenOffsetX;
        verts[0].y = TOP_Top;
        verts[1].x = TOP_Right + ScreenOffsetX;
        verts[1].y = TOP_Top;
        verts[2].x = TOP_left + ScreenOffsetX;
        verts[2].y = TOP_bottom;
        verts[3].x = TOP_Right + ScreenOffsetX;
        verts[3].y = TOP_bottom;
        FeckLibRenderSpriteX(colour, (sFeckTexture *) pXTX, verts, false, 0.0f, 0.0f);

        pXTX = gppTVTextures[2];
        verts[0].x = RIGHT_left + ScreenOffsetX;
        verts[0].y = RIGHT_Top;
        verts[1].x = RIGHT_Right + ScreenOffsetX;
        verts[1].y = RIGHT_Top;
        verts[2].x = RIGHT_left + ScreenOffsetX;
        verts[2].y = RIGHT_bottom;
        verts[3].x = RIGHT_Right + ScreenOffsetX;
        verts[3].y = RIGHT_bottom;
        FeckLibRenderSpriteX(colour, (sFeckTexture *) pXTX, verts, false, 0.0f, 0.0f);

        pXTX = gppTVTextures[3];
        verts[0].x = BOTTOM_left + ScreenOffsetX;
        verts[0].y = BOTTOM_Top;
        verts[1].x = BOTTOM_Right + ScreenOffsetX;
        verts[1].y = BOTTOM_Top;
        verts[2].x = BOTTOM_left + ScreenOffsetX;
        verts[2].y = BOTTOM_bottom;
        verts[3].x = BOTTOM_Right + ScreenOffsetX;
        verts[3].y = BOTTOM_bottom;
        FeckLibRenderSpriteX(colour, (sFeckTexture *) pXTX, verts, false, 0.0f, 0.0f);
    }
}

/*
================
FeckLibRenderObjects

Draws a list of objects
================
*/
void FeckLibRenderObjects(sFeckObject *pObj)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;

    while (pObj) {
        bool bGreyedOutObject = false;

        if (pObj->objectFlags & FECK_OBJ_GREYED) {
            bGreyedOutObject = true;

            COLOUR_R(pG->objectColour) >>= 1;
            COLOUR_G(pG->objectColour) >>= 1;
            COLOUR_B(pG->objectColour) >>= 1;
        }

        gFeckLibVar.pCurrentObj = pObj;

        switch (pObj->type) {
        case FECK_OBJ_TYPE_LAYER:
            FeckLibRenderLayer((sFeckObjectLayer *) pObj);
            break;
        case FECK_OBJ_TYPE_SPRITE:
            FeckLibRenderSprite((sFeckObjectSprite *) pObj);
            break;
        case FECK_OBJ_TYPE_ANIM:
            FeckLibRenderAnim((sFeckObjectAnim *) pObj);
            break;
        case FECK_OBJ_TYPE_MODEL:
            FeckLibRenderModel((sFeckObjectModel *) pObj);
            break;
        case FECK_OBJ_TYPE_TEXT:
            FeckLibRenderText((sFeckObjectText *) pObj);
            break;
        }

        FeckLibProcessObjectScripts(pObj, FECKLIB_EVENT_PER_FRAME_POST_DISPLAY);

        if (bGreyedOutObject) {
            COLOUR_R(pG->objectColour) <<= 1;
            COLOUR_G(pG->objectColour) <<= 1;
            COLOUR_B(pG->objectColour) <<= 1;
        }

        pObj = pObj->pNext;
    }
}

/*
================
FeckLibRenderSetGlobalMenuColour

Sets the colour of the menus to white
================
*/
void FeckLibRenderSetGlobalMenuColour(void)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;

    pG->menuColour = 0xFFFFFFFF;
}

/*
================
FeckLibRender

Draws the menu
================
*/
void FeckLibRender(void)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    sFeckMenu *pMenu;
    sFeckObject *pObj;
    bool bDakarFade;

    bDakarFade = false;

    pMenu = FeckLibCurrentMenu();
    if (!pMenu) {
        return;
    }

    FeckLibRenderSetGlobalMenuColour();

    pG->renderWidth = 640.0f;
    pG->renderHeight = XGetInteger(X_INTEGER_HEIGHT);

    XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);

    XDepthMask(false);
    XDisable(X_DEPTH_TEST);
    XDisable(X_FOG);
    XDisable(X_LIGHTING);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);

    pObj = pMenu->pLayerLst;
    while (pObj) {
        pG->objectColour = pG->menuColour;

        // what stands behind the logos or the lines fades with the menu
        if (bDakarFade) {
            f32 alpha;

            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH) * gMainScaleX, XGetInteger(X_INTEGER_HEIGHT) * gMainScaleY);

            XSpriteTransform(gMainOffsetX, gMainOffsetY, gMainScaleX, gMainScaleY);
            XDisable(X_SPRITE_TRANSFORM);

            alpha = MIN(gFeckLibVar.menuFrac, 1.0f) * 255.0f;
            pG->objectColour = ((int) alpha << 24) + 0xFFFFFF;
        } else {
            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH) * gMainScaleX, XGetInteger(X_INTEGER_HEIGHT) * gMainScaleY);

            XSpriteTransform(0.0f, gMainOffsetY, 1.0f, 1.0f);
            XDisable(X_SPRITE_TRANSFORM);
        }

        if (!strncmp(pObj->name, "logos", 5) || !strncmp(pObj->name, "back lines", 10)) {
            bDakarFade = true;
        }

        FeckLibRenderLayer((sFeckObjectLayer *) pObj);

        pObj = pObj->pNext;
    }
}

/*
================
FeckLibRenderPropagate

Finds for each object of the menu the one with the same tag in the menu before, from which it changes to its own state
================
*/
void FeckLibRenderPropagate(void)
{
    sFeckMenu *pCurr = FeckLibCurrentMenu();

    if (pCurr) {
        sFeckMenu *pPrev = FeckLibPrevMenu();

        if (pPrev) {
            sFeckObjectLayer *pL = (sFeckObjectLayer *) pCurr->pLayerLst;

            while (pL) {
                sFeckObject *pObj;

                pL->objHead.pFadeObject = FeckLibGetObjectMenuTag(pPrev, pL->objHead.tag);

                pObj = pL->pObjectLst;
                while (pObj) {
                    pObj->pFadeObject = FeckLibGetObjectMenuTag(pPrev, pObj->tag);

                    pObj = pObj->pNext;
                }

                pL = (sFeckObjectLayer *) pL->objHead.pNext;
            }
        }
    }
}
