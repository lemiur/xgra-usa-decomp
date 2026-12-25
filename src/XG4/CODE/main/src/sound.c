// sound.c -- the race's sound: engines, triggers, speech and music, and a display to tune the engines with

#include "common.h"
#include "cycle.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "xg4camera.h"
#include "input/inc/input.h"
#include "utility.h"
#include "xai.h"
#include "maths/inc/plane.h"

bool gbFeckSoundPlayingThisFrame = false;
s32 gDrawEngineGraphs = 0;
u8 gMusicVol = 100;
u8 gMusicCopy = 100;
s32 gEngineEditorLayerNum = 0;
s32 gEngineEditorGraphPoint = 0;
sSoundClass gSoundVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sSoundEngineClass gSoundEngineVar;
bool b2DModeOldZTest;

/*
================
SoundInit

Starts the sound library and loads the engines and all banks
================
*/
void SoundInit(void)
{
    sSoundClass *pSoundVar = &gSoundVar;

    SndInit();
    SndSetBankNamePrefix("XG4");
    SndSetRoot("\\XGRA\\Sounds\\PS2\\");

    SndSetBaseStreamNum(1);

    SndSetGlobalDopplerFactor(120.0f);

    SoundInitEngines();

    SndLoadBank(16, 1);
    SndLoadBank(1, 1);
    SndLoadBank(2, 1);
    SndLoadBank(3, 1);
    SndLoadBank(4, 1);
    SndLoadBank(5, 1);
    SndLoadBank(9, 1);
    SndLoadBank(6, 1);
    SndLoadBank(7, 1);
    SndLoadBank(8, 1);
    SndLoadBank(10, 1);
    SndLoadBank(11, 1);
    SndLoadBank(12, 1);
    SndLoadBank(13, 1);
    SndLoadBank(15, 1);
    SndLoadBank(17, 1);
    SndLoadBank(18, 1);
    SndLoadBank(19, 1);
    SndLoadBank(20, 1);
    SndLoadBank(29, 1);
    SndLoadBank(21, 1);

    SndSetNumListeners(1);

    pSoundVar->cockpitRattleStreamSource = -1;
    pSoundVar->gameMusicSource = -1;
    pSoundVar->gameMusicTrackNo = -1;
    pSoundVar->flyBySource = -1;
    pSoundVar->bikeComputerSource = -1;
    pSoundVar->hudAlarmSource = -1;

    SoundUpdate(1);
}

/*
================
SoundTerm

Ends the sound library
================
*/
void SoundTerm(void)
{
    SndStopAll();
    SoundUpdate(1);
    SndUpdate(1);
    SndTerm();
}

/*
================
SoundLevelInit

Creates the engines and the master sources of all bikes
================
*/
void SoundLevelInit(void)
{
    s32 n;
    s32 numCycles = CycleGetNumCycles();

    for (n = 0; n < numCycles; n++) {
        sCycle *pCycle = CycleGetCycle(n);

        pCycle->engineSoundNum = SoundCreateEngine(3 - pCycle->pPlayer->bikeEvo);
        pCycle->sfxMasterSource = SndCreateMasterSource();
        pCycle->sfxItemSource = -1;
        pCycle->sfxSurfaceSource = -1;
        pCycle->sfxShieldHitLoop = -1;
        pCycle->sfxScrapeSource = -1;
        pCycle->sfxSkidSource = -1;
    }
}

/*
================
SoundLevelTerm

Ends all sounds of a race
================
*/
void SoundLevelTerm(void)
{
    s32 n;
    u32 i;
    s32 numCycles = CycleGetNumCycles();
    sSoundClass *pSoundVar = &gSoundVar;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;

    for (n = 0; n < numCycles; n++) {
        sCycle *pCycle = CycleGetCycle(n);

        if (pCycle->engineSoundNum != -1) {
            SoundDestroyEngine(pCycle->engineSoundNum);
            pCycle->engineSoundNum = -1;
        }
        if (pCycle->sfxMasterSource != -1) {
            SndReleaseMasterSource(pCycle->sfxMasterSource);
            pCycle->sfxMasterSource = -1;
        }

        if (pCycle->sfxItemSource != -1) {
            SndStop(pCycle->sfxItemSource);
            SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
            pCycle->sfxItemSource = -1;
        }
        if (pCycle->sfxSurfaceSource != -1) {
            SndStop(pCycle->sfxSurfaceSource);
            SndDestroySource(pCycle->sfxSurfaceSource, SND_DESTROY_NOW);
            pCycle->sfxSurfaceSource = -1;
        }
        if (pCycle->sfxShieldHitLoop != -1) {
            SndStop(pCycle->sfxShieldHitLoop);
            SndDestroySource(pCycle->sfxShieldHitLoop, SND_DESTROY_NOW);
            pCycle->sfxShieldHitLoop = -1;
        }
        if (pCycle->sfxScrapeSource != -1) {
            SndStop(pCycle->sfxScrapeSource);
            SndDestroySource(pCycle->sfxScrapeSource, SND_DESTROY_NOW);
            pCycle->sfxScrapeSource = -1;
        }
        if (pCycle->sfxSkidSource != -1) {
            SndStop(pCycle->sfxSkidSource);
            SndDestroySource(pCycle->sfxSkidSource, SND_DESTROY_NOW);
            pCycle->sfxSkidSource = -1;
        }
    }

    if (pXG4SplineAnims->pRes && pXG4SplineAnims->pRes->NumSplineAnims) {
        if (pXG4SplineAnims->pSplineAnimsInGame) {
            for (i = 0; i < pXG4SplineAnims->pRes->NumSplineAnims - 1; i++) {
                if (pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle != -1) {
                    SndStop(pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle);
                    SndDestroySource(pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle, SND_DESTROY_NOW);
                    pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle = -1;
                }
            }
        }
    }

    if (pSoundVar->cockpitRattleStreamSource != -1) {
        SndStop(pSoundVar->cockpitRattleStreamSource);
        SndDestroySource(pSoundVar->cockpitRattleStreamSource, SND_DESTROY_NOW);
        pSoundVar->cockpitRattleStreamSource = -1;
    }
    if (pSoundVar->bikeComputerSource != -1) {
        SndStop(pSoundVar->bikeComputerSource);
        SndDestroySource(pSoundVar->bikeComputerSource, SND_DESTROY_NOW);
        pSoundVar->bikeComputerSource = -1;
    }
    if (pSoundVar->flyBySource != -1) {
        SndStop(pSoundVar->flyBySource);
        SndDestroySource(pSoundVar->flyBySource, SND_DESTROY_NOW);
        pSoundVar->flyBySource = -1;
    }
    if (pSoundVar->hudAlarmSource != -1) {
        SndStop(pSoundVar->hudAlarmSource);
        SndDestroySource(pSoundVar->hudAlarmSource, SND_DESTROY_NOW);
        pSoundVar->hudAlarmSource = -1;
    }

    SndStopAll();
}

/*
================
SoundKillCycle

Ends all sounds of a bike
================
*/
void SoundKillCycle(sCycle *pCycle)
{
    if (pCycle->engineSoundNum != -1) {
        SoundDestroyEngine(pCycle->engineSoundNum);
        pCycle->engineSoundNum = -1;
    }
    SndReleaseMasterSource(pCycle->sfxMasterSource);
    pCycle->sfxMasterSource = -1;

    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }
    if (pCycle->sfxSurfaceSource != -1) {
        SndStop(pCycle->sfxSurfaceSource);
        SndDestroySource(pCycle->sfxSurfaceSource, SND_DESTROY_NOW);
        pCycle->sfxSurfaceSource = -1;
    }
    if (pCycle->sfxShieldHitLoop != -1) {
        SndStop(pCycle->sfxShieldHitLoop);
        SndDestroySource(pCycle->sfxShieldHitLoop, SND_DESTROY_NOW);
        pCycle->sfxShieldHitLoop = -1;
    }
    if (pCycle->sfxScrapeSource != -1) {
        SndStop(pCycle->sfxScrapeSource);
        SndDestroySource(pCycle->sfxScrapeSource, SND_DESTROY_NOW);
        pCycle->sfxScrapeSource = -1;
    }
    if (pCycle->sfxSkidSource != -1) {
        SndStop(pCycle->sfxSkidSource);
        SndDestroySource(pCycle->sfxSkidSource, SND_DESTROY_NOW);
        pCycle->sfxSkidSource = -1;
    }
}

/*
================
SoundUpdate

Updates the music, the engines, the sounds of tyres and walls, the alarm for a low shield, the listeners and the rattle of the cockpit.
With bNoListener only the music
================
*/
s32 SoundUpdate(u8 bNoListener)
{
    sVec3 cameraVel;
    sVec3 cameraPos;
    sMat33 cameraMat;
    s32 trackNo;
    sSoundClass *pSoundVar = &gSoundVar;
    s32 wantAlarm = 0;

    gbFeckSoundPlayingThisFrame = false;

    // music
    switch (gGameVar.gameState) {
    case GAME_STATE_FRONTEND:
        trackNo = 0;
        break;
    case GAME_STATE_RACE:
        trackNo = (gGameVar.raceInfo.levelNo - 1) / 4;
        trackNo += (2 - gScriptVar.pGameVarStruct->MusicGenre) * 7;
        trackNo++;
        break;
    default:
        trackNo = -1;
        break;
    }

    if (trackNo == -1) {
        if (pSoundVar->gameMusicSource != -1) {
            SndStop(pSoundVar->gameMusicSource);
            SndDestroySource(pSoundVar->gameMusicSource, SND_DESTROY_NOW);
            pSoundVar->gameMusicTrackNo = -1;
            pSoundVar->gameMusicSource = -1;
        }
    } else if (pSoundVar->gameMusicSource == -1) {
        if (gGameVar.newgameState == GAME_STATE_NULL) {
            SndCreateSourceWithNumPointer(16, trackNo, &pSoundVar->gameMusicSource);
            if (pSoundVar->gameMusicSource != -1) {
                SndPlay(pSoundVar->gameMusicSource, 0);
                SndDestroySource(pSoundVar->gameMusicSource, SND_DESTROY_AT_END);
                pSoundVar->gameMusicTrackNo = trackNo;
            }
        }
    } else if (pSoundVar->gameMusicTrackNo != trackNo) {
        SndStop(pSoundVar->gameMusicSource);
        SndDestroySource(pSoundVar->gameMusicSource, SND_DESTROY_NOW);
        pSoundVar->gameMusicTrackNo = -1;
    }

    if (!bNoListener) {
        s32 n;
        s32 cameraNum;
        s32 cockpitVol = 0;
        s32 numCycles = CycleGetNumCycles();

        for (n = 0; n < numCycles; n++) {
            s32 requiredSurfaceSound;
            s32 requiredSkidSound;
            f32 skidiness;
            sCycle *pPlayerCycle = CycleGetCycle(n);

            if (pPlayerCycle->status.alive == CYCLE_DEAD) {
                continue;
            }

            SndSetMasterProps(pPlayerCycle->sfxMasterSource, &pPlayerCycle->pos, &pPlayerCycle->physics.baseVel);

            if (pPlayerCycle->engineSoundNum != -1) {
                sSoundEngineProps engineProps;

                engineProps.damage = 0.0f;

                engineProps.exhaustPos = pPlayerCycle->pos;
                engineProps.gasPedal = pPlayerCycle->physics.thrust;

                engineProps.pos = pPlayerCycle->pos;
                engineProps.rpm = SoundGearboxGetRpm(n, pPlayerCycle);
                engineProps.speed = pPlayerCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale);
                engineProps.speed *= 0.9f;
                engineProps.torque = 0.0f;

                engineProps.vel = pPlayerCycle->physics.baseVel;
                engineProps.wobbleOffset = 0;

                SoundSetEngineProps(n, &engineProps);
            }

            if (pPlayerCycle->sfxShieldHitLoop != -1) {
                sVec3 shieldHitPos;

                Vec3_Add(&shieldHitPos, &pPlayerCycle->pos, &pPlayerCycle->sfxShieldHitPos);
                SndSet3Dprops(pPlayerCycle->sfxShieldHitLoop, &shieldHitPos, &pPlayerCycle->physics.baseVel);
            }

            // tyres: what the bike rides on
            if (pPlayerCycle->physics.trackColType < 26) {
                switch (pPlayerCycle->physics.trackColType) {
                case 1:
                case 2:
                case 3:
                case 7:
                    requiredSurfaceSound = 2;
                    requiredSkidSound = 1;
                    break;
                case 5:
                case 6:
                    if (gGameVar.raceInfo.raceSubType != CAREER_RACE_NOTURBO) {
                        requiredSurfaceSound = 4;
                    } else {
                        requiredSurfaceSound = 2;
                    }
                    requiredSkidSound = 1;
                    break;
                case 4:
                    requiredSurfaceSound = 3;
                    requiredSkidSound = 1;
                    break;
                case 10:
                case 11:
                case 12:
                case 13:
                case 14:
                case 15:
                case 16:
                case 17:
                case 18:
                case 19:
                case 20:
                case 21:
                case 22:
                case 23:
                    requiredSurfaceSound = 0;
                    requiredSkidSound = -1;
                    break;
                case 0:
                default:
                    requiredSurfaceSound = -1;
                    requiredSkidSound = -1;
                    break;
                }
            } else {
                requiredSurfaceSound = -1;
                requiredSkidSound = -1;
            }

            if (pPlayerCycle->sfxSurfaceSource == -1) {
                if (requiredSurfaceSound != -1) {
                    SndCreateSourceWithNumPointer(17, requiredSurfaceSound, &pPlayerCycle->sfxSurfaceSource);
                    SndSetSourceMaster(pPlayerCycle->sfxSurfaceSource, pPlayerCycle->sfxMasterSource);
                    pPlayerCycle->sfxSurfaceSound = requiredSurfaceSound;
                    if (requiredSurfaceSound != 4) {
                        SndOverrideVol(pPlayerCycle->sfxSurfaceSource, 0);
                        pPlayerCycle->sfxSurfaceVol = 0;
                    } else {
                        s32 pitch;

                        pitch = (pPlayerCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) - 350.0f) / 7.0f;
                        pitch += 256;
                        if (pitch > 400) {
                            pitch = 400;
                        }
                        if (pitch < 200) {
                            pitch = 200;
                        }

                        SndSetPitch(pPlayerCycle->sfxSurfaceSource, pitch);
                        pPlayerCycle->sfxSurfaceVol = 100;
                    }
                    SndPlay(pPlayerCycle->sfxSurfaceSource, 0);
                }
            }

            if (pPlayerCycle->sfxSurfaceSound == requiredSurfaceSound && requiredSurfaceSound != -1) {
                if (requiredSurfaceSound != 4) {
                    s32 requiredVol;

                    requiredVol = pPlayerCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) * 0.2f;
                    if (requiredVol < 0) {
                        requiredVol = -requiredVol;
                    }
                    if (requiredVol > 100) {
                        requiredVol = 100;
                    }

                    if (requiredVol != pPlayerCycle->sfxSurfaceVol) {
                        if (requiredVol > pPlayerCycle->sfxSurfaceVol + 30) {
                            pPlayerCycle->sfxSurfaceVol += 30;
                        } else if (requiredVol < pPlayerCycle->sfxSurfaceVol - 30) {
                            pPlayerCycle->sfxSurfaceVol -= 30;
                        } else {
                            pPlayerCycle->sfxSurfaceVol = requiredVol;
                        }
                        SndOverrideVol(pPlayerCycle->sfxSurfaceSource, pPlayerCycle->sfxSurfaceVol);
                    }
                }
            } else {
                if (pPlayerCycle->sfxSurfaceVol > 30) {
                    pPlayerCycle->sfxSurfaceVol -= 30;
                    SndOverrideVol(pPlayerCycle->sfxSurfaceSource, pPlayerCycle->sfxSurfaceVol);
                } else if (pPlayerCycle->sfxSurfaceSource != -1) {
                    SndStop(pPlayerCycle->sfxSurfaceSource);
                    SndDestroySource(pPlayerCycle->sfxSurfaceSource, SND_DESTROY_NOW);
                }
            }

            // tyres: skidding
            skidiness = Math_Fabs(pPlayerCycle->physics.lateralVel);
            skidiness -= pPlayerCycle->physics.def.gripStrength * 0.7f;
            if (skidiness > 0.0f) {
                if (requiredSkidSound != -1 && pPlayerCycle->sfxSkidSource == -1) {
                    pPlayerCycle->sfxSkidSource = SndCreateSource(17, requiredSkidSound);
                    SndSetSourceMaster(pPlayerCycle->sfxSkidSource, pPlayerCycle->sfxMasterSource);
                    SndOverrideVol(pPlayerCycle->sfxSkidSource, 0);
                    SndPlay(pPlayerCycle->sfxSkidSource, 0);
                    pPlayerCycle->sfxSkidSound = requiredSkidSound;
                }
            } else {
                requiredSkidSound = -1;
            }

            if (pPlayerCycle->sfxSkidSound == requiredSkidSound && pPlayerCycle->sfxSkidSource != -1 && requiredSkidSound != -1) {
                s32 skidVol = skidiness * 800.0f;
                s32 skidPitch;

                if (skidVol > 100) {
                    skidVol = 100;
                }

                skidPitch = (s32) (150.0f - skidiness * 1500.0f) + 256;
                if (skidPitch < 256) {
                    skidPitch = 256;
                }

                if (skidVol != pPlayerCycle->sfxSkidVol) {
                    if (pPlayerCycle->sfxSkidVol > skidVol + 30) {
                        pPlayerCycle->sfxSkidVol -= 30;
                    } else if (pPlayerCycle->sfxSkidVol < skidVol - 30) {
                        pPlayerCycle->sfxSkidVol += 30;
                    } else {
                        pPlayerCycle->sfxSkidVol = skidVol;
                    }
                    SndOverrideVol(pPlayerCycle->sfxSkidSource, pPlayerCycle->sfxSkidVol);
                }
                SndSetPitch(pPlayerCycle->sfxSkidSource, skidPitch);
            } else if (pPlayerCycle->sfxSkidSource != -1) {
                if (pPlayerCycle->sfxSkidVol > 30) {
                    pPlayerCycle->sfxSkidVol -= 30;
                    SndOverrideVol(pPlayerCycle->sfxSkidSource, pPlayerCycle->sfxSkidVol);
                } else {
                    SndStop(pPlayerCycle->sfxSkidSource);
                    SndDestroySource(pPlayerCycle->sfxSkidSource, SND_DESTROY_NOW);
                    pPlayerCycle->sfxSkidSource = -1;
                }
            }

            // scraping along a wall
            if (pPlayerCycle->veffectInfo.sparksWorld) {
                s32 scrapeVol;

                if (pPlayerCycle->sfxScrapeSource == -1) {
                    SndCreateSourceWithNumPointer(19, 1, &pPlayerCycle->sfxScrapeSource);
                    SndSetSourceMaster(pPlayerCycle->sfxScrapeSource, pPlayerCycle->sfxMasterSource);
                    SndOverrideVol(pPlayerCycle->sfxScrapeSource, 0);
                    SndPlay(pPlayerCycle->sfxScrapeSource, 0);
                }
                scrapeVol = pPlayerCycle->veffectInfo.sparksWorld * 5;
                if (scrapeVol > 100) {
                    scrapeVol = 100;
                }
                SndOverrideVol(pPlayerCycle->sfxScrapeSource, scrapeVol);
            } else {
                if (pPlayerCycle->sfxScrapeSource != -1) {
                    SndStop(pPlayerCycle->sfxScrapeSource);
                    SndDestroySource(pPlayerCycle->sfxScrapeSource, SND_DESTROY_NOW);
                    pPlayerCycle->sfxScrapeSource = -1;
                }
            }

            if (!gGameVar.bIsReplay) {
                if (pPlayerCycle->pPlayer->playerType == PLAYER_HUMAN) {
                    if (!wantAlarm) {
                        if (pPlayerCycle->status.shieldEnergy < pPlayerCycle->status.shieldMax * 0.3f) {
                            wantAlarm = 1;
                        }
                    }
                }
            }
        }

        if (wantAlarm) {
            if (pSoundVar->hudAlarmSource == -1) {
                pSoundVar->hudAlarmSource = SndCreateSource(21, 6);
                SndPlay(pSoundVar->hudAlarmSource, 0);
            }
        } else {
            if (pSoundVar->hudAlarmSource != -1) {
                SndStop(pSoundVar->hudAlarmSource);
                SndDestroySource(pSoundVar->hudAlarmSource, SND_DESTROY_NOW);
                pSoundVar->hudAlarmSource = -1;
            }
        }

        // listeners
        SndSetNumListeners(gXG4CameraVar.numActive);
        for (cameraNum = 0; cameraNum < gXG4CameraVar.numActive; cameraNum++) {
            cameraVel = *XG4CameraGetVelocity(cameraNum);
            cameraPos = *XG4CameraGetPos(cameraNum);
            cameraMat = *XG4CameraGetMatrix(cameraNum);

            Mat33_Transpose(&cameraMat);

            SndSetListenerPos(cameraNum, &cameraPos);
            SndSetListenerMat(cameraNum, &cameraMat);
            SndSetListenerVel(cameraNum, &cameraVel);

            if (gXG4CameraVar.XG4Camera[cameraNum].cameraMode == XG4CAMERA_MODE_COCKPIT) {
                s32 thisCockpitVol;
                sCycle *pCycle = CycleGetCycle(cameraNum);

                thisCockpitVol = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) * 0.1f;
                if (thisCockpitVol < 0) {
                    thisCockpitVol = -thisCockpitVol;
                }
                if (thisCockpitVol > 100) {
                    thisCockpitVol = 100;
                }

                cockpitVol += thisCockpitVol;
            }
        }

        if (cockpitVol > 0) {
            cockpitVol /= gXG4CameraVar.numActive;

            if (cockpitVol < 0) {
                cockpitVol = -cockpitVol;
            }
            if (cockpitVol > 100) {
                cockpitVol = 100;
            }

            if (pSoundVar->cockpitRattleStreamSource == -1) {
                SndCreateSourceWithNumPointer(20, 1, &pSoundVar->cockpitRattleStreamSource);
                SndOverrideVol(pSoundVar->cockpitRattleStreamSource, cockpitVol);
                SndPlay(pSoundVar->cockpitRattleStreamSource, 0);
            } else {
                SndOverrideVol(pSoundVar->cockpitRattleStreamSource, cockpitVol);
            }
        } else if (pSoundVar->cockpitRattleStreamSource != -1) {
            SndStop(pSoundVar->cockpitRattleStreamSource);
            SndDestroySource(pSoundVar->cockpitRattleStreamSource, SND_DESTROY_AT_END);
        }
    }

    SoundSetLevels(bNoListener);
    SndUpdate(0);

    return 0;
}

/*
================
SoundInitEngines

Loads the engines, and gives the first one the bank for its four layers
================
*/
void SoundInitEngines(void)
{
    s32 n;
    sSoundEngineClass *pEngineVar = &gSoundEngineVar;

    for (n = 0; n < 24; n++) {
        pEngineVar->engine[n].Allocated = 0;
    }

    SoundLoadEngines(0);
    pEngineVar->model[0].layer[0].bankNo = 2;
    pEngineVar->model[0].layer[1].bankNo = 2;
    pEngineVar->model[0].layer[2].bankNo = 2;
    pEngineVar->model[0].layer[3].bankNo = 2;
}

/*
================
SoundCreateEngine

Creates an engine: one sound for each of its four layers, silent at first. Returns its number, or -1 if there are 24 already
================
*/
s32 SoundCreateEngine(s32 modelNo)
{
    s32 n;
    sSoundEngine *pEngine;
    sSoundEngineClass *pEngineVar;

    pEngineVar = &gSoundEngineVar;

    for (n = 0; n < 24; n++) {
        if (pEngineVar->engine[n].Allocated == 0) {
            break;
        }
    }
    if (n == 24) {
        n = -1;
    } else {
        s32 layerNum;

        pEngine = &pEngineVar->engine[n];
        pEngine->Allocated = 1;
        pEngine->pModel = &pEngineVar->model[modelNo];
        pEngine->currentGear = 0;
        pEngine->masterSource = SndCreateMasterSource();

        for (layerNum = 0; layerNum < 4; layerNum++) {
            pEngine->sourceNum[layerNum] =
                    SndCreateSource(pEngine->pModel->layer[layerNum].bankNo, pEngine->pModel->layer[layerNum].sampleNo);
            SndSetSourceMaster(pEngine->sourceNum[layerNum], pEngine->masterSource);
            SndOverrideVol(pEngine->sourceNum[layerNum], 0);
            SndPlay(pEngine->sourceNum[layerNum], 0);
        }
    }

    return n;
}

/*
================
SoundGearboxGetRpm

Changes gears by the speed of the bike, and returns the revs
================
*/
f32 SoundGearboxGetRpm(s32 engineNum, sCycle *pCycle)
{
    sSoundEngineClass *pEngineVar = &gSoundEngineVar;
    sSoundEngine *pEngine = &pEngineVar->engine[engineNum];
    f32 revs;

    revs = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) * pEngine->pModel->gearbox.ratio[pEngine->currentGear];

    while (revs < pEngine->pModel->gearbox.changeDownRevs && pEngine->currentGear > 0) {
        pEngine->currentGear--;
        revs = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) * pEngine->pModel->gearbox.ratio[pEngine->currentGear];
    }

    while (revs > pEngine->pModel->gearbox.changeUpRevs && pEngine->currentGear < pEngine->pModel->gearbox.numGears - 1) {
        pEngine->currentGear++;
        revs = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) * pEngine->pModel->gearbox.ratio[pEngine->currentGear];
    }

    if (pEngine->currentGear == 0 && revs < pEngine->pModel->gearbox.tickover) {
        revs = pEngine->pModel->gearbox.tickover;
    }

    return revs;
}

/*
================
SoundSetEngineProps

Works out the volume and the pitch of each layer from the graphs of the model: over the speed or the revs, and by the gas pedal.
Neither changes faster than the model allows
================
*/
s32 SoundSetEngineProps(s32 engineNum, sSoundEngineProps *pEngineProps)
{
    s32 layerNum;
    sSoundEngineClass *pEngineVar = &gSoundEngineVar;
    sSoundEngine *pEngine = &pEngineVar->engine[engineNum];
    s32 flicker;

    // a badly damaged engine misses out layers for short times, the more often the worse it is
    flicker = ((s32) gGameVar.gameTimeMS + (s32) (pEngineProps->pos.x * 100.0f)) % (40 - (s32) (pEngineProps->damage * 10.0f));
    pEngine->props = *pEngineProps;

    if (pEngineProps->gasPedal < 0.0f) {
        pEngineProps->gasPedal *= -1.0f;
    }
    if (pEngineProps->speed < 0.0f) {
        pEngineProps->speed *= -3.0f;
    }
    if (pEngineProps->rpm < 0.0f) {
        pEngineProps->rpm *= -1.0f;
    }

    SndSetMasterProps(pEngine->masterSource, &pEngineProps->pos, &pEngineProps->vel);

    for (layerNum = 0; layerNum < 4; layerNum++) {
        s32 targetVol;
        s32 graphVol;
        s32 graphPitch;
        s32 targetPitch;
        sSoundEngineLayer *pLayer;

        pLayer = &pEngine->pModel->layer[layerNum];

        targetVol = 1000;

        if (pLayer->bVolIsSpeedGraph) {
            s8 graphPointPassed;

            for (graphPointPassed = 2; graphPointPassed > 0; graphPointPassed--) {
                if ((int) pEngineProps->speed > pLayer->volPointRevs[graphPointPassed]) {
                    break;
                }
            }

            graphVol = (pLayer->volPointVol[graphPointPassed + 1] - pLayer->volPointVol[graphPointPassed])
                    * ((int) pEngineProps->speed - pLayer->volPointRevs[graphPointPassed])
                    / (pLayer->volPointRevs[graphPointPassed + 1] - pLayer->volPointRevs[graphPointPassed]);
            graphVol += pLayer->volPointVol[graphPointPassed];
        } else {
            s8 graphPointPassed;

            for (graphPointPassed = 2; graphPointPassed > 0; graphPointPassed--) {
                if ((int) pEngineProps->rpm > pLayer->volPointRevs[graphPointPassed]) {
                    break;
                }
            }

            graphVol = (pLayer->volPointVol[graphPointPassed + 1] - pLayer->volPointVol[graphPointPassed])
                    * ((int) pEngineProps->rpm - pLayer->volPointRevs[graphPointPassed])
                    / (pLayer->volPointRevs[graphPointPassed + 1] - pLayer->volPointRevs[graphPointPassed]);
            graphVol += pLayer->volPointVol[graphPointPassed];
        }
        graphVol += pEngineProps->wobbleOffset * pLayer->volWobbliness / 100;

        if (graphVol <= 0) {
            targetVol = 0;
        } else if (graphVol <= 100) {
            targetVol *= graphVol;
            targetVol /= 100;
        }

        if (pLayer->bPitchIsSpeedGraph) {
            s8 graphPointPassed;

            for (graphPointPassed = 2; graphPointPassed > 0; graphPointPassed--) {
                if ((int) pEngineProps->speed > pLayer->pitchPointRevs[graphPointPassed]) {
                    break;
                }
            }

            graphPitch = (pLayer->pitchPointPitch[graphPointPassed + 1] - pLayer->pitchPointPitch[graphPointPassed])
                    * ((int) pEngineProps->speed - pLayer->pitchPointRevs[graphPointPassed])
                    / (pLayer->pitchPointRevs[graphPointPassed + 1] - pLayer->pitchPointRevs[graphPointPassed]);
            graphPitch += pLayer->pitchPointPitch[graphPointPassed];
        } else {
            s8 graphPointPassed;

            for (graphPointPassed = 2; graphPointPassed > 0; graphPointPassed--) {
                if ((int) pEngineProps->rpm > pLayer->pitchPointRevs[graphPointPassed]) {
                    break;
                }
            }

            graphPitch = (pLayer->pitchPointPitch[graphPointPassed + 1] - pLayer->pitchPointPitch[graphPointPassed])
                    * ((int) pEngineProps->rpm - pLayer->pitchPointRevs[graphPointPassed])
                    / (pLayer->pitchPointRevs[graphPointPassed + 1] - pLayer->pitchPointRevs[graphPointPassed]);
            graphPitch += pLayer->pitchPointPitch[graphPointPassed];
        }
        graphPitch += pEngineProps->wobbleOffset * pLayer->pitchWobbliness / 100;

        if (graphPitch < 251) {
            targetPitch = 250;
        } else {
            if (graphPitch > 100000) {
                targetPitch = 100000;
            } else {
                targetPitch = graphPitch;
            }
        }

        if (pEngineProps->gasPedal == 0.0f) {
            if (pLayer->accelOffVol >= 0) {
                targetPitch += pLayer->accelOffPitchOffset;
                targetVol *= pLayer->accelOffVol;
                targetVol /= 100;
            }
        } else {
            if (pLayer->accelOffVol < 0) {
                targetPitch += pLayer->accelOffPitchOffset;
                targetVol *= (s32) ((1.0f - pEngineProps->gasPedal) * (pLayer->accelOffVol + 100)) - pLayer->accelOffVol;
                targetVol /= 100;
            } else {
                if (pEngineProps->gasPedal < 1.0f) {
                    targetVol *= (s32) (pEngineProps->gasPedal * (100 - pLayer->accelOffVol)) + pLayer->accelOffVol;
                    targetVol /= 100;
                }
            }
        }
        targetVol /= 10;

        if (targetVol > pEngine->vol[layerNum] + pLayer->maxVolChangeUp) {
            pEngine->vol[layerNum] += pLayer->maxVolChangeUp;
        } else {
            if (pEngine->vol[layerNum] - pLayer->maxVolChangeDown > targetVol) {
                pEngine->vol[layerNum] -= pLayer->maxVolChangeDown;
            } else {
                pEngine->vol[layerNum] = targetVol;
            }
        }
        if (pEngine->vol[layerNum] < 0) {
            pEngine->vol[layerNum] = 0;
        } else {
            if (pEngine->vol[layerNum] > 100) {
                pEngine->vol[layerNum] = 100;
            }
        }
        if (targetPitch < 250) {
            targetPitch = 250;
        }
        if (targetPitch > pEngine->pitch[layerNum] + pLayer->maxPitchChangeUp) {
            pEngine->pitch[layerNum] += pLayer->maxPitchChangeUp;
        } else {
            if (pEngine->pitch[layerNum] - pLayer->maxPitchChangeDown > targetPitch) {
                pEngine->pitch[layerNum] -= pLayer->maxPitchChangeDown;
            } else {
                pEngine->pitch[layerNum] = targetPitch;
            }
        }
        pEngine->props = *pEngineProps;

        if (pLayer->damageThisLayer) {
            if (pEngineProps->damage > 0.75f) {
                if (flicker == 0) {
                    pEngine->vol[layerNum] = 0;
                }
            }
        }

        SndOverrideVol(pEngine->sourceNum[layerNum], pEngine->vol[layerNum]);
        SndSetPitch(pEngine->sourceNum[layerNum], pEngine->pitch[layerNum] * 256 / 22050);

        if (pLayer->bIsPutt) {
            s32 puttRate;

            if (pEngineProps->rpm < pLayer->puttMaxRevs) {
                if (pEngineProps->rpm >= 0.0f) {
                    puttRate = (int) (pEngineProps->rpm * 255.0f) / pLayer->puttMaxRevs;
                } else {
                    puttRate = (int) (pEngineProps->rpm * -255.0f) / pLayer->puttMaxRevs;
                }
            } else {
                puttRate = 255;
            }

            SndSetPuttRate(pEngine->sourceNum[layerNum], (u8) puttRate, pLayer->puttRange);
        }
    }

    return 0;
}

/*
================
SoundDestroyEngine

Ends the sounds of an engine
================
*/
void SoundDestroyEngine(s32 engineNum)
{
    sSoundEngine *pEngine;
    s32 layerNum;
    sSoundEngineClass *pEngineVar = &gSoundEngineVar;

    pEngine = &pEngineVar->engine[engineNum];

    pEngine->Allocated = 0;
    for (layerNum = 0; layerNum < 4; layerNum++) {
        SndStop(pEngine->sourceNum[layerNum]);
        SndDestroySource(pEngine->sourceNum[layerNum], SND_DESTROY_NOW);
        pEngine->sourceNum[layerNum] = -1;
    }

    SndReleaseMasterSource(pEngine->masterSource);
    pEngine->masterSource = -1;
}

/*
================
SwapBytesSnd

Swaps two bytes
================
*/
void SwapBytesSnd(u8 *pBytes, u8 b0, u8 b1)
{
    u8 temp;

    temp = pBytes[b0];
    pBytes[b0] = pBytes[b1];
    pBytes[b1] = temp;
}

/*
================
EndianFixU32Snd

Has nothing to do on this machine
================
*/
u32 EndianFixU32Snd(u32 value)
{
    return value;
}

/*
================
SoundLoadEngines

Loads the three models with val 0, otherwise the one of the first engine again
================
*/
void SoundLoadEngines(s32 val)
{
    u8 path[64];
    sFMFile *pFile = NULL;

    strcpy(path, "XGRA\\Sounds\\SndEngXG.dat");

    if (val == 0) {
        FMOpen(&pFile, path, FM_PERMISSION_READ_ONLY);
        FMRead(pFile, &gSoundEngineVar, 3 * sizeof(sSoundEngineModel));
        FMClose(&pFile);
    } else {
        if (gSoundEngineVar.engine[0].pModel) {
            PCFileLoadData(path, gSoundEngineVar.engine[0].pModel, sizeof(sSoundEngineModel));
        }
    }
}

/*
================
SoundSaveEngines

Saves the model of the first engine
================
*/
void SoundSaveEngines(s32 val)
{
    u8 path[64];

    strcpy(path, "XGRA\\Sounds\\SndEngXG.sav");

    if (gSoundEngineVar.engine[0].pModel) {
        PCFileSaveData(path, gSoundEngineVar.engine[0].pModel, sizeof(sSoundEngineModel));
    }
}

/*
================
ScriptFnSndFeckSound

Plays a sound of the menus
================
*/
void ScriptFnSndFeckSound(sScriptParameters *pParams)
{
    SoundFeckSound(pParams->uParameters.scInt[0]);
}

/*
================
SoundFeckSound

Plays a sound of the menus, only one in each frame. In a race only while a menu is open
================
*/
void SoundFeckSound(s32 soundNum)
{
    s32 source;
    s32 sound = -1;

    if (gbFeckSoundPlayingThisFrame) {
        return;
    }
    gbFeckSoundPlayingThisFrame = true;

    if (gGameVar.gameState == GAME_STATE_RACE && gFeckLibVar.currentMenu < 2) {
        return;
    }

    switch (soundNum) {
    case 0:
    case 1:
        sound = 5;
        break;
    case 2:
        sound = 6;
        break;
    case 3:
        sound = 3;
        break;
    case 4:
        sound = 7;
        break;
    case 5:
        sound = 0;
        break;
    case 6:
        sound = 2;
        break;
    case 7:
        sound = 1;
        break;
    }

    if (sound != -1) {
        source = SndCreateSource(1, sound);
        SndPlay(source, 2);
        SndDestroySource(source, SND_DESTROY_AT_END);
    }
}

/*
================
EnterMikes2DMode

Clears the matrices for drawing on the screen. Returns the depth at which one unit is one pixel
================
*/
float EnterMikes2DMode(void)
{
    float pixelZ;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    pixelZ = XGetInteger(X_INTEGER_WIDTH) / 2 / tanf(XGetFloat(X_FLOAT_FOV) / 2.0f * ONE_DEGREE);
    b2DModeOldZTest = XIsEnabled(X_DEPTH_TEST);

    XDisable(X_DEPTH_TEST);

    return pixelZ;
}

/*
================
ExitMikes2DMode

Restores what EnterMikes2DMode has changed
================
*/
void ExitMikes2DMode(void)
{
    XMatrixMode(X_MODEL);
    XPopMatrix();
    XMatrixMode(X_VIEW);
    XPopMatrix();
    if (b2DModeOldZTest) {
        XEnable(X_DEPTH_TEST);
    }
}

/*
================
DrawEngineGraphs

Draws the graphs of an engine's layer, and lets the second pad change them. Without the menu for that it writes the gear and the revs
================
*/
int DrawEngineGraphs(void)
{
    f32 z;
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;
    s32 debugSpeed;

    if (pG->bMenuActive && pG->menuMode == 8) {
        gDrawEngineGraphs = 1;
    } else {
        gDrawEngineGraphs = 0;
    }

    if (gDrawEngineGraphs) {
        char buffer[32];
        f32 volVerts[32];
        f32 pitchVerts[32];
        u8 volColours[32];
        u8 pitchColours[32];
        s32 increment;
        sSoundEngineClass *pEngineClass = &gSoundEngineVar;
        sSoundEngineLayer *pLayer = &pEngineClass->model[0].layer[gEngineEditorLayerNum];
        s32 n;
        u8 volAxesColours[16] = {
            0, 0, 0, 255,
            0, 0, 0, 255,
            0, 0, 0, 255,
            0, 0, 0, 255
        };
        f32 volAxesVerts[16] = { 0.0f, -50.0f, 0.0f, 0.0f, 0.0f, -150.0f, 0.0f, 0.0f, 160.0f, -150.0f, 0.0f, 0.0f, 160.0f, -150.0f };
        u8 pitchAxesColours[16] = {
            0, 0, 0, 255,
            0, 0, 0, 255,
            0, 0, 0, 255,
            0, 0, 0, 255
        };
        f32 pitchAxesVerts[16] = { 0.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 160.0f, 0.0f, 0.0f, 0.0f, 160.0f };
        u8 byteArray[8] = { 1, 0, 0, 0, 0, 0, 0, 0 };

        z = EnterMikes2DMode();

        pitchAxesVerts[2] = z;
        pitchAxesVerts[6] = z;
        pitchAxesVerts[10] = z;

        volAxesVerts[2] = z;
        volAxesVerts[6] = z;
        volAxesVerts[10] = z;

        // the volume's graph begins at (0, -150) and the pitch's at (0, 0)
        for (n = 0; n < 8; n++) {
            volVerts[n * 4] = pLayer->volPointRevs[n / 2] * (pLayer->bVolIsSpeedGraph > 0 ? 0.3f : 0.02f) + 0.0f;
            volVerts[n * 4 + 1] = n % 2 ? pLayer->volPointVol[n / 2] + -150.0f : -150.0f;
            volVerts[n * 4 + 2] = z;
            volVerts[n * 4 + 3] = 0.0f;

            pitchVerts[n * 4] = pLayer->pitchPointRevs[n / 2] * (pLayer->bPitchIsSpeedGraph > 0 ? 0.3f : 0.02f) + 0.0f;
            pitchVerts[n * 4 + 1] = n % 2 ? pLayer->pitchPointPitch[n / 2] * 0.005f + 0.0f : 0.0f;
            pitchVerts[n * 4 + 2] = z;
            pitchVerts[n * 4 + 3] = 0.0f;

            pitchColours[n * 4] = 0;
            pitchColours[n * 4 + 1] = 255;
            pitchColours[n * 4 + 2] = 0;
            pitchColours[n * 4 + 3] = 125;

            volColours[n * 4] = 255;
            volColours[n * 4 + 1] = 0;
            volColours[n * 4 + 2] = 0;
            volColours[n * 4 + 3] = 125;
        }

        if (gEngineEditorGraphPoint >= 4) {
            volColours[(gEngineEditorGraphPoint - 4) * 8 + 6] = 255;
        } else {
            pitchColours[gEngineEditorGraphPoint * 8 + 6] = 255;
        }

        XSetTexture(0, NULL);
        XEdgeFlagPointer((s8 *) byteArray, 1);

        XVertexPointer(volVerts, 16);
        XColorPointer(volColours, 4);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 8);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);

        XSetTexture(0, NULL);
        XEdgeFlagPointer((s8 *) byteArray, 1);

        XVertexPointer(pitchVerts, 16);
        XColorPointer(pitchColours, 4);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 8);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);

        XColorPointer(volAxesColours, 4);
        XVertexPointer(volAxesVerts, 16);

        XDrawArrays(X_LINE_STRIP, 0, 4);

        XColorPointer(NULL, 0);
        XVertexPointer(NULL, 0);

        XColorPointer(pitchAxesColours, 4);
        XVertexPointer(pitchAxesVerts, 16);

        XDrawArrays(X_LINE_STRIP, 0, 4);

        XColorPointer(NULL, 0);
        XVertexPointer(NULL, 0);

        ExitMikes2DMode();

        debugSpeed = (int) pEngineClass->engine[0].props.speed;
        if (gEngineEditorGraphPoint >= 4) {
            sprintf(buffer, "Vol   Graph point: %2d %s %d , Vol:   %d Speed %d", gEngineEditorGraphPoint - 4,
                    pLayer->bVolIsSpeedGraph ? "Speed: " : "Revs: ", pLayer->volPointRevs[gEngineEditorGraphPoint - 4],
                    pLayer->volPointVol[gEngineEditorGraphPoint - 4], debugSpeed);
        } else {
            sprintf(buffer, "Pitch Graph point: %2d %s %d , Pitch: %d Speed %d", gEngineEditorGraphPoint,
                    pLayer->bPitchIsSpeedGraph ? "Speed: " : "Revs: ", pLayer->pitchPointRevs[gEngineEditorGraphPoint],
                    pLayer->pitchPointPitch[gEngineEditorGraphPoint], debugSpeed);
        }

        XDisable(X_DEPTH_TEST);
        FontSetDefaults();
        FontSetResidentFont(0);
        FontSetBox(0, 0, 512, 512);
        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
        FontSetColour(0x7FFFFFFF);
        FontSetZoom(0.5f);
        FontPrint(0.0f, 420.0f, true, buffer);

        if (InputPadIsButtonHeld(1, PAD_CROSS)) {
            increment = 30;
        } else {
            increment = 1;
        }

        if (InputPadIsButtonHit(1, PAD_R1)) {
            gEngineEditorGraphPoint++;
        } else {
            if (InputPadIsButtonHit(1, PAD_L1)) {
                gEngineEditorGraphPoint--;
            }
        }
        if (gEngineEditorGraphPoint < 0) {
            gEngineEditorGraphPoint = 7;
        }
        if (gEngineEditorGraphPoint >= 8) {
            gEngineEditorGraphPoint = 0;
        }

        if (gEngineEditorGraphPoint >= 4) {
            if (InputPadIsButtonHeld(1, PAD_DPAD_UP)) {
                if (pLayer->volPointVol[gEngineEditorGraphPoint - 4] < 100) {
                    pLayer->volPointVol[gEngineEditorGraphPoint - 4]++;
                }
            } else {
                if (InputPadIsButtonHeld(1, PAD_DPAD_DOWN)) {
                    if (pLayer->volPointVol[gEngineEditorGraphPoint - 4] > 0) {
                        pLayer->volPointVol[gEngineEditorGraphPoint - 4]--;
                    }
                } else {
                    if (InputPadIsButtonHeld(1, PAD_DPAD_LEFT)) {
                        if (pLayer->volPointRevs[gEngineEditorGraphPoint - 4] > 0) {
                            pLayer->volPointRevs[gEngineEditorGraphPoint - 4] -= increment;
                        }
                    } else {
                        if (InputPadIsButtonHeld(1, PAD_DPAD_RIGHT)) {
                            pLayer->volPointRevs[gEngineEditorGraphPoint - 4] += increment;
                        }
                    }
                }
            }
        } else {
            if (InputPadIsButtonHeld(1, PAD_DPAD_UP)) {
                if (pLayer->pitchPointPitch[gEngineEditorGraphPoint] <= 99999) {
                    pLayer->pitchPointPitch[gEngineEditorGraphPoint] += (increment - 1) * 8 + increment;
                }
            } else {
                if (InputPadIsButtonHeld(1, PAD_DPAD_DOWN)) {
                    if (pLayer->pitchPointPitch[gEngineEditorGraphPoint] >= 1001) {
                        pLayer->pitchPointPitch[gEngineEditorGraphPoint] -= (increment - 1) * 8 + increment;
                    }
                } else {
                    if (InputPadIsButtonHeld(1, PAD_DPAD_LEFT)) {
                        if (pLayer->pitchPointRevs[gEngineEditorGraphPoint] > 0) {
                            pLayer->pitchPointRevs[gEngineEditorGraphPoint] -= increment;
                        }
                    } else {
                        if (InputPadIsButtonHeld(1, PAD_DPAD_RIGHT)) {
                            pLayer->pitchPointRevs[gEngineEditorGraphPoint] += increment;
                        }
                    }
                }
            }
        }
        if (InputPadIsButtonHit(1, PAD_R2)) {
            gEngineEditorLayerNum++;
        } else {
            if (InputPadIsButtonHit(1, PAD_L2)) {
                gEngineEditorLayerNum--;
            }
        }
        if (gEngineEditorLayerNum < 0) {
            gEngineEditorLayerNum = 0;
        }
        if (gEngineEditorLayerNum >= 4) {
            gEngineEditorLayerNum = 3;
        }
    } else {
        char buffer[20];

        sprintf(buffer, "Gear %d, Revs: %0005d, Surface %d", gSoundEngineVar.engine[0].currentGear + 1,
                (int) gSoundEngineVar.engine[0].props.rpm, gCycleVar.cycle[0].physics.trackColType);
        FontSetDefaults();
        FontSetResidentFont(0);
        FontSetBox(0, 0, 512, 512);
        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
        FontSetColour(0x7FFFFFFF);
        FontSetZoom(0.5f);
        FontPrint(0.0f, 420.0f, true, buffer);
    }

    return 0;
}

/*
================
SoundBeginIntroFlyby

Plays the speech while the camera flies over the track: in the first race of an event that of the event, otherwise that of the
track
================
*/
void SoundBeginIntroFlyby(void)
{
    sSoundClass *pSoundVar = &gSoundVar;
    s32 introNum = -1;

    if (gGameVar.raceInfo.raceType == RACE_TYPE_CAREER && gScriptVar.pGameVarStruct->CurrentRace == 0) {
        switch (gScriptVar.pGameVarStruct->CurrentClass) {
        case 0:
            introNum = 26;
            break;
        case 1:
            switch (gScriptVar.pGameVarStruct->CurrentEvent) {
            case 0:
                introNum = 24;
                break;
            case 1:
                introNum = 22;
                break;
            case 2:
                introNum = 15;
                break;
            case 3:
                introNum = 14;
                break;
            case 4:
                introNum = 25;
                break;
            case 5:
                introNum = 17;
                break;
            }
            break;
        case 2:
            switch (gScriptVar.pGameVarStruct->CurrentEvent) {
            case 0:
                introNum = 19;
                break;
            case 1:
                introNum = 20;
                break;
            case 2:
                introNum = 21;
                break;
            case 3:
                introNum = 23;
                break;
            }
            break;
        case 3:
            switch (gScriptVar.pGameVarStruct->CurrentEvent) {
            case 0:
                introNum = 18;
                break;
            case 1:
                introNum = 27;
                break;
            case 2:
                introNum = 28;
                break;
            }
            break;
        case 4:
            introNum = 16;
            break;
        }
    } else {
        introNum = (gGameVar.raceInfo.levelNo - 1) / 2;
    }

    if (introNum != -1) {
        SndCreateSourceWithNumPointer(15, introNum, &pSoundVar->flyBySource);
        SndSetPitch(pSoundVar->flyBySource, 260);
        SndPlay(pSoundVar->flyBySource, 0);
        SndDestroySource(pSoundVar->flyBySource, SND_DESTROY_AT_END);
    }
}

/*
================
SoundEndIntroFlyBy

Stops that speech
================
*/
void SoundEndIntroFlyBy(void)
{
    sSoundClass *pSoundVar = &gSoundVar;

    if (pSoundVar->flyBySource != -1) {
        SndStop(pSoundVar->flyBySource);
        SndDestroySource(pSoundVar->flyBySource, SND_DESTROY_NOW);
        pSoundVar->flyBySource = -1;
    }
}

/*
================
SoundBikeComputerQueueSource

Plays a sound after the one that the bike's computer is saying, or instead of it
================
*/
void SoundBikeComputerQueueSource(s32 source, s32 bCutOffPrevious)
{
    sSoundClass *pSound = &gSoundVar;

    if (pSound->bikeComputerSource == -1) {
        SndPlay(source, 0);
    } else {
        SndQueueNextSource(pSound->bikeComputerSource, source);
        SndSetSourceHolder(pSound->bikeComputerSource, NULL);
        if (bCutOffPrevious) {
            SndStop(pSound->bikeComputerSource);
        }
    }

    SndSetSourceHolder(source, &pSound->bikeComputerSource);
    pSound->bikeComputerSource = source;
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundBikeComputerSay

Lets the bike's computer say something. With several players only what bSayEvenInMultiplayer allows
================
*/
void SoundBikeComputerSay(s32 phrase, s32 bCutOffPrevious, s32 bSayEvenInMultiplayer)
{
    if (!gGameVar.bIsReplay) {
        if (gGameVar.raceInfo.numHumanPlayers == 1 || bSayEvenInMultiplayer) {
            s32 source = SndCreateSource(4, phrase);

            SoundBikeComputerQueueSource(source, bCutOffPrevious);
        }
    }
}

/*
================
SoundHudSecondaryActivateBeep

The beep for a secondary weapon that is ready
================
*/
void SoundHudSecondaryActivateBeep(void)
{
    s32 source;

    if (!gGameVar.bIsReplay) {
        source = SndCreateSource(21, 3);
        SndPlay(source, 0);
        SndDestroySource(source, SND_DESTROY_AT_END);
    }
}

/*
================
SoundHudDeathstrikeActivateBeep

The two sounds for the deathstrike, one after the other
================
*/
void SoundHudDeathstrikeActivateBeep(void)
{
    s32 source;
    s32 source2;

    if (!gGameVar.bIsReplay) {
        source = SndCreateSource(21, 7);
        source2 = SndCreateSource(21, 8);
        SndQueueNextSource(source, source2);
        SndDestroySource(source, SND_DESTROY_AT_END);
        SndDestroySource(source2, SND_DESTROY_AT_END);
        SndPlay(source, 0);
    }
}

/*
================
SoundStopMusic

Stops the music. With bBlock it waits until that is done
================
*/
void SoundStopMusic(s32 bBlock)
{
    sSoundClass *pSoundVar = &gSoundVar;

    if (pSoundVar->gameMusicSource != -1) {
        SndStop(pSoundVar->gameMusicSource);
        SndDestroySource(pSoundVar->gameMusicSource, SND_DESTROY_NOW);
        pSoundVar->gameMusicTrackNo = -1;
        pSoundVar->gameMusicSource = -1;
    }
    if (bBlock) {
        SndUpdate(1);
    }
}

/*
================
SoundBikeLanding

The bump of a bike that has been in the air for a while
================
*/
void SoundBikeLanding(sPhysics *pPhysics)
{
    if (pPhysics->airbourneTickCount > 24) {
        s32 source;
        s32 landingVol = pPhysics->speed * (225.0f * gPhysicsVar.physicsMPHScale) * 0.5f;

        if (landingVol > 100) {
            landingVol = 100;
        }
        if (landingVol >= 30) {
            source = SndCreateSource(17, 5);
            SndSet3Dprops(source, &pPhysics->basePos, NULL);
            SndPlay(source, 0);
            SndDestroySource(source, SND_DESTROY_AT_END);
        }
    }
}

/*
================
SoundWeaponCannonSetup

Starts the sound of a cannon that turns
================
*/
void SoundWeaponCannonSetup(sWeapon *pWeap)
{
    s32 soundNum;

    if (pWeap->sfxHandle1 != -1) {
        SndStop(pWeap->sfxHandle1);
        SndDestroySource(pWeap->sfxHandle1, SND_DESTROY_NOW);
        pWeap->sfxHandle1 = -1;
    }

    switch (pWeap->type) {
    case 0:
        soundNum = 24;
        break;
    case 1:
        soundNum = 25;
        break;
    case 2:
        soundNum = 26;
        break;
    }

    pWeap->sfxHandle1 = SndCreateSource(3, soundNum);
    SndSetSourceMaster(pWeap->sfxHandle1, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(pWeap->sfxHandle1, 0);
}

/*
================
SoundWeaponCannonFire

A shot of a cannon
================
*/
void SoundWeaponCannonFire(sWeapon *pWeap)
{
    s32 cannonFireSource;

    cannonFireSource = SndCreateSource(3, 21);
    SndSetSourceMaster(cannonFireSource, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(cannonFireSource, 0);
    SndDestroySource(cannonFireSource, SND_DESTROY_AT_END);

    SoundDoubleQuadSweetener(pWeap);
}

/*
================
SoundWeaponBulletHit

A shot of a cannon hits something
================
*/
void SoundWeaponBulletHit(sVec3 *pPos)
{
    s32 source;

    source = SndCreateSource(19, 8);
    SndSet3Dprops(source, pPos, NULL);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponCannonTerminate

The sound of a cannon that runs down
================
*/
void SoundWeaponCannonTerminate(sWeapon *pWeap)
{
    s32 soundNum;
    s32 source;

    if (pWeap->sfxHandle1 != -1) {
        SndStop(pWeap->sfxHandle1);
        SndDestroySource(pWeap->sfxHandle1, SND_DESTROY_NOW);
        pWeap->sfxHandle1 = -1;
    }

    switch (pWeap->type) {
    case 0:
        soundNum = 3;
        break;
    case 1:
        soundNum = 4;
        break;
    case 2:
        soundNum = 5;
        break;
    }

    source = SndCreateSource(3, soundNum);
    SndSetSourceMaster(source, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponEnergySetup

Starts the sound of an energy weapon
================
*/
void SoundWeaponEnergySetup(sWeapon *pWeap)
{
    s32 soundNum;

    if (pWeap->sfxHandle1 != -1) {
        SndStop(pWeap->sfxHandle1);
        SndDestroySource(pWeap->sfxHandle1, SND_DESTROY_NOW);
        pWeap->sfxHandle1 = -1;
    }

    switch (pWeap->type) {
    case 12:
        soundNum = 27;
        break;
    case 13:
        soundNum = 28;
        break;
    case 14:
        soundNum = 29;
        break;
    }

    pWeap->sfxHandle1 = SndCreateSource(3, soundNum);
    SndSetSourceMaster(pWeap->sfxHandle1, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(pWeap->sfxHandle1, 0);
}

/*
================
SoundWeaponEnergyFire

A shot of an energy weapon
================
*/
void SoundWeaponEnergyFire(sWeapon *pWeap)
{
    s32 energyFireSource;

    energyFireSource = SndCreateSource(3, 37);
    SndSetSourceMaster(energyFireSource, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(energyFireSource, 0);
    SndDestroySource(energyFireSource, SND_DESTROY_AT_END);

    SoundDoubleQuadSweetener(pWeap);
}

/*
================
SoundWeaponEnergyBulletHit

A shot of an energy weapon hits something
================
*/
void SoundWeaponEnergyBulletHit(sVec3 *pPos)
{
    s32 source;

    source = SndCreateSource(19, 9);
    SndSet3Dprops(source, pPos, NULL);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponEnergyTerminate

The sound of an energy weapon that runs down
================
*/
void SoundWeaponEnergyTerminate(sWeapon *pWeap)
{
    s32 soundNum;
    s32 source;

    if (pWeap->sfxHandle1 != -1) {
        SndStop(pWeap->sfxHandle1);
        SndDestroySource(pWeap->sfxHandle1, SND_DESTROY_NOW);
        pWeap->sfxHandle1 = -1;
    }

    switch (pWeap->type) {
    case 12:
        soundNum = 6;
        break;
    case 13:
        soundNum = 7;
        break;
    case 14:
        soundNum = 8;
        break;
    }

    source = SndCreateSource(3, soundNum);
    SndSetSourceMaster(source, gCycleVar.cycle[pWeap->owner].sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponSetupElectrical

Starts the sound of an electrical weapon
================
*/
void SoundWeaponSetupElectrical(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }

    pWeapon->sfxHandle1 = SndCreateSource(3, 30);
    SndSetSourceMaster(pWeapon->sfxHandle1, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle1, 0);
}

/*
================
SoundWeaponTerminateElectrical

Ends its sounds
================
*/
void SoundWeaponTerminateElectrical(sWeapon *pWeapon)
{
    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }
}

/*
================
SoundWeaponElectricalZap

The beam has found a target
================
*/
void SoundWeaponElectricalZap(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle2 == -1) {
        pWeapon->sfxHandle2 = SndCreateSource(3, 2);
        SndSetSourceMaster(pWeapon->sfxHandle2, pCycle->sfxMasterSource);
        SndPlay(pWeapon->sfxHandle2, 0);
        SoundDoubleQuadSweetener(pWeapon);
    }
}

/*
================
SoundWeaponElectricalZapEnd

The beam has lost its target
================
*/
void SoundWeaponElectricalZapEnd(sWeapon *pWeapon)
{
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }
}

/*
================
SoundWeaponSetupRapier

Starts the sound of the rapiers
================
*/
void SoundWeaponSetupRapier(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }

    pWeapon->sfxHandle1 = SndCreateSource(3, 23);
    SndSetSourceMaster(pWeapon->sfxHandle1, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle1, 0);
}

/*
================
SoundWeaponTerminateRapier

Ends it with another sound
================
*/
void SoundWeaponTerminateRapier(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    u32 source;

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    source = SndCreateSource(3, 1);
    SndSetSourceMaster(source, pCycle->sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponRapierCut

A rapier begins to cut something
================
*/
void SoundWeaponRapierCut(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    pWeapon->sfxHandle2 = SndCreateSource(3, 22);
    SndSetSourceMaster(pWeapon->sfxHandle2, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle2, 0);
}

/*
================
SoundWeaponRapierCutEnd

It no longer does
================
*/
void SoundWeaponRapierCutEnd(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    SndCreateSourceWithNumPointer(3, 0, &pWeapon->sfxHandle2);
    SndSetSourceMaster(pWeapon->sfxHandle2, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle2, 0);
    SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponSetupLeech

Starts the sound of the leech
================
*/
void SoundWeaponSetupLeech(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }

    pWeapon->sfxHandle1 = SndCreateSource(3, 34);
    SndSetSourceMaster(pWeapon->sfxHandle1, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle1, 0);
}

/*
================
SoundWeaponTerminateLeech

Ends it with another sound
================
*/
void SoundWeaponTerminateLeech(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    u32 source;

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    source = SndCreateSource(3, 11);
    SndSetSourceMaster(source, pCycle->sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponLeechSuck

The leech has hold of a bike
================
*/
void SoundWeaponLeechSuck(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle2 == -1) {
        pWeapon->sfxHandle2 = SndCreateSource(3, 35);
        SndSetSourceMaster(pWeapon->sfxHandle2, pCycle->sfxMasterSource);
        SndPlay(pWeapon->sfxHandle2, 0);
    }
}

/*
================
SoundWeaponLeechSuckEnd

It has let go
================
*/
void SoundWeaponLeechSuckEnd(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    SndCreateSourceWithNumPointer(3, 12, &pWeapon->sfxHandle2);
    SndSetSourceMaster(pWeapon->sfxHandle2, pCycle->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle2, 0);
    SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponDeathStrikeFiring

The deathstrike has been fired, heard at the target
================
*/
void SoundWeaponDeathStrikeFiring(sWeapon *pWeapon)
{
    sCycle *pTarget = CycleGetCycle(pWeapon->target);

    pWeapon->sfxHandle1 = SndCreateSource(3, 14);
    SndSetSourceMaster(pWeapon->sfxHandle1, pTarget->sfxMasterSource);
    SndPlay(pWeapon->sfxHandle1, 0);
}

/*
================
SoundWeaponDeathStrikeStrikes

The deathstrike hits its target
================
*/
void SoundWeaponDeathStrikeStrikes(sWeapon *pWeapon)
{
    sCycle *pTarget = CycleGetCycle(pWeapon->target);
    s32 source;

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    source = SndCreateSource(3, 9);
    SndSetSourceMaster(source, pTarget->sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponSubSetupRocket

Starts the sound of a rocket. Those of the first launcher have two sounds in turn
================
*/
void SoundWeaponSubSetupRocket(sWeaponSub *pSub)
{
    static s32 sFireLeftRight = 0;
    s32 soundNum;

    switch (((sWeapon *) pSub->pOwner)->type) {
    case 3:
        if (sFireLeftRight == 0) {
            soundNum = 32;
        } else {
            soundNum = 43;
        }
        sFireLeftRight = !sFireLeftRight;
        break;
    default:
        soundNum = 33;
        break;
    }

    pSub->sfxHandle = SndCreateSource(3, soundNum);
    if (pSub->sfxHandle != -1) {
        SndSet3Dprops(pSub->sfxHandle, &pSub->pos, &pSub->vel);
        SndPlay(pSub->sfxHandle, 0);
    }
}

/*
================
SoundWeaponSubMoveRocket

Moves the sound along with the rocket
================
*/
void SoundWeaponSubMoveRocket(sWeaponSub *pSub)
{
    sVec3 vel;

    if (pSub->sfxHandle != -1) {
        Vec3_Sub(&vel, &pSub->pos, &pSub->posOld);
        SndSet3Dprops(pSub->sfxHandle, &pSub->pos, &vel);
    }
}

/*
================
SoundWeaponSubTerminateRocket

Ends the sound with an explosion
================
*/
void SoundWeaponSubTerminateRocket(sWeaponSub *pSub)
{
    if (pSub->sfxHandle != -1) {
        SndStop(pSub->sfxHandle);
        SndDestroySource(pSub->sfxHandle, SND_DESTROY_NOW);
        pSub->sfxHandle = -1;
    }

    SoundPlayExplosion(&pSub->pos);
}

/*
================
SoundItemSpeedUp

Starts the sound of more speed
================
*/
void SoundItemSpeedUp(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    pCycle->sfxItemSource = SndCreateSource(3, 31);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
}

/*
================
SoundItemSpeedUpEnd

Ends it with another sound
================
*/
void SoundItemSpeedUpEnd(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    SndCreateSourceWithNumPointer(3, 10, &pCycle->sfxItemSource);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
    SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_AT_END);
}

/*
================
SoundItemInvincibilityActivate

Starts the sound of invincibility
================
*/
void SoundItemInvincibilityActivate(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    pCycle->sfxItemSource = SndCreateSource(3, 36);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
}

/*
================
SoundItemInvincibleEnd

Ends it
================
*/
void SoundItemInvincibleEnd(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }
}

/*
================
SoundItemFullShield

A player has got a full shield
================
*/
void SoundItemFullShield(sCycle *pCycle)
{
    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        SndOneShotPlay(3, 19);
    }
}

/*
================
SoundItemFullWeapon

A player has got full energy for the weapons
================
*/
void SoundItemFullWeapon(sCycle *pCycle)
{
    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        SndOneShotPlay(3, 18);
    }
}

/*
================
SoundItemQuadForceActivate

Starts the sound of quad damage
================
*/
void SoundItemQuadForceActivate(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    pCycle->sfxItemSource = SndCreateSource(3, 41);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
}

/*
================
SoundItemQuadForceEnd

Ends it
================
*/
void SoundItemQuadForceEnd(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }
}

/*
================
SoundItemDoubleForceActivate

Starts the sound of double hit
================
*/
void SoundItemDoubleForceActivate(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    pCycle->sfxItemSource = SndCreateSource(3, 42);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
}

/*
================
SoundItemDoubleForceEnd

Ends it
================
*/
void SoundItemDoubleForceEnd(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }
}

/*
================
SoundDoubleQuadSweetener

Adds a sound to a shot with quad damage. A shot with double hit has none
================
*/
void SoundDoubleQuadSweetener(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);

    if (pCycle->items.secondaryActive) {
        s32 sound = -1;

        if (pCycle->items.secondaryHeld == ITEM_QUAD) {
            sound = 40;
        }

        if (sound != -1) {
            s32 source;

            source = SndCreateSource(3, sound);
            SndSetSourceMaster(source, pCycle->sfxMasterSource);
            SndPlay(source, 0);
            SndDestroySource(source, SND_DESTROY_AT_END);
        }
    }
}

/*
================
SoundSonicBoom

A bike breaks the sound barrier
================
*/
void SoundSonicBoom(u32 playerNum)
{
    sCycle *pCycle = CycleGetCycle(playerNum);
    s32 source;

    source = SndCreateSource(20, 2);
    SndSetSourceMaster(source, pCycle->sfxMasterSource);
    SndPlay(source, 0);
    SndDestroySource(source, SND_DESTROY_AT_END);
}

/*
================
SoundBikeExplosionFireball

Starts the sound of a burning bike
================
*/
void SoundBikeExplosionFireball(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    pCycle->sfxItemSource = SndCreateSource(18, 1);
    SndSetSourceMaster(pCycle->sfxItemSource, pCycle->sfxMasterSource);
    SndPlay(pCycle->sfxItemSource, 0);
}

/*
================
SoundBikeExplosionFireballEnd

Ends it
================
*/
void SoundBikeExplosionFireballEnd(sCycle *pCycle)
{
    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }
}

/*
================
SoundBikeExplosionBang

A bike explodes: from here on it has no sounds of its own
================
*/
void SoundBikeExplosionBang(sCycle *pCycle)
{
    s32 bang;

    if (pCycle->sfxItemSource != -1) {
        SndStop(pCycle->sfxItemSource);
        SndDestroySource(pCycle->sfxItemSource, SND_DESTROY_NOW);
        pCycle->sfxItemSource = -1;
    }

    bang = SndCreateSource(18, 4);
    SndSet3Dprops(bang, &pCycle->pos, NULL);
    SndPlay(bang, 0);
    SndDestroySource(bang, SND_DESTROY_AT_END);

    SoundPlayExplosion(&pCycle->pos);

    SoundKillCycle(pCycle);
}

/*
================
SoundBikePlayCollision

A bike hits something: one of three sounds by the strength. Not while it scrapes along a wall
================
*/
void SoundBikePlayCollision(sVec3 *pPos, f32 strength, sCycle *pCycle)
{
    s32 collisionSource;
    s32 vol;
    sPhysics *pPhysics = &pCycle->physics;

    if (pCycle->sfxScrapeSource == -1) {
        if (strength < 0.05f) {
            collisionSource = SndCreateSource(19, 4);
        } else if (strength < 0.1f) {
            collisionSource = SndCreateSource(19, 5);
        } else {
            collisionSource = SndCreateSource(19, 6);
        }

        vol = (s32) (pPhysics->speed * 50.0f) + 50;
        if (vol > 100) {
            vol = 100;
        }
        SndSet3Dprops(collisionSource, pPos, NULL);
        SndOverrideVol(collisionSource, vol);
        SndPlay(collisionSource, 0);
        SndDestroySource(collisionSource, SND_DESTROY_AT_END);
    }
}

/*
================
SoundWeaponTurretFire

A turret shoots
================
*/
void SoundWeaponTurretFire(sVec3 *pPos)
{
    s32 turretSource;

    turretSource = SndCreateSource(3, 38);
    SndSet3Dprops(turretSource, pPos, NULL);
    SndPlay(turretSource, 0);
    SndDestroySource(turretSource, SND_DESTROY_AT_END);
}

/*
================
SoundPlayExplosionGeneric

Plays up to two explosions at once. -1 is none
================
*/
void SoundPlayExplosionGeneric(sVec3 *pPos, s32 explosion1, s32 explosion2)
{
    s32 explosionSource;
    s32 explosionSource2;

    if (explosion1 != -1) {
        explosionSource = SndCreateSource(18, explosion1);
        SndSet3Dprops(explosionSource, pPos, NULL);
        SndPlay(explosionSource, 0);
        SndDestroySource(explosionSource, SND_DESTROY_AT_END);
    }
    if (explosion2 != -1) {
        explosionSource2 = SndCreateSource(18, explosion2);
        SndSet3Dprops(explosionSource2, pPos, NULL);
        SndPlay(explosionSource2, 0);
        SndDestroySource(explosionSource2, SND_DESTROY_AT_END);
    }
}

/*
================
SoundPlayExplosion

An explosion
================
*/
void SoundPlayExplosion(sVec3 *pPos)
{
    SoundPlayExplosionGeneric(pPos, 2, 3);
}

/*
================
SoundPlayExplosionMortar

A bomb explodes
================
*/
void SoundPlayExplosionMortar(sVec3 *pPos)
{
    SoundPlayExplosionGeneric(pPos, 8, 6);
}

/*
================
SoundPlayExplosionMines

A mine explodes
================
*/
void SoundPlayExplosionMines(sVec3 *pPos)
{
    SoundPlayExplosionGeneric(pPos, 5, 7);
}

/*
================
SoundPlayExplosionAdBoard

An advertising board breaks
================
*/
void SoundPlayExplosionAdBoard(sVec3 *pPos)
{
    SoundPlayExplosionGeneric(pPos, 4, -1);
}

/*
================
SoundPlayPickup

A player has picked something up
================
*/
void SoundPlayPickup(sCycle *pCycle)
{
    if (!gGameVar.bIsReplay) {
        if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
            SndOneShotPlay(21, 2);
        }
    }
}

/*
================
SoundWeaponLaunchMine

A mine is dropped
================
*/
void SoundWeaponLaunchMine(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    s32 mineSource;

    mineSource = SndCreateSource(3, 39);
    SndSetSourceMaster(mineSource, pCycle->sfxMasterSource);
    SndPlay(mineSource, 0);
    SndDestroySource(mineSource, SND_DESTROY_AT_END);
}

/*
================
SoundWeaponSetupUsTheBomb

The bombs are fired
================
*/
void SoundWeaponSetupUsTheBomb(sWeapon *pWeapon)
{
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    s32 bombSource;

    bombSource = SndCreateSource(3, 13);
    SndSetSourceMaster(bombSource, pCycle->sfxMasterSource);
    SndPlay(bombSource, 0);
    SndDestroySource(bombSource, SND_DESTROY_AT_END);

    SoundDoubleQuadSweetener(pWeapon);
}

/*
================
SoundShieldHit

Something hits a shield
================
*/
void SoundShieldHit(sVec3 *pPos, sCycle *pCycle)
{
    sVec3 shieldHitPos;

    if (pCycle->sfxShieldHitLoop == -1) {
        shieldHitPos = *pPos;
        Vec3_MulMat(&shieldHitPos, &shieldHitPos, &pCycle->mat);
        Vec3_Add(&shieldHitPos, &shieldHitPos, &pCycle->pos);

        SndCreateSourceWithNumPointer(19, 7, &pCycle->sfxShieldHitLoop);
        SndSet3Dprops(pCycle->sfxShieldHitLoop, &shieldHitPos, &pCycle->physics.baseVel);
        SndPlay(pCycle->sfxShieldHitLoop, 0);
        SndDestroySource(pCycle->sfxShieldHitLoop, SND_DESTROY_AT_END);
    }
}

/*
================
SoundNoShieldHit

Empty in this release
================
*/
void SoundNoShieldHit(sCycle *pCycle)
{
}

/*
================
SoundInvincibleShieldHit

Something hits the shield of an invincible bike
================
*/
void SoundInvincibleShieldHit(sVec3 *pPos, sCycle *pCycle)
{
    sVec3 shieldHitPos;

    if (pCycle->sfxShieldHitLoop == -1) {
        shieldHitPos = *pPos;
        Vec3_MulMat(&shieldHitPos, &shieldHitPos, &pCycle->mat);
        pCycle->sfxShieldHitPos = shieldHitPos;
        Vec3_Add(&shieldHitPos, &shieldHitPos, &pCycle->pos);

        SndCreateSourceWithNumPointer(3, 10, &pCycle->sfxShieldHitLoop);
        SndSet3Dprops(pCycle->sfxShieldHitLoop, &shieldHitPos, &pCycle->physics.baseVel);
        SndPlay(pCycle->sfxShieldHitLoop, 0);
        SndDestroySource(pCycle->sfxShieldHitLoop, SND_DESTROY_AT_END);
    }
}

/*
================
SoundWeaponDetonateNuke

The nuke explodes
================
*/
void SoundWeaponDetonateNuke(sWeapon *pWeapon)
{
    SoundPlayExplosionGeneric(&pWeapon->pos, 0, 2);
}

/*
================
SoundNukeShockWaveUpdate

Moves the sound of the nuke's shock wave. The wave has got as far as weaponRadius * currentRadius
================
*/
void SoundNukeShockWaveUpdate(sWeapon *pWeapon, f32 weaponRadius, f32 currentRadius)
{
    s32 cam;
    f32 listenerDistanceSq;
    sVec3 thisListenerPos;
    sVec3 listenerPosMinusWeaponPos;
    sVec3 tempVec;

    if (pWeapon->sfxHandle1 == -1) {
        pWeapon->sfxHandle1 = SndCreateSource(18, 1);
        SndSet3Dprops(pWeapon->sfxHandle1, &pWeapon->pos, NULL);
        SndPlay(pWeapon->sfxHandle1, 0);
    }

    if (pWeapon->sfxHandle1 != -1) {
        // the listener nearest to the weapon
        thisListenerPos = *XG4CameraGetPos(0);
        Vec3_Sub(&tempVec, &thisListenerPos, &pWeapon->pos);
        listenerDistanceSq = Vec3_LenSquared(&tempVec);
        listenerPosMinusWeaponPos = tempVec;

        for (cam = 1; cam < XG4CameraGetNumActive(); cam++) {
            sVec3 thisListenerPos;
            f32 thisDistanceSq;

            thisListenerPos = *XG4CameraGetPos(cam);
            Vec3_Sub(&tempVec, &thisListenerPos, &pWeapon->pos);
            thisDistanceSq = Vec3_LenSquared(&tempVec);

            if (thisDistanceSq < listenerDistanceSq) {
                listenerDistanceSq = thisDistanceSq;
                listenerPosMinusWeaponPos = tempVec;
            }
        }

        // the sound comes from the point of the wave that is nearest to that listener
        Vec3_Normalise(&listenerPosMinusWeaponPos);
        tempVec = listenerPosMinusWeaponPos;
        Vec3_Scale(&tempVec, weaponRadius * currentRadius);
        Vec3_AddEq(&tempVec, &pWeapon->pos);
        SndSet3Dprops(pWeapon->sfxHandle1, &tempVec, &listenerPosMinusWeaponPos);
    }
}

/*
================
SoundNukeShockWaveTerm

Ends it
================
*/
void SoundNukeShockWaveTerm(sWeapon *pWeapon)
{
    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }
}

/*
================
Sound_nearestPtOBB

The point of a box that is nearest to pPt
================
*/
void Sound_nearestPtOBB(sVec3 *pNearest, sVec3 *pPt, sColOBBWithRadius *pBox)
{
    sVec3 v;
    f32 xdist;
    f32 ydist;
    f32 zdist;

    Vec3_Sub(&v, pPt, &pBox->pos);

    xdist = Vec3_Dot(&v, (sVec3 *) &pBox->axes.Xx);
    ydist = Vec3_Dot(&v, (sVec3 *) &pBox->axes.Yx);
    zdist = Vec3_Dot(&v, (sVec3 *) &pBox->axes.Zx);

    if (xdist > pBox->h.x) {
        xdist = pBox->h.x;
    } else {
        if (-pBox->h.x > xdist) {
            xdist = -pBox->h.x;
        }
    }
    if (ydist > pBox->h.y) {
        ydist = pBox->h.y;
    } else {
        if (-pBox->h.y > ydist) {
            ydist = -pBox->h.y;
        }
    }
    if (zdist > pBox->h.z) {
        zdist = pBox->h.z;
    } else {
        if (-pBox->h.z > zdist) {
            zdist = -pBox->h.z;
        }
    }

    *pNearest = pBox->pos;
    Vec3_ScaleAdd(pNearest, (sVec3 *) &pBox->axes.Xx, xdist);
    Vec3_ScaleAdd(pNearest, (sVec3 *) &pBox->axes.Yx, ydist);
    Vec3_ScaleAdd(pNearest, (sVec3 *) &pBox->axes.Zx, zdist);
}

/*
================
Sound_distPtOBB

How far a point is from a box: below 0 inside it
================
*/
f32 Sound_distPtOBB(sVec3 *pPt, sColOBBWithRadius *pBox)
{
    sVec3 v;
    f32 xdist;
    f32 ydist;
    f32 zdist;

    Vec3_Sub(&v, pPt, &pBox->pos);

    xdist = Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Xx)) - pBox->h.x;
    ydist = Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Yx)) - pBox->h.y;
    zdist = Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Zx)) - pBox->h.z;

    if (xdist > ydist) {
        if (xdist > zdist) {
            return xdist;
        } else {
            return zdist;
        }
    }

    if (ydist > zdist) {
        return ydist;
    } else {
        return zdist;
    }
}

/*
================
Sound_distPtSphere

How far a point is from a sphere: below 0 inside it
================
*/
f32 Sound_distPtSphere(sVec3 *pPt, sColSphereWithSquaredRadius *pSphere)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pSphere->pos);

    return Vec3_Len(&v) - pSphere->r;
}

/*
================
SoundPreTriggerUpdate

Clears what the triggers add up, and works out how much the cameras move for those that depend on it
================
*/
void SoundPreTriggerUpdate(void)
{
    s32 cam;
    sSoundClass *pSound = &gSoundVar;

    pSound->tempReverbLevel = 0;
    pSound->tempAmbTrigSpeedMultiplier = 0.0f;
    pSound->tempMutingFactor = 0;

    for (cam = 0; cam < XG4CameraGetNumActive(); cam++) {
        f32 thisCamSpeedMul;

        thisCamSpeedMul = Vec3_LenSquared(XG4CameraGetVelocity(cam)) * 2.0f;
        if (thisCamSpeedMul > 1.0f) {
            thisCamSpeedMul = 1.0f;
        }
        if (thisCamSpeedMul < 0.0f) {
            thisCamSpeedMul = 0.0f;
        }
        pSound->tempAmbTrigSpeedMultiplier += thisCamSpeedMul;
    }

    if (XG4CameraGetNumActive()) {
        pSound->tempAmbTrigSpeedMultiplier /= XG4CameraGetNumActive();
    }
}

/*
================
SoundPostTriggerUpdate

Sets the reverb that the triggers have added up
================
*/
void SoundPostTriggerUpdate(void)
{
    sSoundClass *pSound = &gSoundVar;

    pSound->tempReverbLevel /= XG4CameraGetNumActive();
    pSound->tempMutingFactor /= XG4CameraGetNumActive();

    if (pSound->tempMutingFactor > 100) {
        pSound->tempMutingFactor = 100;
    }
    if (pSound->tempReverbLevel > 100) {
        pSound->tempReverbLevel = 100;
    }
    SndSetListenerReverbLevel(0, pSound->tempReverbLevel);
}

/*
================
Sound_QuickCullInside

Whether a point can be in a trigger
================
*/
s32 Sound_QuickCullInside(sVec3 *pPt, sTrigger *pTrig)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pTrig->childBox.pos);

    // BUG: how far the point is isn't compared with anything, so a trigger is never sorted out
    switch (pTrig->childShape) {
    case SPHERE:
        return 1;
    case BOX:
        return 1;
    }

    return 0;
}

/*
================
SoundProcessTrigger

Updates a trigger with a sound, reverb or silence: full in the inner shape, rising between the outer shape and the inner one
================
*/
void SoundProcessTrigger(sTrigger *pTrig)
{
    sSoundClass *pSound = &gSoundVar;
    s32 cam;

    // only triggers with a second shape make a sound
    if (!pTrig->child) {
        return;
    }

    for (cam = 0; cam < XG4CameraGetNumActive(); cam++) {
        s32 quickCull = 0;
        sVec3 listenerPos;

        Vec3_Copy(&listenerPos, XG4CameraGetPos(cam));

        quickCull = Sound_QuickCullInside(&listenerPos, pTrig);

        if (pTrig->aud.Reverb || pTrig->aud.Type == ST_MUTE) {
            f32 distToReverbTrigger = 0.0f;

            if (quickCull) {
                // BUG: the types are the wrong way round: shape belongs to box and sphere, childShape to childBox and childSphere
                switch (pTrig->shape) {
                case BOX:
                    distToReverbTrigger = Sound_distPtOBB(&listenerPos, &pTrig->childBox);
                    break;
                case SPHERE:
                    distToReverbTrigger = Sound_distPtSphere(&listenerPos, &pTrig->childSphere);
                    break;
                }

                if (distToReverbTrigger < 0.0f) {
                    f32 distToSubTrigger = 0.0f;

                    switch (pTrig->childShape) {
                    case BOX:
                        distToSubTrigger = Sound_distPtOBB(&listenerPos, &pTrig->box);
                        break;
                    case SPHERE:
                        distToSubTrigger = Sound_distPtSphere(&listenerPos, &pTrig->sphere);
                        break;
                    }

                    if (distToSubTrigger < 0.0f) {
                        if (pTrig->aud.Reverb) {
                            pSound->tempReverbLevel += pTrig->aud.Vol;
                        } else {
                            pSound->tempMutingFactor += 100 - pTrig->aud.Vol;
                        }
                    } else {
                        s32 rampValue = 0;

                        // between the two shapes it rises evenly
                        if (pTrig->aud.Reverb) {
                            rampValue = pTrig->aud.Vol * (distToReverbTrigger / (distToReverbTrigger - distToSubTrigger));
                            pSound->tempReverbLevel += rampValue;
                        } else {
                            rampValue = (100 - pTrig->aud.Vol) * (distToReverbTrigger / (distToReverbTrigger - distToSubTrigger));
                            pSound->tempMutingFactor += rampValue;
                        }
                    }
                }
            }
        } else {
            f32 distToTrigger = 0.0f;

            if (quickCull) {
                switch (pTrig->childShape) {
                case BOX:
                    distToTrigger = Sound_distPtOBB(&listenerPos, &pTrig->childBox);
                    break;
                case SPHERE:
                    distToTrigger = Sound_distPtSphere(&listenerPos, &pTrig->childSphere);
                    break;
                }
            } else {
                distToTrigger = 10.0f;
            }

            if (distToTrigger < 0.0f) {
                u8 bStarting = 0;

                if (pTrig->aud.Type == ST_OSP) {
                    pTrig->aud.volMultiplier = pSound->tempAmbTrigSpeedMultiplier;
                } else {
                    pTrig->aud.volMultiplier = 1.0f;
                }

                if (!(pTrig->aud.flags & (1 << cam))) {
                    pTrig->aud.flags |= 1 << cam;
                }

                if (pTrig->aud.SourceNum == -1) {
                    if (pTrig->aud.Bank == -1 && pTrig->aud.Sound == -1) {
                        continue;
                    }

                    SndCreateSourceWithNumPointer(pTrig->aud.Bank, pTrig->aud.Sound, &pTrig->aud.SourceNum);
                    if (pTrig->shape == SPHERE && pTrig->aud.PointSource && pTrig->aud.Is3D) {
                        SndOverride3DdistanceSettings(pTrig->aud.SourceNum, pTrig->childSphere.r);
                    }

                    bStarting = 1;

                    if (pTrig->aud.SourceNum == -1) {
                        continue;
                    }
                }

                if (pTrig->aud.Is3D) {
                    s32 level = 0;

                    level = pTrig->aud.Vol * pTrig->aud.volMultiplier;
                    if (bStarting && pTrig->aud.PointSource) {
                        SndSet3Dprops(pTrig->aud.SourceNum, &pTrig->sphere.pos, NULL);
                    }
                    SndOverrideVol(pTrig->aud.SourceNum, level);
                    if (!pTrig->aud.PointSource) {
                        if (pTrig->shape == BOX) {
                            sVec3 nearPoint;

                            Sound_nearestPtOBB(&nearPoint, &listenerPos, &pTrig->box);
                            SndSet3Dprops(pTrig->aud.SourceNum, &nearPoint, NULL);
                        }
                    }
                } else {
                    f32 distToSubTrigger = 0.0f;
                    s32 level = 0;

                    switch (pTrig->shape) {
                    case BOX:
                        distToSubTrigger = Sound_distPtOBB(&listenerPos, &pTrig->box);
                        break;
                    case SPHERE:
                        distToSubTrigger = Sound_distPtSphere(&listenerPos, &pTrig->sphere);
                        break;
                    }

                    if (distToSubTrigger > 0.0f) {
                        level = (u8) (pTrig->aud.Vol * (distToTrigger / (distToTrigger - distToSubTrigger)));
                    } else {
                        level = pTrig->aud.Vol;
                    }
                    level *= pTrig->aud.volMultiplier;
                    SndOverrideVol(pTrig->aud.SourceNum, level);
                }

                if (bStarting) {
                    SndPlay(pTrig->aud.SourceNum, 0);
                }
            } else {
                if (pTrig->aud.flags & (1 << cam)) {
                    pTrig->aud.flags &= ~(1 << cam);
                }
                if (pTrig->aud.flags == 0 && pTrig->aud.SourceNum != -1) {
                    SndStop(pTrig->aud.SourceNum);
                    SndDestroySource(pTrig->aud.SourceNum, SND_DESTROY_NOW);
                    pTrig->aud.SourceNum = -1;
                }
            }
        }
    }
}

/*
================
SoundTriggerTerm

Ends the sound of a trigger
================
*/
void SoundTriggerTerm(sTrigger *pTrig)
{
    if (pTrig->aud.SourceNum != -1) {
        SndStop(pTrig->aud.SourceNum);
        SndDestroySource(pTrig->aud.SourceNum, SND_DESTROY_NOW);
        pTrig->aud.SourceNum = -1;
        pTrig->aud.flags = 0;
    }
}

/*
================
SoundSetLevels

Sets the volumes of the groups from the options, the triggers and the sound barrier: group 0 is the music
================
*/
void SoundSetLevels(u8 bNoListener)
{
    f32 sfxLevel;
    f32 musicLevel;
    s32 dolbyStereo = 2;

    sfxLevel = gScriptVar.pGameVarStruct->SfxVolTemp;
    musicLevel = gScriptVar.pGameVarStruct->MusicVolTemp;
    musicLevel *= 10.0f;
    sfxLevel *= 10.0f;

    if (gScriptVar.pGameVarStruct->SpeakerTemp != 0) {
        if (gScriptVar.pGameVarStruct->SpeakerTemp == 1) {
            dolbyStereo = 0;
        }
    }

    if (dolbyStereo & 2) {
        SndSetMode(2);
    } else {
        SndSetMode(dolbyStereo);
    }

    if (gGameVar.gameState == GAME_STATE_RACEFLYBY) {
        gSoundVar.tempMutingFactor += 50;
        if (gSoundVar.tempMutingFactor > 100) {
            gSoundVar.tempMutingFactor = 100;
        }
    } else if (gGameVar.gameState == GAME_STATE_COUNTDOWN && gGameVar.gameTimeMS < 1500) {
        gSoundVar.tempMutingFactor = (1500 - gGameVar.gameTimeMS) / 15;
    }

    {
        s32 groupNum;
        s32 soundLevel[5];

        soundLevel[0] = musicLevel;
        soundLevel[1] = sfxLevel;
        soundLevel[2] = sfxLevel;
        soundLevel[3] = sfxLevel;
        soundLevel[4] = sfxLevel;

        if (!bNoListener) {
            s32 cameraNum;
            s32 sosModifier[2];

            // breaking the sound barrier silences the world for a moment
            for (cameraNum = 0; cameraNum < gXG4CameraVar.numActive; cameraNum++) {
                sSoundbarrierClass *pSoundbarrierVars = &gSoundbarrierVar;
                sSoundbarrierControl *pControl = &pSoundbarrierVars->control[cameraNum];
                u32 activeTime;

                activeTime = gGameVar.gameTimeMS - pControl->time;
                sosModifier[cameraNum] = 100;

                switch (pControl->mode) {
                case 1:
                    if (activeTime < 350) {
                        sosModifier[cameraNum] = (100 - activeTime / 15) * 100;
                    } else {
                        sosModifier[cameraNum] = 0;
                    }
                    break;
                case 2:
                    sosModifier[cameraNum] = 0;
                    break;
                case 3:
                    sosModifier[cameraNum] = 100 * 100;
                    break;
                default:
                    sosModifier[cameraNum] *= 100;
                    break;
                }

                sosModifier[cameraNum] /= 100;
                if (sosModifier[cameraNum] < 0) {
                    sosModifier[cameraNum] = 0;
                }
                if (sosModifier[cameraNum] > 100) {
                    sosModifier[cameraNum] = 100;
                }
            }

            soundLevel[2] *= sosModifier[0] * (100 - gSoundVar.tempMutingFactor);
            soundLevel[2] /= 10000;
            soundLevel[3] *= sosModifier[0] * (100 - gSoundVar.tempMutingFactor);
            soundLevel[3] /= 10000;
        }

        for (groupNum = 0; groupNum < 5; groupNum++) {
            SndSetGroupVol(groupNum, soundLevel[groupNum]);
        }
    }
}

/*
================
ScriptFnSoundSetLevels

Empty in this release
================
*/
void ScriptFnSoundSetLevels(sScriptParameters *pParams)
{
}
