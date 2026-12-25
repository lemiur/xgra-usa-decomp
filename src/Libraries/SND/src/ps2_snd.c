// ps2_snd.c -- sound: sends commands to the program on the I/O processor that plays the sounds

#include "common.h"

static s32 SndInitRPC(void);
static void SndInitDMA(void);

u8 gRetFlags = 0;                            // 1: banks are being loaded, 2: SndLoadBank has just asked for one
s32 gIRXWait = 0;
static SndDmaDataStruct gCommandData[2];
static u32 pDmaData[4];
// what comes back: a byte for each source and master source, and a flag for the banks
static u8 gSndSourcesFreed[SND_MAX_SOURCES + SND_MAX_MASTERS + 1];
static u8 gSndMasterSources[SND_MAX_MASTERS];
static s32 gbUseBufferTwo;
static sceSifClientData gClientData;
u32 gSndSourceAllocated[SND_MAX_SOURCES];    // the address of the owner's variable (SndSetSourceHolder), and flags in the four highest bits
sSndCuebank gSndCueBanks[3];
f32 gSndGlobalDopplerFactor;

/*
================
SndDoWork

Does nothing
================
*/
void SndDoWork(void)
{
    return;
}

/*
================
SndInit

Starts the sound: finds the program on the I/O processor, and forgets all sources and banks
================
*/
void SndInit(void)
{
    s32 n;

    SndInitRPC();
    SndInitDMA();

    gbUseBufferTwo = false;

    for (n = 0; n < SND_MAX_SOURCES; n++) {
        gSndSourceAllocated[n] = 0;
        gSndSourcesFreed[n] = 0;
    }

    for (n = SND_MAX_SOURCES; n < SND_MAX_SOURCES + SND_MAX_MASTERS; n++) {
        gSndSourcesFreed[n] = 0;
    }

    gSndSourcesFreed[SND_MAX_SOURCES + SND_MAX_MASTERS] = 0;

    for (n = 0; n < 3; n++) {
        gSndCueBanks[n].bankNo = -1;
        gSndCueBanks[n].pCueLookup = NULL;
    }

    gSndGlobalDopplerFactor = 1.0f;

    sceSifCallRpc(&gClientData, SND_RPC_INIT, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
================
SndTerm

Ends the sound
================
*/
void SndTerm(void)
{
    sceSifCallRpc(&gClientData, SND_RPC_TERM, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
================
SndResetVols

Sets the volumes back
================
*/
void SndResetVols(void)
{
    sceSifCallRpc(&gClientData, SND_RPC_RESET_VOLS, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
================
SndInitRPC

Connects to the program on the I/O processor, and waits until it is there
================
*/
static s32 SndInitRPC(void)
{
    sceSifInitRpc(0);

    while (1) {
        if (sceSifBindRpc(&gClientData, 0x12345, 0) < 0) {
            return -1;
        }

        if (gClientData.serve) {
            break;
        }
    }

    return 0;
}

/*
================
SndInitDMA

Empties the buffer of commands
================
*/
static void SndInitDMA(void)
{
    gCommandData[0].gCmndPointer = 0;
    gCommandData[0].gpRPCArgBufferPos = 0;
}

/*
================
SndUpdateBegin

Does nothing
================
*/
void SndUpdateBegin(void)
{
    return;
}

/*
================
SndKickTheIOP

Sends the commands of one buffer to the I/O processor, and goes on with the other. With block it waits for
the call before to end and for this one; without, it tries again next time
================
*/
void SndKickTheIOP(u8 block)
{
    s32 n;

    if (block) {
        while (sceSifCheckStatRpc(&gClientData.rpcd)) {
        }
    }

    if (!sceSifCheckStatRpc(&gClientData.rpcd)) {
        gIRXWait = 0;

        // what the last call sent back: sources that came to their end
        for (n = 0; n < SND_MAX_SOURCES; n++) {
            if (gSndSourcesFreed[n] & 1) {
                if (gSndSourceAllocated[n] & SND_SOURCE_HOLDER) {
                    *(s32 *) (gSndSourceAllocated[n] & SND_SOURCE_HOLDER) = -1;
                }

                gSndSourceAllocated[n] = 0;
                gSndSourcesFreed[n] = 0;
            }
        }

        for (n = SND_MAX_SOURCES; n < SND_MAX_SOURCES + SND_MAX_MASTERS; n++) {
            if (gSndSourcesFreed[n] & 1) {
                gSndMasterSources[n - SND_MAX_SOURCES] = 0;
                gSndSourcesFreed[n] = 0;
            }
        }

        if (gRetFlags & 2) {
            gRetFlags = 1;
        } else {
            gRetFlags = 0;
        }

        gRetFlags |= gSndSourcesFreed[SND_MAX_SOURCES + SND_MAX_MASTERS];

        gCommandData[gbUseBufferTwo].gCmndBuffer[gCommandData[gbUseBufferTwo].gCmndPointer++] = 0;

        FlushCache(WRITEBACK_DCACHE);

        pDmaData[0] = (u32) &gCommandData[gbUseBufferTwo];

        sceSifCallRpc(&gClientData, SND_RPC_COMMANDS, block == false, pDmaData, 16, gSndSourcesFreed, SND_MAX_SOURCES + SND_MAX_MASTERS, NULL, NULL);

        gbUseBufferTwo ^= 1;

        gCommandData[gbUseBufferTwo].gCmndPointer = 0;
        gCommandData[gbUseBufferTwo].gpRPCArgBufferPos = 0;

        // SndDestroySource has marked these: they are free as soon as the commands are out
        for (n = 0; n < SND_MAX_SOURCES; n++) {
            if (gSndSourceAllocated[n] & SND_SOURCE_FREE_WHEN_SENT) {
                if (gSndSourceAllocated[n] & SND_SOURCE_HOLDER) {
                    *(s32 *) (gSndSourceAllocated[n] & SND_SOURCE_HOLDER) = -1;
                }

                gSndSourceAllocated[n] = 0;
            }
        }
    } else {
        if (gIRXWait == 5) {
            printf("\nRPC Waiting - THAT MEANS THE IOP IS NOT RESPONDING!\n\n");
            printf("Have you rebuilt the IRX?  Are you Sure?  Is your fileserver \n");
            printf("root directory set to x:\\dvd (or similar)? Really?\n\n");
            gIRXWait++;
        } else {
            gIRXWait++;
        }
    }
}

/*
================
SndUpdate

Sends the commands of this frame. With block it waits until they are done
================
*/
void SndUpdate(u8 block)
{
    SndKickTheIOP(block);
}

/*
================
SndAreAllBanksLoaded

Whether all banks that were asked for have been loaded
================
*/
bool SndAreAllBanksLoaded(void)
{
    return gRetFlags == 0;
}

/*
================
SndLoadBank

Loads a bank of sounds. With block it waits for it. Like all functions here that send a command it returns -1 when the buffers are full: they
hold 512 commands and 16 KB for their arguments
================
*/
s32 SndLoadBank(u8 bankID, u8 block)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_LOAD_BANK);
    SndPushArgu8(bankID);
    SndPushArgu8(block);

    if (block) {
        SndKickTheIOP(true);
    } else {
        gRetFlags |= 2;
    }

    return 0;
}

/*
================
SndUnloadBank

Frees a bank
================
*/
s32 SndUnloadBank(u8 bankId)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_UNLOAD_BANK);
    SndPushArgu8(bankId);

    return 0;
}

/*
================
SndSetRoot

Sets the folder of the banks
================
*/
s32 SndSetRoot(char *pathString)
{
    u8 n = 0;

    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_ROOT);
    SndPushArgu8(strlen(pathString));

    for (; n < strlen(pathString); n++) {
        SndPushArgu8(pathString[n]);
    }

    return 0;
}

/*
================
SndSetBaseStreamNum

Sets the number of the first stream
================
*/
s32 SndSetBaseStreamNum(s32 num)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_BASE_STREAM_NUM);
    SndPushArgs32(num);

    return 0;
}

/*
================
SndSetSourceMaster

Ties a source to a master source, whose place and speed it takes
================
*/
s32 SndSetSourceMaster(s32 source, s32 masterSource)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_SOURCE_MASTER);
    SndPushArgu8(source);
    SndPushArgs32(masterSource);

    return 0;
}

/*
================
SndCreateMasterSource

Makes a master source. Returns its number, or -1 if there is none left
================
*/
s32 SndCreateMasterSource(void)
{
    s32 n;

    if (SND_BUFFER_FULL()) {
        return -1;
    }

    for (n = 0; n < SND_MAX_MASTERS; n++) {
        if (!gSndMasterSources[n]) {
            break;
        }
    }

    if (n == SND_MAX_MASTERS) {
        printf("Ran out of master sources - increase the numbers in the array!\n");
        return -1;
    }

    gSndMasterSources[n] = 1;

    SndPushCommand(SND_CMD_CREATE_MASTER_SOURCE);
    SndPushArgs32(n);

    return n;
}

/*
================
SndReleaseMasterSource

Gives a master source back
================
*/
s32 SndReleaseMasterSource(s32 masterSourceNum)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_RELEASE_MASTER_SOURCE);
    SndPushArgs32(masterSourceNum);

    return 0;
}

/*
================
SndSetMasterProps

Sets the place and the speed of a master source
================
*/
s32 SndSetMasterProps(s32 masterSourceNum, sVec3 *pPos, sVec3 *pVel)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_MASTER_PROPS);
    SndPushArgs32(masterSourceNum);
    SndPushArgf321000(pPos->x);
    SndPushArgf321000(pPos->y);
    SndPushArgf321000(pPos->z);
    SndPushArgf321000(pVel->x * gSndGlobalDopplerFactor);
    SndPushArgf321000(pVel->y * gSndGlobalDopplerFactor);
    SndPushArgf321000(pVel->z * gSndGlobalDopplerFactor);

    return 0;
}

/*
================
SndSetBankNamePrefix

Sets what the names of the banks start with
================
*/
s32 SndSetBankNamePrefix(char *prefix)
{
    u8 n = 0;

    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_BANK_NAME_PREFIX);
    SndPushArgu8(strlen(prefix));

    for (; n < strlen(prefix); n++) {
        SndPushArgu8(prefix[n]);
    }

    return 0;
}

/*
================
SndUnloadFlaggedBanks

Frees the banks that SndFlagBankForUnload has marked
================
*/
s32 SndUnloadFlaggedBanks(void)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_UNLOAD_FLAGGED_BANKS);

    return 0;
}

/*
================
SndFlagBankForUnload

Marks a bank to be freed
================
*/
s32 SndFlagBankForUnload(u8 bankId)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_FLAG_BANK_FOR_UNLOAD);
    SndPushArgu8(bankId);

    return 0;
}

/*
================
SndRegisterCueBank

Sets the list that gives a sound of the bank for each cue
================
*/
s32 SndRegisterCueBank(s32 bank, s32 cueBank, s16 *pCuelist, s32 numCues)
{
    sSndCuebank *pCueBank = &gSndCueBanks[cueBank];

    pCueBank->bankNo = bank;
    pCueBank->pCueLookup = pCuelist;

    return 0;
}

/*
================
SndUnregisterCueBank

Takes that list away
================
*/
s32 SndUnregisterCueBank(s32 cueBank)
{
    sSndCuebank *pCueBank = &gSndCueBanks[cueBank];

    pCueBank->bankNo = -1;
    pCueBank->pCueLookup = NULL;

    return 0;
}

/*
================
SndCreateSoundCueSource

Makes a source for a cue. Returns its number, or -1 if there is none
================
*/
s32 SndCreateSoundCueSource(s32 cueBank, s32 cue)
{
    sSndCuebank *pCueBank = &gSndCueBanks[cueBank];

    if (pCueBank->bankNo == -1) {
        return -1;
    }

    if (pCueBank->pCueLookup[cue] == -1) {
        return -1;
    }

    return SndCreateSource(pCueBank->bankNo, pCueBank->pCueLookup[cue]);
}

/*
================
SndSetNumListeners

Sets how many listeners there are, one for each camera
================
*/
s32 SndSetNumListeners(u8 numListeners)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_NUM_LISTENERS);
    SndPushArgu8(numListeners);

    return 0;
}

/*
================
SndSetListenerPos

Sets where a listener is
================
*/
s32 SndSetListenerPos(s32 listenerNum, sVec3 *pPos)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_LISTENER_POS);
    SndPushArgs32(listenerNum);
    SndPushArgf321000(pPos->x);
    SndPushArgf321000(pPos->y);
    SndPushArgf321000(pPos->z);

    return 0;
}

/*
================
SndSetListenerMat

Sets how a listener is turned
================
*/
s32 SndSetListenerMat(s32 listenerNum, sMat33 *pMat)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_LISTENER_MAT);
    SndPushArgs32(listenerNum);
    SndPushArgf321000(pMat->Xx);
    SndPushArgf321000(pMat->Xy);
    SndPushArgf321000(pMat->Xz);
    SndPushArgf321000(pMat->Yx);
    SndPushArgf321000(pMat->Yy);
    SndPushArgf321000(pMat->Yz);
    SndPushArgf321000(pMat->Zx);
    SndPushArgf321000(pMat->Zy);
    SndPushArgf321000(pMat->Zz);

    return 0;
}

/*
================
SndSetListenerVel

Sets the speed of a listener, for the Doppler effect
================
*/
s32 SndSetListenerVel(s32 listenerNum, sVec3 *pVel)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_LISTENER_VEL);
    SndPushArgs32(listenerNum);
    SndPushArgf321000(pVel->x * gSndGlobalDopplerFactor);
    SndPushArgf321000(pVel->y * gSndGlobalDopplerFactor);
    SndPushArgf321000(pVel->z * gSndGlobalDopplerFactor);

    return 0;
}

/*
================
SndSetGlobalDopplerFactor

Sets how strong the Doppler effect is. 1 is normal
================
*/
s32 SndSetGlobalDopplerFactor(f32 factor)
{
    gSndGlobalDopplerFactor = factor;

    return 0;
}

/*
================
SndCreateSource

Makes a source, which can play one sound of a bank. Returns its number, or -1 if there is none
================
*/
s32 SndCreateSource(u8 bank, s32 sound)
{
    return SndCreateSourceWithNumPointer(bank, sound, NULL);
}

/*
================
SndCreateSourceWithNumPointer

The same, and *pSourceHolder gets the number too. It is set to -1 when the source ends
================
*/
s32 SndCreateSourceWithNumPointer(u8 bank, s32 sound, s32 *pSourceHolder)
{
    s32 n;

    if (SND_BUFFER_FULL()) {
        return -1;
    }

    for (n = 0; n < SND_MAX_SOURCES; n++) {
        if (!gSndSourceAllocated[n]) {
            break;
        }
    }

    if (n == SND_MAX_SOURCES) {
        n = -1;
    } else {
        SndPushCommand(SND_CMD_CREATE_SOURCE);
        SndPushArgu8(n);
        SndPushArgu8(bank);
        SndPushArgs32(sound);

        gSndSourceAllocated[n] |= SND_SOURCE_TAKEN;
    }

    // BUG: without a free source n is -1 here, and the word in front of the table is changed
    if (pSourceHolder) {
        gSndSourceAllocated[n] |= (u32) pSourceHolder;
        *pSourceHolder = n;
    }

    return n;
}

/*
================
SndDestroySource

Ends a source. doItNow: 1 gives it free at once, 0 as soon as this command is sent, 2 when the I/O processor reports its end
================
*/
s32 SndDestroySource(s32 source, u8 doItNow)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    if (gSndSourceAllocated[source] & SND_SOURCE_FREE_WHEN_REPORTED) {
        if (doItNow < 2) {
            doItNow = 2;
            gSndSourceAllocated[source] &= ~SND_SOURCE_HOLDER;
        }
    }

    if (doItNow == 1) {
        if (gSndSourceAllocated[source] & SND_SOURCE_HOLDER) {
            *(s32 *) (gSndSourceAllocated[source] & SND_SOURCE_HOLDER) = -1;
        }

        gSndSourceAllocated[source] = 0;
    } else if (doItNow == 2) {
        gSndSourceAllocated[source] |= SND_SOURCE_FREE_WHEN_REPORTED;
    } else {
        gSndSourceAllocated[source] |= SND_SOURCE_FREE_WHEN_SENT;
    }

    SndPushCommand(SND_CMD_DESTROY_SOURCE);
    SndPushArgu8(source);
    SndPushArgu8(doItNow);

    return 0;
}

/*
================
SndQueueNextSource

Has a source start when another one ends
================
*/
s32 SndQueueNextSource(s32 thisSource, s32 nextSource)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_QUEUE_NEXT_SOURCE);
    SndPushArgu8(thisSource);
    SndPushArgu8(nextSource);

    return 0;
}

/*
================
SndSetGroupPitch

Sets the pitch of a group of sounds
================
*/
s32 SndSetGroupPitch(s32 group, u8 pitch)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_GROUP_PITCH);
    SndPushArgu8(group);
    SndPushArgu8(pitch);

    return 0;
}

/*
================
SndSetGroupVol

Sets the volume of a group of sounds
================
*/
s32 SndSetGroupVol(s32 group, s32 vol)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_GROUP_VOL);
    SndPushArgu8(group);
    SndPushArgu8(vol);

    return 0;
}

/*
================
SndSetMode

Sets the output, such as stereo
================
*/
s32 SndSetMode(u8 mode)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_MODE);
    SndPushArgu8(mode);

    return 0;
}

/*
================
SndSetBankPriority

Does nothing in this version
================
*/
s32 SndSetBankPriority(u8 numBanks, u8 *bankIDs)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    return 0;
}

/*
================
SndPlay

Starts the sound of a source
================
*/
s32 SndPlay(s32 source, u8 force)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_PLAY);
    SndPushArgu8(source);
    SndPushArgu8(force);

    return 0;
}

/*
================
SndStop

Stops the sound of a source
================
*/
s32 SndStop(s32 source)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_STOP);
    SndPushArgu8(source);

    return 0;
}

/*
================
SndStopAll

Stops all sounds, and waits until that is done
================
*/
void SndStopAll(void)
{
    if (SND_BUFFER_FULL()) {
        return;
    }

    SndPushCommand(SND_CMD_STOP_ALL);
    SndUpdate(true);
}

/*
================
SndSetSourceHolder

Sets the variable that is set to -1 when the source ends. NULL takes it away
================
*/
s32 SndSetSourceHolder(s32 source, s32 *pSourceHolder)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    if (!gSndSourceAllocated[source]) {
        return -1;
    }

    if (pSourceHolder) {
        if (gSndSourceAllocated[source] & SND_SOURCE_HOLDER) {
            printf("\n\nSndSetSourceHolder: It is very dangerous to reset a sourceholder pointer, so this has been refused\n");
            printf("If you really REALLY want to do this, prove it by calling SndSetSourceHolder(source,NULL); first.\n\n\n");
            return -1;
        }

        gSndSourceAllocated[source] |= (u32) pSourceHolder;
    } else {
        gSndSourceAllocated[source] &= ~SND_SOURCE_HOLDER;
    }

    return 0;
}

/*
================
SndRewind

Does nothing in this version
================
*/
s32 SndRewind(s32 source)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    return 0;
}

/*
================
SndSet3Dprops

Sets the place and the speed of a source
================
*/
s32 SndSet3Dprops(s32 source, sVec3 *pPos, sVec3 *pVel)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_3D_PROPS);
    SndPushArgu8(source);

    if (pPos) {
        SndPushArgf321000(pPos->x);
        SndPushArgf321000(pPos->y);
        SndPushArgf321000(pPos->z);
    } else {
        SndPushArgf321000(0.0f);
        SndPushArgf321000(0.0f);
        SndPushArgf321000(0.0f);
    }

    if (pVel) {
        SndPushArgf321000(pVel->x * gSndGlobalDopplerFactor);
        SndPushArgf321000(pVel->y * gSndGlobalDopplerFactor);
        SndPushArgf321000(pVel->z * gSndGlobalDopplerFactor);
    } else {
        SndPushArgf321000(0.0f);
        SndPushArgf321000(0.0f);
        SndPushArgf321000(0.0f);
    }

    return 0;
}

/*
================
SndOverride3DdistanceSettings

Sets how far away a source can be heard
================
*/
s32 SndOverride3DdistanceSettings(s32 source, s32 maxDist)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_OVERRIDE_3D_DISTANCE_SETTINGS);
    SndPushArgs32(source);
    SndPushArgs32(maxDist);

    return 0;
}

/*
================
SndSetSourceReverbLevel

Sets the echo of a source
================
*/
s32 SndSetSourceReverbLevel(s32 source, s32 level)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_SOURCE_REVERB_LEVEL);
    SndPushArgu8(source);
    SndPushArgs32(level);

    return 0;
}

/*
================
SndSetListenerReverbLevel

Sets the echo for a listener
================
*/
s32 SndSetListenerReverbLevel(s32 listener, s32 level)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    if (listener == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_LISTENER_REVERB_LEVEL);
    SndPushArgs32(listener);
    SndPushArgs32(level);

    return 0;
}

/*
================
SndOverrideVol

Sets the volume of a source, in place of that from its bank
================
*/
s32 SndOverrideVol(s32 source, u8 vol)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_OVERRIDE_VOL);
    SndPushArgu8(source);
    SndPushArgu8(vol);

    return 0;
}

/*
================
SndOverridePan

Sets how far left or right a source is
================
*/
s32 SndOverridePan(s32 source, s32 pan)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_OVERRIDE_PAN);
    SndPushArgu8(source);
    SndPushArgs32(pan);

    return 0;
}

/*
================
SndSetPuttRate

Sets the putts of an engine: their rate, and the silence between them
================
*/
s32 SndSetPuttRate(s32 source, u8 rate, u32 silence)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_PUTT_RATE);
    SndPushArgu8(source);
    SndPushArgu8(rate);
    SndPushArgu32(silence);

    return 0;
}

/*
================
SndOverrideFreq

Sets the frequency of a source, in place of that from its bank
================
*/
s32 SndOverrideFreq(s32 source, u32 freq)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_OVERRIDE_FREQ);
    SndPushArgu8(source);
    SndPushArgu32(freq);

    return 0;
}

/*
================
SndSetPitch

Sets the pitch of a source. 256 is normal
================
*/
s32 SndSetPitch(s32 source, s32 pitch)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_SET_PITCH);
    SndPushArgu8(source);
    SndPushArgs32(pitch);

    return 0;
}

/*
================
SndPauseSource

Pauses a source
================
*/
s32 SndPauseSource(s32 source)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_PAUSE_SOURCE);
    SndPushArgu8(source);

    return 0;
}

/*
================
SndUnpauseSource

Lets a source go on
================
*/
s32 SndUnpauseSource(s32 source)
{
    if (SND_BUFFER_FULL() || source == -1) {
        return -1;
    }

    SndPushCommand(SND_CMD_UNPAUSE_SOURCE);
    SndPushArgu8(source);

    return 0;
}

/*
================
SndPauseAll

Pauses all sources
================
*/
s32 SndPauseAll(void)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_PAUSE_ALL);

    return 0;
}

/*
================
SndUnpauseAll

Lets all sources go on
================
*/
s32 SndUnpauseAll(void)
{
    if (SND_BUFFER_FULL()) {
        return -1;
    }

    SndPushCommand(SND_CMD_UNPAUSE_ALL);

    return 0;
}

/*
================
SndPushCommand

Adds a command to the buffer
================
*/
void SndPushCommand(u32 cmnd)
{
    gCommandData[gbUseBufferTwo].gCmndBuffer[gCommandData[gbUseBufferTwo].gCmndPointer] = cmnd;
    gCommandData[gbUseBufferTwo].gCmndPointer++;
}

/*
================
SndPushArgu32

Adds a word to the arguments
================
*/
void SndPushArgu32(u32 arg)
{
    // to the next word
    if (gCommandData[gbUseBufferTwo].gpRPCArgBufferPos & 3) {
        gCommandData[gbUseBufferTwo].gpRPCArgBufferPos = ((gCommandData[gbUseBufferTwo].gpRPCArgBufferPos >> 2) + 1) << 2;
    }

    *(u32 *) &gCommandData[gbUseBufferTwo].gRPCArgBuffer[gCommandData[gbUseBufferTwo].gpRPCArgBufferPos] = arg;
    gCommandData[gbUseBufferTwo].gpRPCArgBufferPos += 4;
}

/*
================
SndPushArgs32

Adds a word to the arguments
================
*/
void SndPushArgs32(s32 arg)
{
    // to the next word
    if (gCommandData[gbUseBufferTwo].gpRPCArgBufferPos & 3) {
        gCommandData[gbUseBufferTwo].gpRPCArgBufferPos = ((gCommandData[gbUseBufferTwo].gpRPCArgBufferPos >> 2) + 1) << 2;
    }

    *(s32 *) &gCommandData[gbUseBufferTwo].gRPCArgBuffer[gCommandData[gbUseBufferTwo].gpRPCArgBufferPos] = arg;
    gCommandData[gbUseBufferTwo].gpRPCArgBufferPos += 4;
}

/*
================
SndPushArgu8

Adds a byte to the arguments
================
*/
void SndPushArgu8(u8 arg)
{
    gCommandData[gbUseBufferTwo].gRPCArgBuffer[gCommandData[gbUseBufferTwo].gpRPCArgBufferPos] = arg;
    gCommandData[gbUseBufferTwo].gpRPCArgBufferPos++;
}

/*
================
SndPushArgf321000

Adds a float to the arguments, as a whole number that is a thousand times as large
================
*/
void SndPushArgf321000(f32 arg)
{
    s32 pushArg = arg * 1000.0f;

    // to the next word
    if (gCommandData[gbUseBufferTwo].gpRPCArgBufferPos & 3) {
        gCommandData[gbUseBufferTwo].gpRPCArgBufferPos = ((gCommandData[gbUseBufferTwo].gpRPCArgBufferPos >> 2) + 1) << 2;
    }

    *(s32 *) &gCommandData[gbUseBufferTwo].gRPCArgBuffer[gCommandData[gbUseBufferTwo].gpRPCArgBufferPos] = pushArg;
    gCommandData[gbUseBufferTwo].gpRPCArgBufferPos += 4;
}
