// Font.c -- fonts: loads them and draws text, with scaling, justification, wrapping and scrolling

#include "common.h"
#include "maths/inc/vecmat.h"

sFontClass gFontVar;

/*
================
FontInit

Prepares the fonts
================
*/
void FontInit(void)
{
    sFontClass *pFontVar = &gFontVar;

    memset(pFontVar, 0, sizeof(*pFontVar));

    pFontVar->bInitialised = true;
    pFontVar->bASCII = true;
    pFontVar->zoom = 1.0f;
    pFontVar->widthScale = 1.0f;
    pFontVar->scrollSpeedoX = pFontVar->scrollSpeedoY = 1.0f;

    pFontVar->ZoomSmallMod = 1.0f;
    pFontVar->ZoomLargeMod = 1.0f;

    FontSetDefaults();
}

/*
================
FontTerm

Frees the fonts
================
*/
void FontTerm(void)
{
    sFontClass *pFontVar = &gFontVar;

    FontFreeResidentFonts();

    pFontVar->bInitialised = false;
}

s32 gFontLoaded = 0;                                    // where the resident fonts came from: 1 a file, 2 the program itself

/*
================
FontLoadResidentFonts

Loads the fonts that are always there from a file
================
*/
void FontLoadResidentFonts(char *pFTGResName)
{
    sFontClass *pFontVar = &gFontVar;

    ResLoad(pFTGResName, (void **) &pFontVar->pResidentFonts, 0xFFFFFFFF);
    gFontLoaded = 1;
}

/*
================
FontLoadResidentFontsFromC

Takes the fonts that are always there from the program itself
================
*/
void FontLoadResidentFontsFromC(char *pData)
{
    sFontClass *pFontVar = &gFontVar;

    if (gFontLoaded != 2) {
        ResInstallBlockStatic(pData, (void **) &pFontVar->pResidentFonts);
    }
    gFontLoaded = 2;
}

/*
================
FontSetResidentFont

Chooses one of them
================
*/
void FontSetResidentFont(u32 fontIdx)
{
    sFontClass *pFontVar = &gFontVar;

    FontSetGroupFont(pFontVar->pResidentFonts, fontIdx);
}

/*
================
FontFreeResidentFonts

Frees them
================
*/
void FontFreeResidentFonts(void)
{
    sFontClass *pFontVar = &gFontVar;

    // only fonts that came from a file are freed, not those that are part of the program
    if (pFontVar->pResidentFonts && gFontLoaded == 1) {
        ResFree((void **) &pFontVar->pResidentFonts);
    }
}

/*
================
FontSetDefaults

Sets everything back: white, in the middle of the screen, at the normal size
================
*/
void FontSetDefaults(void)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->colour = 0xFFFFFFFF;
    pFontVar->horizJustify = FONT_JUSTIFY_CENTRE;
    pFontVar->vertJustify = FONT_V_CENTRE;

    pFontVar->bScissor = false;

    pFontVar->x = 0.0f;
    pFontVar->y = 0.0f;
    pFontVar->z = 0.01f;

    pFontVar->boxLeft = pFontVar->boxTop = 0;
    pFontVar->boxRight = 640;
    pFontVar->boxBottom = XGetInteger(X_INTEGER_HEIGHT);

    pFontVar->horizSpacing = 2;
    pFontVar->vertSpacing = 1;

    pFontVar->bNonProportional = false;

    pFontVar->zoom = 1.0f;
    pFontVar->widthScale = 1.0f;

    pFontVar->offset.x = pFontVar->offset.y = 0.0f;
}

/*
================
FontSetScrollSpeedModifier

Sets how fast text scrolls
================
*/
void FontSetScrollSpeedModifier(f32 scrollSpeedoX, f32 scrollSpeedoY)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->scrollSpeedoX = scrollSpeedoX;
    pFontVar->scrollSpeedoY = scrollSpeedoY;
}

/*
================
FontSetGroupFont

Chooses a font of a group
================
*/
void FontSetGroupFont(sFontGroup *pFontGroup, u32 fontIdx)
{
    if (pFontGroup) {
        if (fontIdx < pFontGroup->numFonts) {
            FontSetFont(pFontGroup->ppFontList[fontIdx]);
        }
    }
}

/*
================
FontGetMissingCharAlt

The character that stands for one that the font doesn't have. Every 32nd time it prints a warning
================
*/
sFontCh FontGetMissingCharAlt(char missingChar)
{
    sFontClass *pFontVar = &gFontVar;
    static u8 reduceWarnings = 100;

    if (reduceWarnings++ >= 31) {
        DebugPrintf(0xDFFFFFFF, "Warning Font %s has a missing character '%c' (%u)\n", pFontVar->pFont->name, missingChar,
                missingChar);

        reduceWarnings = 0;
    }

    return pFontVar->pFont->numChars - 1;
}

/*
================
FontPrint

Prints a text. Returns its height. Without bRender it only measures
================
*/
f32 FontPrint(f32 x, f32 y, bool bRender, char *pString)
{
    if (pString) {
        if (*pString) {
            gFontVar.yExtent = FontPrintAsc(x, y, bRender, pString);

            return gFontVar.yExtent;
        }
    }

    return 0.0f;
}

/*
================
FontPrintf

Prints a text with arguments
================
*/
f32 FontPrintf(f32 x, f32 y, bool bRender, char *pString, ...)
{
    sFontClass *pFontVar = &gFontVar;
    va_list arguments;

    if (pString) {
        if (*pString) {
            va_start(arguments, pString);
            vsprintf(pFontVar->stringBuffer, pString, arguments);
            va_end(arguments);

            return FontPrintAsc(x, y, bRender, pFontVar->stringBuffer);
        }
    }

    return 0.0f;
}

/*
================
FontPrintAsc

Prints a text: turns it into numbers of characters first. 0x4000 is the end, 0x4013 a new line, and numChars a space
================
*/
f32 FontPrintAsc(f32 x, f32 y, bool bRender, char *pString)
{
    sFontClass *pFontVar = &gFontVar;
    sFontCh *pNewString = NULL;
    s32 len;
    s32 i;
    s32 chIdx;
    unsigned char *pUString;

    pUString = pString;

    if (!pFontVar->pFont) {
        return 0.0f;
    }

    len = strlen(pUString);

    MemBlockAllocLo((memHandle *) &pNewString, (len + 1) * sizeof(sFontCh));

    for (i = 0; i <= len; i++) {
        switch (pUString[i]) {
        case '\0':
            pNewString[i] = 0x4000;
            break;
        case '\r':
            pNewString[i] = 0x4013;
            break;
        case '\n':
            pNewString[i] = 0x4013;
            break;
        case '\t':
            pNewString[i] = pFontVar->pFont->numChars;
            break;
        case ' ':
            pNewString[i] = pFontVar->pFont->numChars;
            break;
        default:
            chIdx = pUString[i];
            chIdx = pFontVar->pFont->pASCIITable[chIdx];
            if (chIdx == 255) {
                chIdx = FontGetMissingCharAlt(pUString[i]);
            }

            pNewString[i] = chIdx;
            break;
        }
    }

    gFontVar.yExtent = FontPrintIdx(x, y, bRender, pNewString);

    MemBlockFree((memHandle *) &pNewString);

    return gFontVar.yExtent;
}

/*
================
FontPrintIdx

Prints a text that is given as numbers of characters
================
*/
f32 FontPrintIdx(f32 x, f32 y, bool bRender, sFontCh *pString)
{
    sFontClass *pFontVar = &gFontVar;
    sFontCh *pStrPos;
    sXSprite *pSpr;
    s32 line;
    s32 charsDone;
    f32 yExtent;
    f32 halfSize;

    pSpr = &pFontVar->spr;

    halfSize = pFontVar->pFont->flags & 1 ? 0.5f : 1.0f;

    pFontVar->x = x;
    pFontVar->y = y;

    pFontVar->maxWidth = 0.0f;

    pSpr->r = (pFontVar->colour & 0xFF0000) >> 16;
    pSpr->g = (pFontVar->colour & 0xFF00) >> 8;
    pSpr->b = pFontVar->colour & 0xFF;
    pSpr->a = (pFontVar->colour & 0xFF000000) >> 24;

    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);

    XSetTexture(0, pFontVar->pFont->pTexture);

    if (pFontVar->bScissor) {
        XScissor(pFontVar->boxLeft, pFontVar->boxTop, pFontVar->boxRight - pFontVar->boxLeft,
                pFontVar->boxBottom - pFontVar->boxTop);
    }

    if (bRender && pFontVar->vertJustify) {
        line = 0;
        pStrPos = pString;

        while ((charsDone = FontRenderLine(NULL, false, pStrPos, line)) != 0) {
            pStrPos = &pStrPos[charsDone];
            line++;
        }

        yExtent = (line + 1) * (pFontVar->pFont->height * halfSize + pFontVar->vertSpacing) * pFontVar->zoom;

        switch (pFontVar->vertJustify) {
        case FONT_V_CENTRE:
            pFontVar->y = (int) (((float) pFontVar->boxTop + pFontVar->boxBottom) * 0.5f - yExtent * 0.5f);
            pFontVar->y += y - pFontVar->boxTop;
            break;
        case FONT_V_BOTTOM:
            pFontVar->y = pFontVar->boxBottom - yExtent;
            pFontVar->y += y - pFontVar->boxTop;
            break;
        }
    }

    pFontVar->y += pFontVar->offset.y;

    line = 0;
    pStrPos = pString;
    while ((charsDone = FontRenderLine(NULL, bRender, pStrPos, line)) != 0) {
        pStrPos = &pStrPos[charsDone];
        line++;
    }

    yExtent = (line + 1) * (pFontVar->pFont->height * halfSize + pFontVar->vertSpacing) * pFontVar->zoom;

    return yExtent;
}

/*
================
FontPrintCharIdx

Does nothing
================
*/
void FontPrintCharIdx(f32 x, f32 y, f32 scale, sFontCh ch)
{
}

/*
================
FontPrintfIdx

Does nothing
================
*/
void FontPrintfIdx(f32 x, f32 y, sFontCh *pString, ...)
{
}

/*
================
FontSetFont

Sets the font
================
*/
void FontSetFont(sFont *pFont)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->pFont = pFont;
}

/*
================
FontSetZoom

Sets the size. 1 is normal
================
*/
void FontSetZoom(f32 zoom)
{
    sFontClass *pFontVar = &gFontVar;

    if (zoom < 1.0f) {
        pFontVar->zoom = zoom * pFontVar->ZoomSmallMod;
    } else if (zoom > 1.0f) {
        pFontVar->zoom = zoom * pFontVar->ZoomLargeMod;
    } else {
        pFontVar->zoom = zoom;
    }
}

/*
================
FontSetWidthScale

Sets how wide the characters are for their height
================
*/
void FontSetWidthScale(f32 widthScale)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->widthScale = widthScale;
}

/*
================
FontSetKerning

Sets whether pairs of characters move closer together. Nothing here goes by it
================
*/
void FontSetKerning(bool bKerning)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->bKerning = bKerning;
}

/*
================
FontSetColour

Sets the colour
================
*/
void FontSetColour(u32 colour)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->colour = colour;
}

/*
================
FontSetScissor

Sets whether text is cut off at the box
================
*/
void FontSetScissor(bool bScissor)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->bScissor = bScissor;
}

/*
================
FontSetBox

Sets the box that the text is placed in
================
*/
void FontSetBox(s32 left, s32 top, s32 right, s32 bottom)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->boxLeft = left;
    pFontVar->boxTop = top;
    pFontVar->boxRight = right;
    pFontVar->boxBottom = bottom;
}

/*
================
FontSetHorizSpacing

Sets the space between characters. Returns the old one
================
*/
s32 FontSetHorizSpacing(s32 horizCharSpacing)
{
    sFontClass *pFontVar = &gFontVar;
    s32 old;

    old = pFontVar->horizSpacing;

    pFontVar->horizSpacing = horizCharSpacing;

    return old;
}

/*
================
FontSetVertSpacing

Sets the space between lines. Returns the old one
================
*/
s32 FontSetVertSpacing(s32 vertCharSpacing)
{
    sFontClass *pFontVar = &gFontVar;
    s32 old;

    old = pFontVar->vertSpacing;

    pFontVar->vertSpacing = vertCharSpacing;

    return old;
}

/*
================
FontSetJustify

Sets where in the box the text stands
================
*/
void FontSetJustify(eFontHJustify horizJustify, eFontVJustify vertJustify)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->horizJustify = horizJustify;
    pFontVar->vertJustify = vertJustify;
}

/*
================
FontGetFontChar

A character of the font
================
*/
sFontChar *FontGetFontChar(sFontCh chIdx)
{
    sFontClass *pFontVar = &gFontVar;

    return &pFontVar->pFont->pCharacters[chIdx];
}

/*
================
FontSetNonProportional

Sets whether all characters are equally wide
================
*/
void FontSetNonProportional(bool bNonProportional)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->bNonProportional = bNonProportional;
}

/*
================
FontLineWidth

How wide a line is, and how many characters it has with the one that ends it. A line that is too long breaks at a space
================
*/
void FontLineWidth(sFontCh *pString, f32 *pWidth, s32 *pCharsToRender)
{
    sFontClass *pFontVar = &gFontVar;
    f32 lineWidth = 0.0f;
    s32 charsToLastSpace = 0;
    f32 widthToLastSpace = 0.0f;
    f32 maxWidth;
    s32 chIdx;
    f32 halfSize;

    chIdx = 0;

    halfSize = pFontVar->pFont->flags & 1 ? 0.5f : 1.0f;

    if (pFontVar->horizJustify == FONT_JUSTIFY_NONE) {
        maxWidth = 4096.0f;
    } else {
        maxWidth = pFontVar->boxRight - pFontVar->boxLeft;
    }

    while (pString[chIdx] != 0x4000 && pString[chIdx] != 0x4013) {
        sFontChar *pFontChar;
        f32 widthToAdd;

        pFontChar = FontGetFontChar(pString[chIdx]);

        widthToAdd = (pFontVar->bNonProportional ? pFontVar->pFont->maxWidth : pFontChar->width) * halfSize;
        widthToAdd += pFontVar->horizSpacing;
        widthToAdd *= pFontVar->zoom * pFontVar->widthScale;

        // a line may break at a space, but not at one in front of a digit once there is another place
        if (pString[chIdx] == pFontVar->pFont->numChars
                && (pString[chIdx + 1] < pFontVar->pFont->pASCIITable['0']
                || pString[chIdx + 1] > pFontVar->pFont->pASCIITable['9'] || charsToLastSpace == 0)) {
            widthToLastSpace = lineWidth;
            charsToLastSpace = chIdx;
            lineWidth += widthToAdd;
            chIdx++;
        } else {
            if (lineWidth + widthToAdd < maxWidth) {
                lineWidth += widthToAdd;
                chIdx++;
            } else {
                if (widthToLastSpace > 0.0f && charsToLastSpace > 0) {
                    break;
                } else {
                    lineWidth += widthToAdd;
                    chIdx++;
                }
            }
        }
    }

    if (pString[chIdx] != 0x4000 && pString[chIdx] != 0x4013) {
        lineWidth = widthToLastSpace;
        chIdx = charsToLastSpace;
    }

    if (pWidth) {
        *pWidth = lineWidth - pFontVar->horizSpacing * pFontVar->zoom * pFontVar->widthScale;
    }

    if (pCharsToRender) {
        *pCharsToRender = chIdx + 1;
    }
}

/*
================
FontCharOnScreen

Whether a character is on the screen
================
*/
bool FontCharOnScreen(sVec3 *pVerts)
{
    f32 x;
    f32 y;
    f32 left;
    f32 top;
    f32 right;
    f32 bottom;

    left = -XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
    top = -XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    right = left + XGetInteger(X_INTEGER_WIDTH) / XGetFloat(X_FLOAT_SPRITE_SCALE_X);
    bottom = top + XGetInteger(X_INTEGER_HEIGHT) / XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

    x = pVerts[0].x;
    y = pVerts[0].y;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    x = pVerts[1].x;
    y = pVerts[1].y;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    x = pVerts[2].x;
    y = pVerts[2].y;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    x = pVerts[3].x;
    y = pVerts[3].y;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    // the character's middle
    x = (pVerts[0].x + pVerts[2].x) * 0.5f;
    y = (pVerts[0].y + pVerts[2].y) * 0.5f;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    x = (pVerts[0].x + pVerts[3].x) * 0.5f;
    y = (pVerts[0].y + pVerts[3].y) * 0.5f;
    if (x >= left && x <= right && y >= top && y <= bottom) {
        return true;
    }

    // one so large that all of these points can be outside
    if (fabsf(pVerts[1].x - pVerts[0].x) > 1000.0f || fabsf(pVerts[1].y - pVerts[0].y) > 1000.0f) {
        return true;
    }

    return false;
}

/*
================
FontRenderChar

Prints a character. Returns how far to go on
================
*/
f32 FontRenderChar(sFontStrChar *pChars, bool bRender, sFontCh currentChar, f32 x, f32 y)
{
    f32 xWidZoomScale;
    f32 yHeightZoom;
    sFontClass *pFontVar = &gFontVar;
    sFontChar *pFontChar;
    sXSprite *pSpr;
    f32 charWidth;
    f32 halfSize;

    pSpr = &pFontVar->spr;

    halfSize = pFontVar->pFont->flags & 1 ? 0.5f : 1.0f;

    // a space that doesn't break the line
    if (currentChar == pFontVar->pFont->pASCIITable[0xA0]) {
        bRender = false;
        pFontChar = &pFontVar->pFont->pCharacters[pFontVar->pFont->numChars];
    } else {
        pFontChar = &pFontVar->pFont->pCharacters[currentChar];
    }

    if (bRender && pFontChar->height) {
        y += pFontChar->offsetY * halfSize * pFontVar->zoom;

        if (!pChars) {
            if (pFontVar->bNonProportional) {
                if (pFontChar->width * halfSize < pFontVar->pFont->maxWidth * halfSize) {
                    x += (pFontVar->pFont->maxWidth * halfSize - pFontChar->width * halfSize) * 0.5f;
                }
            }

            xWidZoomScale = x + pFontChar->width * halfSize * pFontVar->zoom * pFontVar->widthScale + 0.5f;
            yHeightZoom = y + pFontChar->height * halfSize * pFontVar->zoom + 0.5f;

            pSpr->pos[0].z = pFontVar->z;
            pSpr->pos[1].z = pFontVar->z;
            pSpr->pos[2].z = pFontVar->z;
            pSpr->pos[3].z = pFontVar->z;

            pSpr->pos[0].y = y - 0.5f;
            pSpr->pos[1].y = y - 0.5f;
            pSpr->pos[2].y = yHeightZoom;
            pSpr->pos[3].y = yHeightZoom;

            pSpr->pos[0].x = x - 0.5f;
            pSpr->pos[1].x = xWidZoomScale;
            pSpr->pos[2].x = xWidZoomScale;
            pSpr->pos[3].x = x - 0.5f;

            if (FontCharOnScreen(pSpr->pos)) {
                pSpr->texture[0].x = MAX(pFontChar->u * halfSize - 0.5f, 0.0f);
                pSpr->texture[0].y = pFontChar->v * halfSize + 0.5f;
                pSpr->texture[1].x = pFontChar->u * halfSize + pFontChar->width * halfSize + 0.5f;
                pSpr->texture[1].y = pFontChar->v * halfSize + 0.5f;
                pSpr->texture[2].x = pFontChar->u * halfSize + pFontChar->width * halfSize + 0.5f;
                pSpr->texture[2].y = MAX(pFontChar->v * halfSize - pFontChar->height * halfSize - 0.5f, 0.0f);
                pSpr->texture[3].x = MAX(pFontChar->u * halfSize - 0.5f, 0.0f);
                pSpr->texture[3].y = MAX(pFontChar->v * halfSize - pFontChar->height * halfSize - 0.5f, 0.0f);

                XSprite(pSpr);
            }
        }
    }

    charWidth = (pFontVar->bNonProportional ? pFontVar->pFont->maxWidth : pFontChar->width) * halfSize;
    charWidth += pFontVar->horizSpacing;
    charWidth *= pFontVar->zoom * pFontVar->widthScale;

    return charWidth;
}

/*
================
FontRenderLine

Prints a line. Returns how many characters it has, or 0 if it is the last one
================
*/
u32 FontRenderLine(sFontStrChar *pChars, bool bRender, sFontCh *pString, s32 line)
{
    sFontClass *pFontVar = &gFontVar;
    f32 x;
    f32 y;
    s32 idx;
    s32 charsToRender;
    f32 lineWidth;
    bool bFinishedString;
    f32 halfSize;

    bFinishedString = false;

    halfSize = pFontVar->pFont->flags & 1 ? 0.5f : 1.0f;

    y = line * (pFontVar->pFont->height * halfSize + pFontVar->vertSpacing) * pFontVar->zoom;

    FontLineWidth(pString, &lineWidth, &charsToRender);

    pFontVar->maxWidth = MAX(lineWidth, pFontVar->maxWidth);

    switch (pFontVar->horizJustify) {
    case FONT_JUSTIFY_NONE:
    case FONT_JUSTIFY_LEFT:
        x = pFontVar->x;
        break;
    case FONT_JUSTIFY_CENTRE:
        x = ((float) pFontVar->boxRight - pFontVar->boxLeft - lineWidth) * 0.5f;
        x += pFontVar->x;
        break;
    case FONT_JUSTIFY_RIGHT:
        x = pFontVar->boxRight - lineWidth;
        break;
    default:
        break;
    }

    y += pFontVar->y;

    x += pFontVar->offset.x;

    for (idx = 0; idx < charsToRender; idx++) {
        u16 currentChar;

        currentChar = pString[idx];
        if (currentChar == 0x4000) {
            bFinishedString = true;
            break;
        } else {
            if (currentChar == 0x4013) {
                break;
            }
        }

        x += FontRenderChar(pChars, bRender, currentChar, x, y);
    }

    if (bFinishedString) {
        return 0;
    } else {
        return charsToRender;
    }
}

/*
================
FontStrCreate

Makes a text that is kept. The game doesn't have the rest of this
================
*/
sFontStr *FontStrCreate(f32 x, f32 y, sFontCh *pString)
{
    sFontClass *pFontVar = &gFontVar;
    sFontStr *pFontStr = NULL;
    sFontStrChar *pChars;
    u32 i;

    i = 0;

    MemBlockAllocLo((memHandle *) &pFontStr, sizeof(*pFontStr));
    // BUG: the memory isn't cleared, so numChars is whatever stood there
    MemBlockAllocLo((memHandle *) &pChars, pFontStr->numChars * sizeof(*pChars));

    pFontStr->x = x;
    pFontStr->y = y;
    pFontStr->colour = pFontVar->colour;
    pFontStr->numChars = 0;

    pFontStr->pTexture = pFontVar->pFont->pTexture;
    pFontStr->pFontStrChars = pChars;
    pFontStr->yOffset = 0.0f;

    while (i < pFontStr->numChars) {
        pChars->colour = 0xFFFFFFFF;

        i++;
        pChars++;
    }

    return pFontStr;
}

/*
================
FontStrCreatef

Does nothing
================
*/
sFontStr *FontStrCreatef(f32 x, f32 y, sFontCh *pString, ...)
{
    return NULL;
}

/*
================
FontStrDelete

Does nothing
================
*/
void FontStrDelete(sFontStr **ppFontStr)
{
}

/*
================
FontStrUpdateCol

Does nothing
================
*/
void FontStrUpdateCol(sFontStr *pFontStr, u32 colour)
{
}

/*
================
FontStrUpdateColour

Does nothing
================
*/
void FontStrUpdateColour(sFontStr *pFontStr, u8 r, u8 g, u8 b, u8 a)
{
}

/*
================
FontStrUpdatePos

Does nothing
================
*/
void FontStrUpdatePos(sFontStr *pFontStr, f32 x, f32 y)
{
}

/*
================
FontStrRender

Does nothing
================
*/
void FontStrRender(sFontStr *pFontStr)
{
}

/*
================
FontGetTexWidth

How wide the texture of the font is. flags 1 means that it was made at twice the size
================
*/
u16 FontGetTexWidth(void)
{
    sFontClass *pFontVar = &gFontVar;

    if (pFontVar->pFont) {
        if (pFontVar->pFont->flags & 1) {
            return pFontVar->pFont->texWidth >> 1;
        } else {
            return pFontVar->pFont->texWidth;
        }
    } else {
        return 1;
    }
}

/*
================
FontGetTexHeight

How high it is
================
*/
u16 FontGetTexHeight(void)
{
    sFontClass *pFontVar = &gFontVar;

    if (pFontVar->pFont) {
        if (pFontVar->pFont->flags & 1) {
            return pFontVar->pFont->texHeight >> 1;
        } else {
            return pFontVar->pFont->texHeight;
        }
    } else {
        return 1;
    }
}

/*
================
FontSetOffset

Moves the text by this much. For scrolling
================
*/
void FontSetOffset(f32 x, f32 y)
{
    sFontClass *pFontVar = &gFontVar;

    pFontVar->offset.x = x;
    pFontVar->offset.y = y;
}

/*
================
FontUpdateScrollIdx

Scrolls a text on by a frame. When it has left the box it comes back from the other side. Returns whether that has happened
================
*/
bool FontUpdateScrollIdx(f32 xSpeed, f32 ySpeed, f32 *pXOffset, f32 *pYOffset, sFontCh *pString)
{
    sFontClass *pFontVar = &gFontVar;
    f32 extent;
    bool bScrollComplete;

    bScrollComplete = false;

    if (ySpeed != 0.0f) {
        ySpeed *= pFontVar->scrollSpeedoY;

        extent = FontPrintIdx(0.0f, 0.0f, false, pString);

        *pYOffset += ySpeed;

        if (ySpeed > 0.0f) {
            if (*pYOffset > pFontVar->boxBottom - pFontVar->boxTop) {
                *pYOffset = -extent;
                bScrollComplete = true;
            }
        } else {
            if (*pYOffset < -extent) {
                *pYOffset = pFontVar->boxBottom - pFontVar->boxTop;
                bScrollComplete = true;
            }
        }
    }

    if (xSpeed != 0.0f) {
        xSpeed *= pFontVar->scrollSpeedoX;

        FontLineWidth(pString, &extent, NULL);

        *pXOffset += xSpeed;

        if (xSpeed > 0.0f) {
            if (*pXOffset > pFontVar->boxRight - pFontVar->boxLeft) {
                *pXOffset = -extent;
                bScrollComplete = true;
            }
        } else {
            if (*pXOffset < -(extent + 4.0f)) {
                *pXOffset = pFontVar->boxRight - pFontVar->boxLeft;
                bScrollComplete = true;
            }
        }
    }

    return bScrollComplete;
}

/*
================
FontUpdateScrollAsc

The same for a text in normal characters
================
*/
bool FontUpdateScrollAsc(f32 xSpeed, f32 ySpeed, f32 *pXOffset, f32 *pYOffset, char *pString)
{
    sFontClass *pFontVar = &gFontVar;
    sFontCh *pNewString = NULL;
    s32 len;
    s32 i;
    s32 chIdx;
    unsigned char *pUString;
    bool bScrollComplete;

    pUString = pString;

    if (!pFontVar->pFont) {
        return false;
    }

    len = strlen(pUString);

    MemBlockAllocLo((memHandle *) &pNewString, (len + 1) * sizeof(sFontCh));

    for (i = 0; i <= len; i++) {
        switch (pUString[i]) {
        case '\0':
            pNewString[i] = 0x4000;
            break;
        case '\r':
            pNewString[i] = 0x4013;
            break;
        case '\n':
            pNewString[i] = 0x4013;
            break;
        case '\t':
            pNewString[i] = pFontVar->pFont->numChars;
            break;
        case ' ':
            pNewString[i] = pFontVar->pFont->numChars;
            break;
        default:
            chIdx = pUString[i];
            chIdx = pFontVar->pFont->pASCIITable[chIdx];
            if (chIdx == 255) {
                chIdx = FontGetMissingCharAlt(pUString[i]);
            }

            pNewString[i] = chIdx;
            break;
        }
    }

    bScrollComplete = FontUpdateScrollIdx(xSpeed, ySpeed, pXOffset, pYOffset, pNewString);

    MemBlockFree((memHandle *) &pNewString);

    return bScrollComplete;
}
