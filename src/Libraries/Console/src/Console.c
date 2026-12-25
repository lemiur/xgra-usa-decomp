// Console.c -- the text console: prints with the debug font and draws rectangles in units of its characters

#include "common.h"
#include "maths/inc/vecmat.h"

sFont *gpConsoleFont = NULL;
sConsole *gpDefaultConsole = NULL;

/*
================
ConsoleInit

Makes a console. The first one is the default, and so is the first font
================
*/
sConsole *ConsoleInit(sFont *pFont)
{
    sConsole *pConsole = NULL;

    MemBlockAllocLo((memHandle *) &pConsole, sizeof(*pConsole));

    pConsole->pText = NULL;
    MemBlockAllocLo((memHandle *) &pConsole->pText, CONSOLE_CHAR_BLOCK_SIZE);

    pConsole->charAllocated = CONSOLE_CHAR_BLOCK_SIZE;
    *pConsole->pText = '\0';
    pConsole->charUsed = 1;

    pConsole->boxLeft = 32;
    pConsole->boxTop = 32;
    pConsole->boxRight = 576;
    pConsole->boxBottom = 416;

    pConsole->colour = 0xFFFFFFFF;
    pConsole->bBackground = false;
    pConsole->backgroundColour = 0x40404040;

    pConsole->pFont = pFont;
    pConsole->horizJustify = FONT_JUSTIFY_LEFT;

    pConsole->magic = CONSOLE_MAGIC;

    if (!gpDefaultConsole) {
        gpDefaultConsole = pConsole;
    }

    if (pFont) {
        if (!gpConsoleFont) {
            gpConsoleFont = pFont;
        }
    } else {
        pConsole->pFont = gpConsoleFont;
    }

    return pConsole;
}

/*
================
ConsoleTerm

Frees a console. NULL is the default, as in all of these
================
*/
void ConsoleTerm(sConsole *pConsole)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->magic = 0;
    MemBlockFree((memHandle *) &pConsole->pText);
    MemBlockFree((memHandle *) &pConsole);
}

/*
================
ConSetFont

Sets the font for ConPrint
================
*/
void ConSetFont(sFont *pFont)
{
    gpConsoleFont = pFont;
}

/*
================
ConPrint

Prints a text at a column and a line
================
*/
void ConPrint(s32 x, s32 y, bool bPropSpacing, char *pString)
{
    f32 xSize;
    f32 ySize;

    if (*pString == '\0') {
        return;
    }
    xSize = (gpConsoleFont->maxWidth + gFontVar.horizSpacing) * gFontVar.zoom * gFontVar.widthScale;
    ySize = gpConsoleFont->height * gFontVar.zoom;

    FontSetScissor(false);
    FontSetFont(gpConsoleFont);
    FontSetJustify(FONT_JUSTIFY_NONE, FONT_V_TOP);

    FontSetNonProportional(bPropSpacing == false);
    FontPrint(x * xSize, y * ySize, true, pString);
}

/*
================
ConPrintf

The same with a format
================
*/
void ConPrintf(s32 x, s32 y, bool bPropSpacing, char *pString, ...)
{
    sFontClass *pFontVar = &gFontVar;
    va_list arguments;
    f32 xSize;
    f32 ySize;

    xSize = (gpConsoleFont->maxWidth + gFontVar.horizSpacing) * gFontVar.zoom * gFontVar.widthScale;
    ySize = gpConsoleFont->height * gFontVar.zoom;

    FontSetScissor(false);
    FontSetFont(gpConsoleFont);
    FontSetJustify(FONT_JUSTIFY_NONE, FONT_V_TOP);

    FontSetNonProportional(bPropSpacing == false);

    va_start(arguments, pString);
    vsprintf(pFontVar->stringBuffer, pString, arguments);

    if (*pFontVar->stringBuffer == '\0') {
        return;
    }
    FontPrint(x * xSize, y * ySize, true, pFontVar->stringBuffer);
}

/*
================
ConDrawRectEx

Draws a rectangle, by columns and lines. enlarge makes it that many pixels wider on each side.
BUG: its height gets smaller by as much, not larger
================
*/
void ConDrawRectEx(s32 x, s32 y, s32 width, s32 height, u32 colour, int enlarge)
{
    sXSprite spr;
    float x1;
    float y1;
    float x2;
    float y2;
    float w;
    float h;
    u8 r;
    u8 g;
    u8 b;
    u8 a;

    a = colour >> 24;
    r = colour >> 16;
    g = colour >> 8;
    b = colour;

    w = (gpConsoleFont->maxWidth + gFontVar.horizSpacing) * gFontVar.zoom * gFontVar.widthScale;
    h = gpConsoleFont->height * gFontVar.zoom;
    x1 = x * w;
    y1 = y * h;
    x2 = (x + width) * w;
    y2 = (y + height) * h;

    x1 -= enlarge;
    x2 += enlarge;
    y1 += enlarge;
    y2 -= enlarge;

    memset(&spr, 0, sizeof(spr));
    spr.r = r;
    spr.g = g;
    spr.b = b;
    spr.a = a;
    spr.pos[0].x = x1;
    spr.pos[0].y = y1;
    spr.pos[0].z = 1.0f;
    spr.pos[1].x = x2;
    spr.pos[1].y = y1;
    spr.pos[1].z = 1.0f;
    spr.pos[2].x = x2;
    spr.pos[2].y = y2;
    spr.pos[2].z = 1.0f;
    spr.pos[3].x = x1;
    spr.pos[3].y = y2;
    spr.pos[3].z = 1.0f;

    XDisable(X_DEPTH_TEST);
    XDisable(X_BLEND);
    XSetTexture(0, NULL);
    XSprite(&spr);
}

/*
================
ConDrawRect

Draws a rectangle, by columns and lines
================
*/
void ConDrawRect(s32 x, s32 y, s32 width, s32 height, u32 colour)
{
    ConDrawRectEx(x, y, width, height, colour, 0);
}

/*
================
ConsoleCLS

Empties a console
================
*/
void ConsoleCLS(sConsole *pConsole)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    *pConsole->pText = '\0';    // BUG: charUsed should become 0 as well
}

/*
================
ConsoleSetJustify

Sets where a line begins
================
*/
void ConsoleSetJustify(sConsole *pConsole, eFontHJustify justify)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->horizJustify = justify;
}

/*
================
ConsoleSetColour

Sets the colour of the text
================
*/
void ConsoleSetColour(sConsole *pConsole, u32 colour)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->colour = colour;
}

/*
================
ConsoleSetBackgroundColour

Sets the colour behind the text
================
*/
void ConsoleSetBackgroundColour(sConsole *pConsole, u32 colour)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->backgroundColour = colour;
}

/*
================
ConsoleSetBackground

Sets whether there is one
================
*/
void ConsoleSetBackground(sConsole *pConsole, bool bEnabled)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->bBackground = bEnabled;
}

/*
================
ConsoleSetPos

Sets the box for the text
================
*/
void ConsoleSetPos(sConsole *pConsole, s32 left, s32 top, s32 right, s32 bottom)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    pConsole->boxLeft = left;
    pConsole->boxTop = top;
    pConsole->boxRight = right;
    pConsole->boxBottom = bottom;
}

/*
================
ConsoleRender

Draws a console
================
*/
void ConsoleRender(sConsole *pConsole)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    FontSetFont(pConsole->pFont);
    FontSetColour(pConsole->colour);
    FontSetJustify(pConsole->horizJustify, FONT_V_BOTTOM);

    FontSetBox(pConsole->boxLeft, pConsole->boxTop, pConsole->boxRight, pConsole->boxBottom);

    if (pConsole->bBackground) {
        sXSprite spr;

        spr.pos[0].x = pConsole->boxLeft;
        spr.pos[0].y = pConsole->boxTop;
        spr.pos[1].x = pConsole->boxRight;
        spr.pos[1].y = pConsole->boxTop;
        spr.pos[2].x = pConsole->boxRight;
        spr.pos[2].y = pConsole->boxBottom;
        spr.pos[3].x = pConsole->boxLeft;
        spr.pos[3].y = pConsole->boxBottom;

        spr.pos[0].z = spr.pos[1].z = spr.pos[2].z = spr.pos[3].z = 0.01f;

        memset(spr.texture, 0, sizeof(spr.texture));

        spr.r = (pConsole->backgroundColour & 0xFF0000) >> 16;
        spr.g = (pConsole->backgroundColour & 0xFF00) >> 8;
        spr.b = pConsole->backgroundColour & 0xBB;    // BUG: should be 0xFF
        spr.a = (pConsole->backgroundColour & 0xFF000000) >> 24;
        XSetTexture(0, NULL);

        XSprite(&spr);
    }

    FontPrint(pConsole->boxLeft, pConsole->boxTop, true, pConsole->pText);
}

/*
================
ConsolePrint

Adds a text. The first third is dropped if there is no room for it
================
*/
void ConsolePrint(sConsole *pConsole, char *pString)
{
    u32 newBytes;

    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }

    newBytes = strlen(pString);

    if (pConsole->charUsed + newBytes >= pConsole->charAllocated) {
        strcpy(pConsole->pText, &pConsole->pText[pConsole->charUsed / 3]);
        pConsole->charUsed -= pConsole->charUsed / 3;
    }

    strcat(pConsole->pText, pString);
    pConsole->charUsed += newBytes;
}

/*
================
ConsolePrintf

Does nothing
================
*/
void ConsolePrintf(sConsole *pConsole, char *pString, ...)
{
    if (!pConsole) {
        pConsole = gpDefaultConsole;
    }
}
