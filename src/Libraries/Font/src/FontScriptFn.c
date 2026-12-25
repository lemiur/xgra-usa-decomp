// FontScriptFn.c -- the scripts' functions for text

#include "common.h"
#include "maths/inc/vecmat.h"

/*
================
FontRegisterScripts

Tells the script system about the functions of this file
================
*/
void FontRegisterScripts(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTPRINTSTRING, ScriptFnFontPrintString);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTPRINTTRANSLATION, ScriptFnFontPrintTranslation);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETDEFAULTS, ScriptFnFontSetDefaults);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETGROUPFONT, ScriptFnFontSetGroupFont);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETRESIDENTFONT, ScriptFnFontSetResidentFont);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTCOLOUR, ScriptFnFontColour);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETWIDTHSCALE, ScriptFnFontSetWidthScale);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTKERNING, ScriptFnFontKerning);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTNONPROPORTIONAL, ScriptFnFontNonProportional);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSCISSOR, ScriptFnFontScissor);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETBOX, ScriptFnFontSetBox);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTJUSTIFY, ScriptFnFontJustify);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTSETZOOM, ScriptFnFontSetZoom);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTHORIZSPACING, ScriptFnFontHorizSpacing);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTVERTSPACING, ScriptFnFontVertSpacing);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTPRINTFLOAT, ScriptFnFontPrintFloat);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FONTPRINTNUMBER, ScriptFnFontPrintNumber);
}

/*
================
ScriptFnFontInit

Script function
================
*/
void ScriptFnFontInit(sScriptParameters *pParams)
{
    // BUG: this ends the fonts; FontInit was probably meant
    FontTerm();
}

/*
================
ScriptFnFontTerm

Script function: FontTerm
================
*/
void ScriptFnFontTerm(sScriptParameters *pParams)
{
    FontTerm();
}

/*
================
ScriptFnFontPrintFloat

Script function: prints a float. At 0, 0 it goes to the corner of the box, as in the next three
================
*/
void ScriptFnFontPrintFloat(sScriptParameters *pParams)
{
    f32 x = pParams->uParameters.scFloat[0];
    f32 y = pParams->uParameters.scFloat[1];
    f32 value = pParams->uParameters.scFloat[2];
    char buf[32];

    sprintf(buf, "%0.2f", value);
    if (x + y == 0.0f) {
        FontPrint(gFontVar.boxLeft, gFontVar.boxTop, true, buf);
    } else {
        FontPrint(x, y, true, buf);
    }
}

/*
================
ScriptFnFontPrintNumber

Script function: prints a whole number
================
*/
void ScriptFnFontPrintNumber(sScriptParameters *pParams)
{
    f32 x = pParams->uParameters.scFloat[0];
    f32 y = pParams->uParameters.scFloat[1];
    s32 value = pParams->uParameters.scInt[2];
    char buf[32];

    sprintf(buf, "%d", value);
    if (x + y == 0.0f) {
        FontPrint(gFontVar.boxLeft, gFontVar.boxTop, true, buf);
    } else {
        FontPrint(x, y, true, buf);
    }
}

/*
================
ScriptFnFontPrintString

Script function: prints a text. Returns its height
================
*/
u32 ScriptFnFontPrintString(sScriptParameters *pParams)
{
    f32 x = pParams->uParameters.scFloat[0];
    f32 y = pParams->uParameters.scFloat[1];
    char *pText = (char *) pParams->uParameters.scInt[2];
    f32 textWidth;

    if (!pText) {
        return 0;
    }

    if (*pText == '\0') {
        return 0;
    }

    if (x + y == 0.0f) {
        textWidth = FontPrint(gFontVar.boxLeft, gFontVar.boxTop, true, pText);
    } else {
        textWidth = FontPrint(x, y, true, pText);
    }

    return *(u32 *) &textWidth;
}

/*
================
ScriptFnFontPrintTranslation

Script function: prints a text by its number. Returns its height
================
*/
u32 ScriptFnFontPrintTranslation(sScriptParameters *pParams)
{
    f32 x = pParams->uParameters.scFloat[0];
    f32 y = pParams->uParameters.scFloat[1];
    s32 transCode = pParams->uParameters.scInt[2];
    f32 textWidth;
    char *pString;
    char pError[128];

    pString = StringTableGetString(transCode);

    if (pString && *pString) {
        if (x + y == 0.0f) {
            textWidth = FontPrint(gFontVar.boxLeft, gFontVar.boxTop, true, pString);
        } else {
            textWidth = FontPrint(x, y, true, pString);
        }
    } else {
        sprintf(pError, "Error: Text %d not found", transCode);
        if (x + y == 0.0f) {
            textWidth = FontPrint(gFontVar.boxLeft, gFontVar.boxTop, true, pError);
        } else {
            textWidth = FontPrint(x, y, true, pError);
        }
    }

    return *(u32 *) &textWidth;
}

/*
================
ScriptFnFontSetDefaults

Script function: FontSetDefaults
================
*/
void ScriptFnFontSetDefaults(sScriptParameters *pParams)
{
    FontSetDefaults();
}

/*
================
ScriptFnFontSetFont

Script function: FontSetFont
================
*/
void ScriptFnFontSetFont(sScriptParameters *pParams)
{
    sFont *pFont = (sFont *) pParams->uParameters.scInt[0];

    FontSetFont(pFont);
}

/*
================
ScriptFnFontSetGroupFont

Script function: FontSetGroupFont
================
*/
void ScriptFnFontSetGroupFont(sScriptParameters *pParams)
{
    sFontGroup *pFontGroup = (sFontGroup *) pParams->uParameters.scInt[0];
    u32 fontIdx = pParams->uParameters.scInt[1];

    FontSetGroupFont(pFontGroup, fontIdx);
}

/*
================
ScriptFnFontSetResidentFont

Script function: FontSetResidentFont
================
*/
void ScriptFnFontSetResidentFont(sScriptParameters *pParams)
{
    u32 fontIdx = pParams->uParameters.scInt[0];

    FontSetResidentFont(fontIdx);
}

/*
================
ScriptFnFontColour

Script function: FontSetColour
================
*/
void ScriptFnFontColour(sScriptParameters *pParams)
{
    u32 colour = pParams->uParameters.scInt[0];

    FontSetColour(colour);
}

/*
================
ScriptFnFontSetWidthScale

Script function: FontSetWidthScale
================
*/
void ScriptFnFontSetWidthScale(sScriptParameters *pParams)
{
    f32 widthScale = pParams->uParameters.scFloat[0];

    FontSetWidthScale(widthScale);
}

/*
================
ScriptFnFontKerning

Script function: FontSetKerning
================
*/
void ScriptFnFontKerning(sScriptParameters *pParams)
{
    bool bKerning = pParams->uParameters.scInt[0];

    FontSetKerning(bKerning);
}

/*
================
ScriptFnFontNonProportional

Script function: FontSetNonProportional
================
*/
void ScriptFnFontNonProportional(sScriptParameters *pParams)
{
    bool bNonProportional = pParams->uParameters.scInt[0];

    FontSetNonProportional(bNonProportional);
}

/*
================
ScriptFnFontScissor

Script function: FontSetScissor
================
*/
void ScriptFnFontScissor(sScriptParameters *pParams)
{
    bool bScissor = pParams->uParameters.scInt[0];

    FontSetScissor(bScissor);
}

/*
================
ScriptFnFontSetBox

Script function: FontSetBox
================
*/
void ScriptFnFontSetBox(sScriptParameters *pParams)
{
    s32 left = pParams->uParameters.scInt[0];
    s32 top = pParams->uParameters.scInt[1];
    s32 right = pParams->uParameters.scInt[2];
    s32 bottom = pParams->uParameters.scInt[3];

    FontSetBox(left, top, right, bottom);
}

/*
================
ScriptFnFontJustify

Script function: FontSetJustify
================
*/
void ScriptFnFontJustify(sScriptParameters *pParams)
{
    s32 horizJustify = pParams->uParameters.scInt[0];
    s32 vertJustify = pParams->uParameters.scInt[1];

    FontSetJustify(horizJustify, vertJustify);
}

/*
================
ScriptFnFontSetZoom

Script function: FontSetZoom
================
*/
void ScriptFnFontSetZoom(sScriptParameters *pParams)
{
    f32 zoom = pParams->uParameters.scFloat[0];

    FontSetZoom(zoom);
}

/*
================
ScriptFnFontHorizSpacing

Script function
================
*/
void ScriptFnFontHorizSpacing(sScriptParameters *pParams)
{
    // BUG: a copy of ScriptFnFontSetWidthScale, so the scripts can't set the spacing
    f32 widthScale = pParams->uParameters.scFloat[0];

    FontSetWidthScale(widthScale);
}

/*
================
ScriptFnFontVertSpacing

Script function: FontSetVertSpacing
================
*/
void ScriptFnFontVertSpacing(sScriptParameters *pParams)
{
    s32 vertCharSpacing = pParams->uParameters.scInt[0];

    FontSetVertSpacing(vertCharSpacing);
}
