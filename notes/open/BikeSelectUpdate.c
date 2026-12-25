// BikeSelectUpdate (XG4/CODE/main/src/bikeselect.c)
//
// OPEN: 79 of 261 instructions differ, 69 of them only in the register. The original makes the address on line 340 in another way, which moves all the
// saved registers. With a test of two members joined by || in front of that line, which leaves no instruction and is a guess, 62 differ: then only
// $s0 to $s3 have each other's values. No form was found that matches. Below is the version without the guess.
//
// What differs: for `if (pVar->bikeRotation[player] > 135.0f)` (original line 340) the original makes the address as gBikeSelectVar+0x38 + player*4, as it
// does on lines 409-414, which come out right. Here it is 44(s1), from the pointer to playerState[player]. That shifts all the saved registers.
// Tried: x = x - 360, += -360, the comparison turned round, a local pointer, `*(pVar->bikeRotation + player)`, the bools set in statements of their own,
// bAllIdle before and behind the if, a nested if for controllerPort, `1 << team` in the test, and all 32 mixtures of `gBikeSelectVar.` and `pVar->` in
// five places (best: 70, with only the block of line 404 direct).
//
// Second round (about 110 forms). 62 of 261 with a vanished test in front of line 340, on any of the lines 325 to 339, which have no instructions in the original:
//     if (pVar->controllerPort[player] == 1 || pVar->playerState[player] == 2) {
//     }
// Then line 340 makes its address as the original does, the constant 1 and the address stay where they are, and the length is right (261). What is left are the saved registers:
// original $s0 &controllerPort[0], $s1 player, $s2 pVar, $s3 &playerState[player]; here $s1, $s0, $s3, $s2.
// Why it helps: the compiler replaces pVar by the variable's address only where a label stands between the block and the head of the loop. Line 409 is such a place, 340 isn't without a label.
// Any two different members joined by || do (minimumState, numPlayers, teamAvail, playerState, controllerPort); one member twice, a single test or a test with a dead body don't.
// The registers want one more use each of &controllerPort[0] and pVar, so one more copy of `pVar + 0x30` that vanished late (the compiler puts one at the end of every path to line 373).
// The lines have room: 345 -> 351 has three closing braces and three lines more, 363 -> 373 has ten lines. Not found: a second vanished test at 15 places (start of the loop, 312, 316, 323,
// 344, 346, 355, 360, 361, 364, 378, 400), gBikeSelectVar. at 340 (then the address operands are the other way round), a longer loop by up to 20 calls.

/*
================
BikeSelectUpdate
================
*/
void BikeSelectUpdate(void)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s32 player;
    bool bAllReady = true;
    bool bAllIdle = true;

    for (player = 0; player < pVar->numPlayers; player++) {
        if (PlayerHit(player, PAD_START)) {
            if (pVar->minimumState == BIKESELECT_IDLE) {
                if (pVar->playerState[player] == BIKESELECT_IDLE) {
                    pVar->playerState[player] = BIKESELECT_ACTIVE;
                    pVar->teamSelected[player] = 0;
                    pVar->controllerPort[player] = pVar->portOfLastAction;
                    SoundFeckSound(2);
                }
            }
        } else if (PlayerHit(player, PAD_CROSS)) {
            if (pVar->playerState[player] == BIKESELECT_ACTIVE) {
                if ((pVar->teamAvail >> pVar->teamSelected[player]) & 1) {
                    pVar->playerState[player] = BIKESELECT_CONFIRMED;
                    SoundFeckSound(2);
                    if (pVar->bikeRotation[player] > 135.0f) {
                        pVar->bikeRotation[player] -= 360.0f;
                    }
                } else {
                    SoundFeckSound(4);
                }
            }
        } else if (PlayerHit(player, PAD_TRIANGLE)) {
            if (pVar->playerState[player] > pVar->minimumState) {
                pVar->bikeRotation[player] = 135.0f;
                pVar->playerState[player]--;
                SoundFeckSound(3);
                bAllIdle = false;
                if (pVar->playerState[player] == BIKESELECT_IDLE) {
                    pVar->controllerPort[player] = -1;
                }
            }
        }

        if (pVar->controllerPort[player] >= 0 && !InputPadIsPresent(pVar->controllerPort[player])) {
            InputPadFakeButtonHit(0, PAD_TRIANGLE);
            return;
        }

        switch (pVar->playerState[player]) {
            case BIKESELECT_IDLE:
                bAllReady = false;
                break;

            case BIKESELECT_ACTIVE:
                bAllReady = false;
                if (pVar->minimumState == BIKESELECT_IDLE) {
                    bAllIdle = false;
                }

                if (PlayerHit(player, PAD_DPAD_LEFT) || PlayerHit(player, PAD_STICK1_LEFT)) {
                    BikeSelectChangeBike(player, -1);
                }
                if (PlayerHit(player, PAD_DPAD_RIGHT) || PlayerHit(player, PAD_STICK1_RIGHT)) {
                    BikeSelectChangeBike(player, 1);
                }

                pVar->bikeRotation[player] += 0.5f;
                if (pVar->bikeRotation[player] > 360.0f) {
                    pVar->bikeRotation[player] -= 360.0f;
                }
                break;

            case BIKESELECT_CONFIRMED:
                bAllIdle = false;
                if (pVar->bikeRotation[player] < 135.0f) {
                    bAllReady = false;
                    pVar->bikeRotation[player] += 20.0f;
                    if (pVar->bikeRotation[player] > 135.0f) {
                        pVar->bikeRotation[player] = 135.0f;
                    }
                }
                break;
        }
    }

    if (!bAllIdle) {
        InputPadClearHitsAllPads();
    }

    gMultiPlayerBikes[0] = pVar->teamSelected[0] + 1;
    gMultiPlayerBikes[1] = pVar->teamSelected[1] + 1;
    gMultiPlayerBikes[2] = pVar->teamSelected[2] + 1;
    gMultiPlayerBikes[3] = pVar->teamSelected[3] + 1;

    if (bAllReady && pVar->numPlayers) {
        s32 port;
        s32 nonPlayers;
        s32 freePort;

        // the players that aren't there get the ports that are left
        for (nonPlayers = pVar->numPlayers - 1; nonPlayers < 4; nonPlayers++) {
            for (freePort = 0; freePort < 4; freePort++) {
                bool bFound = false;

                for (port = 0; port < 4; port++) {
                    if (pVar->controllerPort[port] == freePort) {
                        bFound = true;
                        break;
                    }
                }

                if (!bFound) {
                    pVar->controllerPort[nonPlayers] = freePort;
                }
            }
        }

        gFrontEndVar.bExit = true;
    }
}
