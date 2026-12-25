// FrontEndRender (XG4/CODE/main/src/frontend.c)
//
// OPEN: matches in this form, 147 of 147 instructions, but only with an empty `if` whose two tests are a guess: the code shows that a test of members of
// gGameVar stood there, not which members. Without it 13 instructions differ. `rules` would report the empty `if` (R17), and
// a guess doesn't belong in src/, so the function isn't there.
//
// The evidence: the original makes the address of gGameVar in front of the call of FeckLibRender (line 1368) and on a line of its own, 1359:
// `lui v0,gGameVar; move s4,v0` (1359), `jal FeckLibRender; addiu s1,v0,gGameVar`. Without the `if` it is made only for the first use, newgameState on
// line 1396, and 13 instructions differ. So a test of gGameVar's members stood on line 1359 and its body, up to line 1367, is gone.
// It had two parts joined by `||`: only then the compiler still has a branch there when it shares addresses between blocks (gcse), and drops it afterwards.
// A single test, `&&` in an empty `if`, a local that is never read, do/while(0), switch and loops are gone too early (10 to 13 instructions differ).
//
// What the bytes don't show: which members and which values. All of these match: newgameState twice, gameState twice, one of each, pCoreRes and
// newgameState. `bool x = gGameVar.newgameState == A || gGameVar.newgameState == B;` with x never read matches as well.
// The prototype's version is only the test of pG->state and the call.

/*
================
FrontEndRender
================
*/
void FrontEndRender(void)
{
    sFrontEndClass *pG = &gFrontEndVar;
    bool bFakeGame;

    if (pG->state == FE_STATE_LOADED) {
        if (gGameVar.newgameState == GAME_STATE_RACE || gGameVar.newgameState == GAME_STATE_FRONTEND) {
        }

        FeckLibRender();
        XSpriteTransform(TEST_X_ORIGIN, TEST_Y_ORIGIN, 1.0f, 1.0f);

        if (pG->bExit) {
            s32 alpha = 0;

            pG->bExit = false;

            DemoPauseFadeToBlack();

            if (gGameVar.newgameState == GAME_STATE_LEVEL_TERM) {
                XSwapBuffers();
                XVideoMode(gMainVar.VideoMode, X_32BIT, X_32BIT, 640, 512);
                XSwapBuffers();
            }

            gFeckLibRenderVar.menuColour = 0xFFFFFFFF;
            gFeckLibRenderVar.objectColour = 0xFFFFFFFF;

            while (alpha < 276) {
                if (gGameVar.pCoreRes) {
                    DebugDemoLoadingScreen(".");
                }
                XSwapBuffers();
                alpha += 8;
            }

            bFakeGame = false;
            if (InputPadIsButtonHeld(0, PAD_L1)) {
                bFakeGame = true;
            }

            if (InputPadIsButtonHeld(0, PAD_L2)) {
                // BUG: the array has eight entries. The last four go into gRaceResults_ContractStatus
                gRaceResults_Pos[0] = 1;
                gRaceResults_Pos[1] = 2;
                gRaceResults_Pos[2] = 3;
                gRaceResults_Pos[3] = 4;
                gRaceResults_Pos[4] = 5;
                gRaceResults_Pos[5] = 6;
                gRaceResults_Pos[6] = 7;
                gRaceResults_Pos[7] = 8;
                gRaceResults_Pos[8] = 9;
                gRaceResults_Pos[9] = 10;
                gRaceResults_Pos[10] = 11;
                gRaceResults_Pos[11] = 12;
            }

            if (InputPadIsButtonHeld(0, PAD_R2)) {
                gRaceResults_ContractStatus[0] = 1;
                gRaceResults_ContractStatus[1] = 1;
                gRaceResults_ContractStatus[2] = 1;
                gRaceResults_ContractStatus[3] = 1;
                gRaceResults_ContractStatus[4] = 1;
                gRaceResults_ContractStatus[5] = 1;
                gRaceResults_ContractStatus[6] = 1;
                gRaceResults_ContractStatus[7] = 1;
            }

            if (!bFakeGame) {
                FrontEndFree();
            }

            if (gGameVar.gameState == GAME_STATE_FRONTEND) {
                if (!bFakeGame) {
                    FrontEndUseRes(1);
                    FeckLibSetStartMenu(-1);
                }

                RaceLogicSetUpRacing(bFakeGame);
            } else {
                FrontEndUseRes(0);
            }
        }
    }
}
