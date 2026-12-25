// main.c -- starts and stops everything, and main itself

#include "common.h"
#include "input/inc/input.h"
#include "maths/inc/vecmat.h"
#include "XG4Camera.h"
#include "xai.h"

sMainClass gMainVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
char **gCopyArgv;
int gCopyArgc;

/*
================
DirectPrint

Prints a string
================
*/
void DirectPrint(char *pString)
{
    DebugPrintf(0xDFFFFFFF, pString);
}

/*
================
SelectVideoMode

Chooses the picture for the country of the console
================
*/
void SelectVideoMode(void)
{
    gMainVar.BasicTVMode = XGetConsoleVideoMode();

    switch (gMainVar.BasicTVMode) {
    case X_TV_MODE_PAL:
        printf("\n*************\n I think I am a PAL Console\n\n*********");
        gMainVar.VideoMode = X_PAL_NON_INTERLACED;
        break;
    case X_TV_MODE_NTSC:
        printf("\n*************\n I think I am a NTSC Console\n\n*********");
        gMainVar.VideoMode = X_NTSC_NON_INTERLACED;
        break;
    default:
        printf("\n*************\n I don't know what i am!!! (going to be NTSC though)..\n\n*********");
        gMainVar.VideoMode = X_NTSC_NON_INTERLACED;
        break;
    }
}

/*
================
ShowLoading

Draws LOADING. The text changes its colour a little with every call
================
*/
void ShowLoading(void)
{
    static u8 ldRed = 200;
    static u8 ldGreen = 0;
    static u8 ldBlue = 0;
    s32 colour;
    char *msg;

    msg = gDebugInfoLoadingLocalised[0];

    // the colour goes from red through green and blue back to red
    if (ldBlue == 0) {
        ldGreen += MIN(200 - ldGreen, ldRed >> 4);
        ldRed = ldRed < (ldGreen >> 4) ? 0 : ldRed - (ldGreen >> 4);
    }
    if (ldRed == 0) {
        ldBlue += MIN(200 - ldBlue, ldGreen >> 4);
        ldGreen = ldGreen < (ldBlue >> 4) ? 0 : ldGreen - (ldBlue >> 4);
    }
    if (ldGreen == 0) {
        ldRed += MIN(200 - ldRed, ldBlue >> 4);
        ldBlue = ldBlue < (ldRed >> 4) ? 0 : ldBlue - (ldRed >> 4);
    }

    colour = 0xFF000000 | (ldRed << 16) | (ldGreen << 8) | ldBlue;

    XClear(3);
    FontSetDefaults();
    FontSetResidentFont(1);
    FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
    FontSetColour(0xFF000000);
    FontPrint(2.0f, 332.0f, true, msg);
    FontSetColour(colour);
    FontPrint(0.0f, 330.0f, true, msg);
    XSwapBuffers();
}

/*
================
MainInit

Starts everything
================
*/
s32 MainInit(void)
{
    PlatformPreInit();
    if (gBuildMode == 2) {
        SelectVideoMode();
        XVideoMode(gMainVar.VideoMode, X_32BIT, X_32BIT, 640, 512);

        FontInit();
        FontLoadResidentFontsFromC(XG4FONTSData);

        ShowLoading();
        ShowLoading();
    }

    DebugInit();

    PlatformInit();

    if (gBuildMode != 2) {
        SelectVideoMode();
        XVideoMode(gMainVar.VideoMode, X_32BIT, X_32BIT, 640, 512);
    }

    InputKeyboardInit();

    XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);

    if (gBuildMode != 2) {
        FontInit();
        FontLoadResidentFontsFromC(XG4FONTSData);
    }

    ShowLoading();
    ShowLoading();

    ScriptInit(2);
    ScriptLevelInit();

    ShowLoading();
    AnimObjInit();

    ShowLoading();
    XG_SceneInit();

    InputPadInit(0);

    IntroMoviePlay();

    if (gBuildMode != 2) {
        SelectVideoMode();
        XVideoMode(gMainVar.VideoMode, X_32BIT, X_32BIT, 640, 512);
    }

    ShowLoading();
    ShowLoading();

    ShowLoading();
    ParticleSystemInit();

    ShowLoading();
    VeffectInit();

    ShowLoading();
    WeaponInit();

    WeatherInit();

    FontSetResidentFont(0);

    ScriptExecInit();
    XG4CameraInit();

    XAIInit();

    ShowLoading();
    SoundInit();

    ShowLoading();
    DebugFrontEndInit();

    FMVChDir("\\XGRA\\MOVIES\\PS2\\");

    return 1;
}

/*
================
MainTerm

Ends everything
================
*/
void MainTerm(void)
{
    SceneTerm();

    DebugFrontEndTerm();

    SoundTerm();

    ScriptLevelTerm();

    ScriptTerm();

    FontTerm();

    VeffectStopAll();

    ParticleSystemTerm();

    WeaponTerm();

    InputPadTerm();

    PlatformTerm();

    DaveWeatherRainTerm();
}

/*
================
main

Starts the game, runs it and ends it
================
*/
int main(int argc, char **argv)
{
    s32 x;

    gCopyArgc = argc;
    gCopyArgv = argv;

    MainInit();

    DebugPrintf(0xDFFFFFFF, "XG4 running...\n");
    printf("*********************************\narguments received : %d\n", argc);

    for (x = 0; x < argc; x++) {
        printf("arg %d = \"%s\"\n*********************************\n", x, argv[x]);
    }

    ShowLoading();

    GameDefaultsInit();

    ShowLoading();

    GameLoop();

    MainTerm();

    return 0;
}
