// memcard_ps2.c -- memory cards: a thread that checks, formats, saves and loads (PS2)

#include "common.h"

static bool MemCardThreadInit(void);
static bool MemCardThreadTerm(void);
static bool MemCardGetCommandResult(eMemCardResult *pResult);
static eMemCardResult MemCardResultDoDeleteFile(sMemCardFileData *pData, eMemCardResult *pResult);
static void MemCardCreateIconHeader(sceMcIconSys *pIcon, sceVu0IVECTOR *pBgColor, sceVu0FVECTOR *pLightDir,
        sceVu0FVECTOR *pLightCol, sceVu0FVECTOR *pAmbient, char *title, u32 bgTrans, u16 lineBreakPos);
static void CardMarkAllRefreshNeeded(void);
static bool MemCardCreateDirectoryASync(s32 slotNo, char *dirName);
static bool MemCardWriteFileASync(u32 card, char *fileName, u32 numBytes, u8 *pData, bool *result);
static bool MemCardExistsFileASync(u32 card, char *fileName, bool *result, bool *exists);
static bool MemCardEraseFileASync(u32 card, char *fileName, bool *result);
static bool MemCardThread(void);

sMemCardSaveIconRes *gpMemCardSaveIconRes = NULL;
u32 *gpMemCardMCRResource = NULL;
sMemCardClass gMemCardVar;
sMemCardThread gMemCardThreadVar;
sMemCardLoadSaveInfo gMemCardLoadSaveVar;
sceMcIconSys gMemCardIcon;

/*
================
MemCardInit

Starts the memory cards, and loads the icons that a save gets
================
*/
bool MemCardInit(void)
{
    bool bInited;

    bInited = false;

    gMemCardVar.bSaveWrongChecksum = false;

    CardMarkAllRefreshNeeded();

    switch (sceMcInit()) {
    case 0:
        DebugPrintf(0x80000000, "Memory Cards Initialised Ok\n");

        bInited = true;
        break;
    case -101:
        DebugPrintf(0x80000000, "Memory Cards Initialisation Failed\n");
        break;
    case -120:
        DebugPrintf(0x80000000, "Version of mcserv.irx is old\n");
        break;
    case -121:
        DebugPrintf(0x80000000, "Version of mcman.irx is old\n");
        break;
    }

    if (bInited) {
        bInited = MemCardThreadInit();
    }

    ResLoad("MCARD.MCD", (void **) &gpMemCardMCRResource, 0xFFFFFFFF);

    gpMemCardSaveIconRes = (sMemCardSaveIconRes *) *gpMemCardMCRResource;

    // the code that names the game's saves, European or American. The original sets it twice
    if (gMainVar.BasicTVMode == X_TV_MODE_PAL) {
        strcpy(gpMemCardSaveIconRes->productCode, "BESLES-51636");
        strcpy(gpMemCardSaveIconRes->productCode, "BESLES-51636");
    } else {
        strcpy(gpMemCardSaveIconRes->productCode, "BASLUS-20632");
        strcpy(gpMemCardSaveIconRes->productCode, "BASLUS-20632");
    }

    return bInited;
}

/*
================
MemCardTerm

Ends the memory cards
================
*/
void MemCardTerm(void)
{
    if (gpMemCardSaveIconRes) {
        ResFree((void **) &gpMemCardMCRResource);
    }

    MemCardThreadTerm();

    DebugPrintf(0x80000000, "Memory Card System Terminated\n");
}

/*
================
MemCardThreadInit

Forgets all commands. There is no thread any more: the commands are started and asked for from the game loop
================
*/
static bool MemCardThreadInit(void)
{
    gMemCardThreadVar._result = MEMCARD_RESULT_INVALID;
    gMemCardThreadVar._command = MEMCARD_COMMAND_INVALID;
    gMemCardThreadVar._param = -1;

    DebugPrintf(0x80000000, "Memory Card Thread Initialised\n");

    return true;
}

/*
================
MemCardThreadTerm

Does nothing but print a text
================
*/
static bool MemCardThreadTerm(void)
{
    DebugPrintf(0x80000000, "Memory Card Thread Terminated\n");

    return true;
}

/*
================
MemCardGenerateChecksum

The checksum of a save: all its words, combined with exclusive or
================
*/
static u32 MemCardGenerateChecksum(u32 *pData, u32 size)
{
    u32 i;
    u32 loop;
    u32 checkSum;

    checkSum = 0;

    loop = size >> 2;

    for (i = 0; i < loop; i++) {
        checkSum ^= *pData;

        pData++;
    }

    return checkSum;
}

/*
================
MemCardSendCommandAsync

Starts a command. MemCardGetResult says when it is done
================
*/
static bool MemCardSendCommandAsync(eMemCardCommand command, s32 param)
{
    bool result;

    gMemCardThreadVar._command = command;
    gMemCardThreadVar._param = param;

    result = MemCardThread();

    if (result == false) {
        return false;
    }

    return true;
}

/*
================
MemCardSendCommand

Runs a command, and waits for its result
================
*/
static eMemCardResult MemCardSendCommand(eMemCardCommand command, s32 param)
{
    eMemCardResult result;

    if (!MemCardSendCommandAsync(command, param)) {
        return MEMCARD_RESULT_BUSY;
    }

    for (;;) {
        if (MemCardGetCommandResult(&result)) {
            break;
        }
        sceGsSyncV(0);
    }

    return result;
}

/*
================
MemCardGetCommand

The command that is running, and its parameter
================
*/
static eMemCardCommand MemCardGetCommand(s32 *pParam)
{
    eMemCardCommand command;

    command = gMemCardThreadVar._command;
    *pParam = gMemCardThreadVar._param;

    return command;
}

/*
================
MemCardGetResult

Goes on with the command that is running. True when it is done
================
*/
bool MemCardGetResult(eMemCardResult *pResult)
{
    if (MemCardGetCommandResult(pResult)) {
        return true;
    }

    return false;
}

/*
================
MemCardGetState

Asks for the state of the card in slot param. With pResult it waits for the answer, otherwise it only starts. The next seven work in the
same way
================
*/
bool MemCardGetState(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_CHECK, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_CHECK, param);
    }

    return result;
}

/*
================
MemCardSaveExists

Asks whether a save exists. param is a pointer to a sMemCardFileData
================
*/
bool MemCardSaveExists(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_EXISTS, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_EXISTS, param);
    }

    return result;
}

/*
================
MemCardGetDirectory

Reads the list of the game's saves on the card in slot param
================
*/
bool MemCardGetDirectory(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_GETDIR, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_GETDIR, param);
    }

    return result;
}

/*
================
MemCardFormat

Formats the card in slot param
================
*/
bool MemCardFormat(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_FORMAT, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_FORMAT, param);
    }

    return result;
}

/*
================
MemCardUnFormat

Takes the format from the card in slot param
================
*/
bool MemCardUnFormat(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_UNFORMAT, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_UNFORMAT, param);
    }

    return result;
}

/*
================
MemCardFileDelete

Deletes a save. param is a pointer to a sMemCardFileData
================
*/
bool MemCardFileDelete(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_DELETE, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_DELETE, param);
    }

    return result;
}

/*
================
MemCardFileSave

Writes a save. param is a pointer to a sMemCardFileData
================
*/
bool MemCardFileSave(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_SAVE, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_SAVE, param);
    }

    return result;
}

/*
================
MemCardFileLoad

Reads a save. param is a pointer to a sMemCardFileData
================
*/
bool MemCardFileLoad(s32 param, eMemCardResult *pResult)
{
    bool result;

    if (pResult) {
        *pResult = MemCardSendCommand(MEMCARD_COMMAND_LOAD, param);
        return true;
    } else {
        result = MemCardSendCommandAsync(MEMCARD_COMMAND_LOAD, param);
    }

    return result;
}

/*
================
MemCardDoGetState

Starts MEMCARD_COMMAND_CHECK
================
*/
static bool MemCardDoGetState(s32 slotNo)
{
    if (sceMcGetInfo(slotNo, 0, &gMemCardVar.card[slotNo].type, &gMemCardVar.card[slotNo].free,
            &gMemCardVar.card[slotNo].formatted)) {
        DebugPrintf(0x80000000, "sceMcGetInfo() function failed to register\n");

        return false;
    }

    return true;
}

/*
================
MemCardResultDoGetState

Goes on with it: notes the kind of card, its free space and whether it is formatted. Only a PlayStation 2 card counts
================
*/
static bool MemCardResultDoGetState(s32 slotNo, eMemCardResult *pResult)
{
    static s32 prevMsg = -1;
    sMemCardClass *pMemCardVar = &gMemCardVar;
    s32 result;

    if (!sceMcSync(1, NULL, &result)) {
        return false;
    }

    switch (result) {
    case sceMcResSucceed:
        break;
    case sceMcResChangedCard:
        pMemCardVar->card[slotNo].bRefreshNeeded = true;

        DebugPrintf(0x80000000, "Card %d Status - Changed to Formatted\n", slotNo);
        break;
    case sceMcResNoFormat:
        pMemCardVar->card[slotNo].bRefreshNeeded = true;

        DebugPrintf(0x80000000, "Card %d Status - Changed to UnFormatted\n", slotNo);
        break;
    default:
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_NO_CARD;

        *pResult = MEMCARD_RESULT_NO_CARD;

        return true;
    }

    switch (gMemCardVar.card[slotNo].type) {
    case sceMcTypePS1:
        if (prevMsg != 1) {
            DebugPrintf(0x80000000, "Card %d Type - 15 Block 128K\n", slotNo);
        }
        prevMsg = 1;
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_NO_CARD;

        *pResult = MEMCARD_RESULT_NO_CARD;
        break;
    case sceMcTypePS2:
        if (gMemCardVar.card[slotNo].formatted) {
            if (prevMsg != 2) {
                DebugPrintf(0x80000000, "Card %d Type - PS2 8MB\t", slotNo);
                DebugPrintf(0x80000000, "Formatted \n");
            }
            prevMsg = 2;
            pMemCardVar->card[slotNo].status = MEMCARD_RESULT_READY;

            *pResult = MEMCARD_RESULT_READY;
        } else {
            if (prevMsg != 3) {
                DebugPrintf(0x80000000, "Card %d Type - PS2 8MB\t", slotNo);
                DebugPrintf(0x80000000, "Unformatted \n");
            }
            prevMsg = 3;
            pMemCardVar->card[slotNo].status = MEMCARD_RESULT_NOT_FORMATTED;

            *pResult = MEMCARD_RESULT_NOT_FORMATTED;
        }

        pMemCardVar->card[slotNo].freeClusters = gMemCardVar.card[slotNo].free;
        break;
    case sceMcTypePDA:
        if (prevMsg != 4) {
            DebugPrintf(0x80000000, "Card %d Type - 15 Block Type Pocket Station\n", slotNo);
        }
        prevMsg = 4;
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_NO_CARD;

        *pResult = MEMCARD_RESULT_NO_CARD;
        break;
    default:
        if (prevMsg != 5) {
            DebugPrintf(0x80000000, "Card %d Type - Unknown\n", slotNo);
        }
        prevMsg = 5;
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_NO_CARD;

        *pResult = MEMCARD_RESULT_NO_CARD;
    }

    return true;
}

/*
================
MemCardDoSaveExists

Starts MEMCARD_COMMAND_EXISTS by opening the save
================
*/
static bool MemCardDoSaveExists(sMemCardFileData *pData)
{
    char fileName[64];

    strcpy(fileName, "/");
    strcat(fileName, pData->dirname);
    strcat(fileName, "/");
    strcat(fileName, pData->filename);

    if (sceMcOpen(pData->slotNo, 0, fileName, SCE_WRONLY)) {
        DebugPrintf(0x80000000, "sceMcOpen() failed to register");

        return false;
    }

    return true;
}

/*
================
MemCardResultDoSaveExists

Goes on with it: the save exists if it could be opened
================
*/
static bool MemCardResultDoSaveExists(s32 slotNo, eMemCardResult *pResult)
{
    s32 descriptor;
    u32 result;

    if (!sceMcSync(1, NULL, &descriptor)) {
        return false;
    }

    if (descriptor < 0) {
        *pResult = MEMCARD_RESULT_NOFILE;
    } else {
        sceMcClose(descriptor);

        sceMcSync(0, NULL, (int *) &result);    // the result isn't used

        *pResult = MEMCARD_RESULT_READY;
    }

    return true;
}

/*
================
MemCardDoFormat

Starts MEMCARD_COMMAND_FORMAT
================
*/
static bool MemCardDoFormat(s32 slotNo)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;

    if (sceMcFormat(slotNo, 0)) {
        DebugPrintf(0x80000000, "sceMcFormat() function failed to register\n");

        return false;
    }

    pMemCardVar->card[slotNo].bRefreshNeeded = true;

    return true;
}

/*
================
MemCardResultDoFormat

Goes on with it
================
*/
static bool MemCardResultDoFormat(s32 slotNo, eMemCardResult *pResult)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;
    s32 result;

    if (!sceMcSync(1, NULL, &result)) {
        return false;
    }

    if (result == 0) {
        DebugPrintf(0x80000000, "Formatting of Card %d succesful\n", slotNo);

        pMemCardVar->card[slotNo].bRefreshNeeded = true;
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_READY;

        *pResult = MEMCARD_RESULT_READY;
    } else {
        DebugPrintf(0x80000000, "Formatting of Card %d failed\n", slotNo);

        pMemCardVar->card[slotNo].bRefreshNeeded = true;

        *pResult = MEMCARD_RESULT_FAILED;
    }

    return true;
}

/*
================
MemCardDoUnFormat

Starts MEMCARD_COMMAND_UNFORMAT
================
*/
static bool MemCardDoUnFormat(s32 slotNo)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;

    if (sceMcUnformat(slotNo, 0)) {
        printf("sceMcUnFormat() function failed to register\n");

        return false;
    }

    pMemCardVar->card[slotNo].bRefreshNeeded = true;

    return true;
}

/*
================
MemCardResultDoUnFormat

Goes on with it
================
*/
static bool MemCardResultDoUnFormat(s32 slotNo, eMemCardResult *pResult)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;
    s32 result;

    if (!sceMcSync(1, NULL, &result)) {
        return false;
    }

    if (result == 0) {
        DebugPrintf(4, "UnFormatting of Card %d succesful\n", slotNo);

        pMemCardVar->card[slotNo].bRefreshNeeded = true;
        pMemCardVar->card[slotNo].status = MEMCARD_RESULT_READY;

        *pResult = MEMCARD_RESULT_READY;
    } else {
        DebugPrintf(4, "UnFormatting of Card %d failed\n", slotNo);

        pMemCardVar->card[slotNo].bRefreshNeeded = true;

        *pResult = MEMCARD_RESULT_FAILED;
    }

    return true;
}

/*
================
MemCardDoSaveFile

Starts MEMCARD_COMMAND_SAVE by going to the directory of the save
================
*/
static bool MemCardDoSaveFile(sMemCardFileData *pData)
{
    char dirname[64];

    strcpy(dirname, "/");
    strcat(dirname, pData->dirname);

    if (!MemCardChangeDirectoryASync(pData->slotNo, dirname, NULL)) {
        return false;
    }

    gMemCardLoadSaveVar.state = MEMCARD_STEP_CHECK_DIR;

    return true;
}

/*
================
MemCardResultDoSaveFile

One step of saving: makes the directory and writes the icons and the data. The icons of an older save are deleted first
================
*/
static eMemCardResult MemCardResultDoSaveFile(sMemCardFileData *pData, eMemCardResult *pResult)
{
    sMemCardSaveIconData *pIconData;
    u32 result;
    u32 exists;
    char directoryName[64];

    pIconData = gpMemCardSaveIconRes->pSaveIcons[0];

    switch (gMemCardLoadSaveVar.state) {
    case MEMCARD_STEP_CHECK_DIR:
        gMemCardLoadSaveVar.overwrite = false;

        if (!MemCardWaitASyncFuncResult((bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        if (result == 0) {
            if (pData->overwriteExistingSave) {
                *pResult = MEMCARD_RESULT_FAILED;
                return MEMCARD_RESULT_READY;
            } else {
                strcpy(directoryName, "/");
                strcat(directoryName, pData->dirname);

                if (!MemCardCreateDirectoryASync(pData->slotNo, directoryName)) {
                    *pResult = MEMCARD_RESULT_FAILED;
                    return MEMCARD_RESULT_READY;
                }

                gMemCardLoadSaveVar.state = MEMCARD_STEP_MAKE_DIR;
                return MEMCARD_RESULT_NOT_READY;
            }
        } else {
            if (pData->overwriteExistingSave) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ADD_CHECKSUM;
                gMemCardLoadSaveVar.overwrite = true;
                return MEMCARD_RESULT_NOT_READY;
            } else {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_HEADER;
                return MEMCARD_RESULT_NOT_READY;
            }
        }
    case MEMCARD_STEP_MAKE_DIR:
        if (!MemCardWaitASyncFuncResult((bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            strcpy(directoryName, "/");
            strcat(directoryName, pData->dirname);

            if (!MemCardChangeDirectoryASync(pData->slotNo, directoryName, NULL)) {
                *pResult = MEMCARD_RESULT_FAILED;
                return MEMCARD_RESULT_READY;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ENTER_DIR;
                return MEMCARD_RESULT_NOT_READY;
            }
        }
    case MEMCARD_STEP_ENTER_DIR:
        if (!MemCardWaitASyncFuncResult((bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_MAKE_HEADER;
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_MAKE_HEADER:
        MemCardCreateIconHeader(&gMemCardIcon, pIconData->pBgColor[0], pIconData->pLightDir[0], pIconData->pLightCols[0],
                pIconData->pAmbientCols, pIconData->pSaveNameString, pIconData->bgTransVal, pIconData->lineBreakPos);

        gMemCardLoadSaveVar.subState = MEMCARD_FILE_OPEN;
        gMemCardLoadSaveVar.state = MEMCARD_STEP_WRITE_HEADER;

        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_WRITE_HEADER:
        if (!MemCardWriteFileASync(pData->slotNo, "icon.sys", sizeof(gMemCardIcon), gMemCardIcon.Head, (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_OPEN;
            gMemCardLoadSaveVar.state = MEMCARD_STEP_WRITE_ICON1;
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_WRITE_ICON1:
        if (!MemCardWriteFileASync(pData->slotNo, "ICON1.ICO", pIconData->iconSizes[0], pIconData->pIconData[0], (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            if (pIconData->numIcons == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ADD_CHECKSUM;
            } else {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_OPEN;
                gMemCardLoadSaveVar.state = MEMCARD_STEP_WRITE_ICON2;
            }
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_WRITE_ICON2:
        if (!MemCardWriteFileASync(pData->slotNo, "ICON2.ICO", pIconData->iconSizes[1], pIconData->pIconData[1], (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            if (pIconData->numIcons == 2) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ADD_CHECKSUM;
            } else {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_OPEN;
                gMemCardLoadSaveVar.state = MEMCARD_STEP_WRITE_ICON3;
            }
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_WRITE_ICON3:
        if (!MemCardWriteFileASync(pData->slotNo, "ICON3.ICO", pIconData->iconSizes[2], pIconData->pIconData[2], (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_ADD_CHECKSUM;
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_ADD_CHECKSUM: {
        u32 checkSum;
        u8 *pCheckSumPos;
        u32 *pCheckSum;

        // the checksum goes behind the caller's data
        gMemCardLoadSaveVar.saveDataSize = pData->dataSize + 4;
        gMemCardLoadSaveVar.pSaveData = pData->pGameData;

        checkSum = MemCardGenerateChecksum((u32 *) pData->pGameData, pData->dataSize);

        pCheckSumPos = (u8 *) gMemCardLoadSaveVar.pSaveData + pData->dataSize;

        if (gMemCardVar.bSaveWrongChecksum) {
            checkSum += 0x1234;
        }

        pCheckSum = (u32 *) pCheckSumPos;
        *pCheckSum = checkSum;

        gMemCardLoadSaveVar.subState = MEMCARD_FILE_OPEN;
        gMemCardLoadSaveVar.state = MEMCARD_STEP_WRITE_DATA;

        return MEMCARD_RESULT_NOT_READY;
    }
    case MEMCARD_STEP_WRITE_DATA:
        if (!MemCardWriteFileASync(pData->slotNo, pData->filename, gMemCardLoadSaveVar.saveDataSize,
                (u8 *) gMemCardLoadSaveVar.pSaveData, (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        gMemCardLoadSaveVar.pSaveData = NULL;

        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
        } else {
            *pResult = MEMCARD_RESULT_READY;
        }

        return MEMCARD_RESULT_READY;
    case MEMCARD_STEP_FIND_HEADER:
        if (!MemCardExistsFileASync(pData->slotNo, "icon.sys", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_HEADER;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON1;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_HEADER:
        if (!MemCardEraseFileASync(pData->slotNo, "icon.sys", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON1;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON1:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON1.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON1;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON2;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON1:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON1.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON2;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON2:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON2.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON2;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON3;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON2:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON2.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON3;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON3:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON3.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON3;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_MAKE_HEADER;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON3:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON3.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_MAKE_HEADER;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    }

    return MEMCARD_RESULT_NOT_READY;
}

/*
================
MemCardDoDeleteFile

Starts MEMCARD_COMMAND_DELETE by going to the directory of the save
================
*/
static bool MemCardDoDeleteFile(sMemCardFileData *pData)
{
    char dirname[64];

    strcpy(dirname, "/");
    strcat(dirname, pData->dirname);

    if (!MemCardChangeDirectoryASync(pData->slotNo, dirname, NULL)) {
        return false;
    }

    gMemCardLoadSaveVar.state = MEMCARD_STEP_CHECK_DIR;

    return true;
}

/*
================
MemCardDoLoadFile

Starts MEMCARD_COMMAND_LOAD by opening the save
================
*/
static bool MemCardDoLoadFile(sMemCardFileData *pData)
{
    char fileName[64];

    strcpy(fileName, "/");
    strcat(fileName, pData->dirname);
    strcat(fileName, "/");
    strcat(fileName, pData->filename);

    if (sceMcOpen(pData->slotNo, 0, fileName, SCE_RDONLY)) {
        return false;
    }

    gMemCardLoadSaveVar.state = 0;

    return true;
}

/*
================
MemCardResultDoLoadFile

One step of loading: 0 opens and reads, 1 closes, 2 checks and copies
================
*/
static eMemCardResult MemCardResultDoLoadFile(sMemCardFileData *pData, eMemCardResult *pResult)
{
    switch (gMemCardLoadSaveVar.state) {
    case 0:
        if (!sceMcSync(1, NULL, &gMemCardLoadSaveVar.descriptor)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        if (gMemCardLoadSaveVar.descriptor < 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }

        gMemCardLoadSaveVar.saveDataSize = 0;

        MemBlockAllocLo((memHandle *) &gMemCardLoadSaveVar.pSaveData, 0x100000);
        memset(gMemCardLoadSaveVar.pSaveData, 0, 0x100000);

        if (sceMcRead(gMemCardLoadSaveVar.descriptor, gMemCardLoadSaveVar.pSaveData, 0x100000)) {
            sceMcClose(gMemCardLoadSaveVar.descriptor);
            MemBlockFree((memHandle *) &gMemCardLoadSaveVar.pSaveData);

            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }

        gMemCardLoadSaveVar.state = 1;
        return MEMCARD_RESULT_NOT_READY;
    case 1:
        if (!sceMcSync(1, NULL, (int *) &gMemCardLoadSaveVar.bytesRead)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        gMemCardLoadSaveVar.saveDataSize = gMemCardLoadSaveVar.bytesRead;

        if (sceMcClose(gMemCardLoadSaveVar.descriptor)) {
            *pResult = MEMCARD_RESULT_FAILED;
            MemBlockFree((memHandle *) &gMemCardLoadSaveVar.pSaveData);

            return MEMCARD_RESULT_READY;
        }

        gMemCardLoadSaveVar.state = 2;
        return MEMCARD_RESULT_NOT_READY;
    case 2: {
        u32 result;
        u32 checkSum;
        u8 *pCheckSumPos;
        u32 *pCheckSum;

        if (!sceMcSync(1, NULL, (int *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        if (result) {
            *pResult = MEMCARD_RESULT_FAILED;
            MemBlockFree((memHandle *) &gMemCardLoadSaveVar.pSaveData);

            return MEMCARD_RESULT_READY;
        }

        if (gMemCardLoadSaveVar.bytesRead < 4 || gMemCardLoadSaveVar.bytesRead != gMemCardLoadSaveVar.saveDataSize) {
            *pResult = MEMCARD_RESULT_BAD_CHECKSUM;
            MemBlockFree((memHandle *) &gMemCardLoadSaveVar.pSaveData);

            return MEMCARD_RESULT_READY;
        }

        // the data with its checksum behind it give 0, and so does the word after them, which memset has cleared
        checkSum = MemCardGenerateChecksum((u32 *) gMemCardLoadSaveVar.pSaveData, gMemCardLoadSaveVar.saveDataSize);

        pCheckSumPos = (u8 *) gMemCardLoadSaveVar.pSaveData + gMemCardLoadSaveVar.saveDataSize;
        pCheckSum = (u32 *) pCheckSumPos;

        if (*pCheckSum == checkSum) {
            pData->dataSize = gMemCardLoadSaveVar.saveDataSize;
            memcpy(pData->pGameData, gMemCardLoadSaveVar.pSaveData, gMemCardLoadSaveVar.saveDataSize);
            *pResult = MEMCARD_RESULT_READY;
        } else {
            *pResult = MEMCARD_RESULT_BAD_CHECKSUM;
        }

        MemBlockFree((memHandle *) &gMemCardLoadSaveVar.pSaveData);

        return MEMCARD_RESULT_READY;
    }
    }

    return MEMCARD_RESULT_NOT_READY;
}

/*
================
MemCardDoGetDirectory

Starts MEMCARD_COMMAND_GETDIR. A card can have up to 8 saves of the game
================
*/
bool MemCardDoGetDirectory(s32 slotNo)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;
    char dirName[32];

    sprintf(dirName, "/%s?*", gpMemCardSaveIconRes->productCode);

    pMemCardVar->card[slotNo].entriesFound = sceMcGetDir(slotNo, 0, dirName, 0, 8, pMemCardVar->card[slotNo].dirTable);

    if (pMemCardVar->card[slotNo].entriesFound < 0) {
        DebugPrintf(0x80000000, "Reading Directory Table Function for Card %d failed to register\n", slotNo);

        pMemCardVar->card[slotNo].entriesFound = 0;

        return false;
    }

    return true;
}

/*
================
MemCardResultDoGetDirectory

Goes on with it
================
*/
bool MemCardResultDoGetDirectory(s32 slotNo, eMemCardResult *pResult)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;
    s32 entriesFound;

    if (!sceMcSync(1, NULL, &entriesFound)) {
        return false;
    }

    if (entriesFound >= 0) {
        DebugPrintf(0x80000000, "Reading Directory Table for Card %d successful\n", slotNo);

        pMemCardVar->card[slotNo].entriesFound = entriesFound;

        pMemCardVar->card[slotNo].bRefreshNeeded = false;

        *pResult = MEMCARD_RESULT_READY;
    } else {
        DebugPrintf(0x80000000, "Reading Directory Table for Card %d failed\n", slotNo);

        pMemCardVar->card[slotNo].entriesFound = 0;

        *pResult = MEMCARD_RESULT_FAILED;
    }

    return true;
}

/*
================
MemCardGetCommandResult

Goes on with the command that is running. True when it is done
================
*/
static bool MemCardGetCommandResult(eMemCardResult *pResult)
{
    eMemCardCommand command;
    s32 param;
    bool result;    // BUG: not set when there is no command

    command = MemCardGetCommand(&param);

    switch (command) {
    case MEMCARD_COMMAND_CHECK:
        result = MemCardResultDoGetState(param, pResult);
        break;
    case MEMCARD_COMMAND_EXISTS:
        result = MemCardResultDoSaveExists(param, pResult);
        break;
    case MEMCARD_COMMAND_GETDIR:
        result = MemCardResultDoGetDirectory(param, pResult);
        break;
    case MEMCARD_COMMAND_FORMAT:
        result = MemCardResultDoFormat(param, pResult);
        break;
    case MEMCARD_COMMAND_UNFORMAT:
        result = MemCardResultDoUnFormat(param, pResult);
        break;
    case MEMCARD_COMMAND_LOAD:
        result = MemCardResultDoLoadFile((sMemCardFileData *) param, pResult);
        break;
    case MEMCARD_COMMAND_SAVE:
        result = MemCardResultDoSaveFile((sMemCardFileData *) param, pResult);
        break;
    case MEMCARD_COMMAND_DELETE:
        result = MemCardResultDoDeleteFile((sMemCardFileData *) param, pResult);
        break;
    default:
        break;
    }

    if (result) {
        gMemCardThreadVar._command = MEMCARD_COMMAND_INVALID;
        gMemCardThreadVar._param = -1;
    }

    return result;
}

/*
================
MemCardResultDoDeleteFile

One step of deleting a save: the icons one after the other, then the data and the directory
================
*/
static eMemCardResult MemCardResultDoDeleteFile(sMemCardFileData *pData, eMemCardResult *pResult)
{
    u32 result;
    u32 exists;
    char directoryName[64];

    strcpy(directoryName, "../");
    strcat(directoryName, pData->dirname);

    switch (gMemCardLoadSaveVar.state) {
    case MEMCARD_STEP_CHECK_DIR:
        if (!MemCardWaitASyncFuncResult((bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }

        if (result == 0) {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_HEADER;
            return MEMCARD_RESULT_NOT_READY;
        }
    case MEMCARD_STEP_FIND_HEADER:
        if (!MemCardExistsFileASync(pData->slotNo, "icon.sys", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_HEADER;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON1;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_HEADER:
        if (!MemCardEraseFileASync(pData->slotNo, "icon.sys", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON1;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON1:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON1.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON1;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON2;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON1:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON1.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON2;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON2:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON2.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON2;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON3;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON2:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON2.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_ICON3;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_ICON3:
        if (!MemCardExistsFileASync(pData->slotNo, "ICON3.ICO", (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_ICON3;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_DATA;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_ICON3:
        if (!MemCardEraseFileASync(pData->slotNo, "ICON3.ICO", (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_DATA;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_DATA:
        if (!MemCardExistsFileASync(pData->slotNo, pData->filename, (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_DATA;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_DIR;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_DATA:
        if (!MemCardEraseFileASync(pData->slotNo, pData->filename, (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            gMemCardLoadSaveVar.state = MEMCARD_STEP_FIND_DIR;
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_LOOK;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_FIND_DIR:
        if (!MemCardExistsFileASync(pData->slotNo, pData->dirname, (bool *) &result, (bool *) &exists)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            if (exists == 1) {
                gMemCardLoadSaveVar.state = MEMCARD_STEP_ERASE_DIR;
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_ERASE;
            } else {
                *pResult = MEMCARD_RESULT_READY;
                gMemCardLoadSaveVar.state = 3;
                return MEMCARD_RESULT_READY;
            }
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    case MEMCARD_STEP_ERASE_DIR:
        if (!MemCardEraseFileASync(pData->slotNo, pData->dirname, (bool *) &result)) {
            return MEMCARD_RESULT_NOT_READY;
        }
        if (result == 1) {
            *pResult = MEMCARD_RESULT_READY;
            gMemCardLoadSaveVar.state = 3;
            return MEMCARD_RESULT_READY;
        } else {
            *pResult = MEMCARD_RESULT_FAILED;
            return MEMCARD_RESULT_READY;
        }
        return MEMCARD_RESULT_NOT_READY;
    }

    return MEMCARD_RESULT_NOT_READY;
}

/*
================
MemCardCreateIconHeader

Fills in the file icon.sys, by which the console shows a save
================
*/
static void MemCardCreateIconHeader(sceMcIconSys *pIcon, sceVu0IVECTOR *pBgColor, sceVu0FVECTOR *pLightDir,
        sceVu0FVECTOR *pLightCol, sceVu0FVECTOR *pAmbient, char *title, u32 bgTrans, u16 lineBreakPos)
{
    memset(pIcon, 0, sizeof(*pIcon));

    strcpy((char *) pIcon->Head, "PS2D");
    strncpy((char *) pIcon->TitleName, title, 32);

    ASCIIStringToJIS(title, (u16 *) pIcon->TitleName, 32);

    pIcon->OffsLF = lineBreakPos;
    pIcon->TransRate = bgTrans;

    memcpy(pIcon->BgColor, pBgColor, sizeof(pIcon->BgColor));
    memcpy(pIcon->LightDir, pLightDir, sizeof(pIcon->LightDir));
    memcpy(pIcon->LightColor, pLightCol, sizeof(pIcon->LightColor));
    memcpy(pIcon->Ambient, pAmbient, sizeof(pIcon->Ambient));

    strcpy((char *) pIcon->FnameView, "ICON1.ICO");

    if (gpMemCardSaveIconRes->pSaveIcons[0]->numIcons > 1) {
        strcpy((char *) pIcon->FnameCopy, "ICON2.ICO");
    } else {
        strcpy((char *) pIcon->FnameCopy, "ICON1.ICO");
    }

    if (gpMemCardSaveIconRes->pSaveIcons[0]->numIcons > 2) {
        strcpy((char *) pIcon->FnameDel, "ICON3.ICO");
    } else {
        strcpy((char *) pIcon->FnameDel, "ICON1.ICO");
    }
}

/*
================
MemCardFileExists

Whether a file exists. Waits for the answer
================
*/
bool MemCardFileExists(s32 slotNo, char *fileName)
{
    s32 descriptor;
    u32 result;

    if (sceMcOpen(slotNo, 0, fileName, SCE_WRONLY)) {
        DebugPrintf(0x80000000, "sceMcOpen() failed to register");

        return false;
    }

    sceMcSync(0, NULL, &descriptor);

    if (descriptor < 0) {
        return false;
    }

    sceMcClose(descriptor);

    sceMcSync(0, NULL, (int *) &result);

    return result == 0;
}

/*
================
MemCardFileErase

Deletes a file, and waits until that is done
================
*/
static bool MemCardFileErase(s32 slotNo, char *fileName)
{
    u32 result;

    if (sceMcDelete(slotNo, 0, fileName)) {
        DebugPrintf(0x80000000, "sceMcDelete() failed to register");

        return false;
    }

    sceMcSync(0, NULL, (int *) &result);

    return result == 0;
}

/*
================
CardMarkAllRefreshNeeded

Has the directories of all cards read again
================
*/
static void CardMarkAllRefreshNeeded(void)
{
    sMemCardClass *pMemCardVar = &gMemCardVar;
    u32 i;

    for (i = 0; i < MEMCARD_MAX_CARDS; i++) {
        pMemCardVar->card[i].bRefreshNeeded = true;
    }
}

/*
================
MemCardCreateDirectoryASync

Starts to make a directory
================
*/
static bool MemCardCreateDirectoryASync(s32 slotNo, char *dirName)
{
    if (sceMcMkdir(slotNo, 0, dirName)) {
        DebugPrintf(0x80000000, "sceMcMkdir() failed to register\n");

        return false;
    }

    return true;
}

/*
================
MemCardChangeDirectoryASync

Starts to go to a directory
================
*/
bool MemCardChangeDirectoryASync(s32 slotNo, char *path, char *pwd)
{
    if (sceMcChdir(slotNo, 0, path, pwd)) {
        DebugPrintf(0x80000000, "Changing to Directory %s on Card %d failed\n", path, slotNo);

        return false;
    }

    return true;
}

/*
================
MemCardWaitASyncFuncResult

Whether a call that gives 0 for success is done, and whether it succeeded
================
*/
bool MemCardWaitASyncFuncResult(bool *result)
{
    s32 result1;

    if (!sceMcSync(1, NULL, &result1)) {
        return false;
    }

    *result = result1 == 0;

    return true;
}

/*
================
MemCardOpenFileASync

Starts to open a file
================
*/
static bool MemCardOpenFileASync(u32 card, char *fileName, u32 flags)
{
    if (sceMcOpen(card, 0, fileName, flags)) {
        return false;
    }

    return true;
}

/*
================
MemCardWaitASyncOpenResult

Whether that is done, and whether it succeeded
================
*/
static bool MemCardWaitASyncOpenResult(bool *result)
{
    s32 fileHandle;

    if (!sceMcSync(1, NULL, &fileHandle)) {
        return false;
    }

    if (fileHandle < 0) {
        *result = false;
    } else {
        gMemCardLoadSaveVar.descriptor = fileHandle;
        *result = true;
    }

    return true;
}

/*
================
MemCardWriteDataASync

Starts to write to the open file
================
*/
static bool MemCardWriteDataASync(u32 card, char *fileName, u32 numBytes, u8 *pData)
{
    if (sceMcWrite(gMemCardLoadSaveVar.descriptor, pData, numBytes)) {
        return false;
    }

    return true;
}

/*
================
MemCardWaitASyncWriteResult

Whether that is done, and whether it succeeded
================
*/
static bool MemCardWaitASyncWriteResult(bool *result)
{
    s32 bytesWritten;

    if (!sceMcSync(1, NULL, &bytesWritten)) {
        return false;
    }

    if (bytesWritten < 0) {
        *result = false;
    } else {
        gMemCardLoadSaveVar.bytesWritten = bytesWritten;
        *result = true;
    }

    return true;
}

/*
================
MemCardCloseFileASync

Starts to close the open file
================
*/
static bool MemCardCloseFileASync(void)
{
    if (sceMcClose(gMemCardLoadSaveVar.descriptor)) {
        return false;
    }

    return true;
}

/*
================
MemCardFileExistsASync

Starts to open a file to see whether it exists
================
*/
bool MemCardFileExistsASync(u32 card, char *fileName)
{
    if (sceMcOpen(card, 0, fileName, SCE_WRONLY)) {
        return false;
    }

    return true;
}

/*
================
MemCardWaitASyncExistResult

Whether that is done, and whether it succeeded
================
*/
static bool MemCardWaitASyncExistResult(bool *result)
{
    s32 fileHandle;

    if (!sceMcSync(1, NULL, &fileHandle)) {
        return false;
    }

    if (fileHandle < 0) {
        *result = false;
    } else {
        gMemCardLoadSaveVar.descriptor = fileHandle;
        *result = true;
    }

    return true;
}

/*
================
MemCardFileEraseASync

Starts to delete a file
================
*/
static bool MemCardFileEraseASync(u32 card, char *fileName)
{
    if (sceMcDelete(card, 0, fileName)) {
        return false;
    }

    return true;
}

/*
================
MemCardWriteFileASync

One step of writing a file. True when it is done. The steps are the values 1 to 6 of subState: open, write and close, each with the
wait for its result
================
*/
static bool MemCardWriteFileASync(u32 card, char *fileName, u32 numBytes, u8 *pData, bool *result)
{
    bool retVal;

    retVal = false;

    switch (gMemCardLoadSaveVar.subState) {
    case MEMCARD_FILE_OPEN:
        if (!MemCardOpenFileASync(card, fileName, SCE_RDWR | SCE_CREAT)) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_OPEN;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_OPEN:
        if (!MemCardWaitASyncOpenResult(result)) {
            retVal = false;
        } else {
            if (*result == true) {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_WRITE;
                retVal = false;
            } else {
                retVal = true;
            }
        }

        break;
    case MEMCARD_FILE_WRITE:
        if (!MemCardWriteDataASync(card, fileName, numBytes, pData)) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_WRITE;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_WRITE:
        if (!MemCardWaitASyncWriteResult(result)) {
            retVal = false;
        } else {
            if (*result == true && gMemCardLoadSaveVar.bytesWritten == numBytes) {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_CLOSE;
                retVal = false;
            } else {
                *result = false;
                retVal = true;
            }
        }

        break;
    case MEMCARD_FILE_CLOSE:
        if (!MemCardCloseFileASync()) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_CLOSE;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_CLOSE:
        if (!MemCardWaitASyncFuncResult(result)) {
            retVal = false;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_IDLE;
            retVal = true;
        }

        break;
    case MEMCARD_FILE_IDLE:
        break;
    }

    return retVal;
}

/*
================
MemCardExistsFileASync

One step of finding out whether a file exists: steps 7 and 8 open it, and 5 and 6 close it again
================
*/
static bool MemCardExistsFileASync(u32 card, char *fileName, bool *result, bool *exists)
{
    bool retVal;

    retVal = false;

    switch (gMemCardLoadSaveVar.subState) {
    case MEMCARD_FILE_LOOK:
        if (!MemCardFileExistsASync(card, fileName)) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_LOOK;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_LOOK:
        if (!MemCardWaitASyncExistResult(result)) {
            retVal = false;
        } else {
            if (*result == true) {
                gMemCardLoadSaveVar.subState = MEMCARD_FILE_CLOSE;
                retVal = false;
            } else {
                retVal = true;
                *result = true;
                *exists = false;
            }
        }

        break;
    case MEMCARD_FILE_CLOSE:
        if (!MemCardCloseFileASync()) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_CLOSE;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_CLOSE:
        if (!MemCardWaitASyncFuncResult(result)) {
            retVal = false;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_IDLE;
            *exists = true;
            retVal = true;
        }

        break;
    case MEMCARD_FILE_IDLE:
        break;
    }

    return retVal;
}

/*
================
MemCardEraseFileASync

One step of deleting a file: steps 9 and 10
================
*/
static bool MemCardEraseFileASync(u32 card, char *fileName, bool *result)
{
    bool retVal;

    retVal = false;

    switch (gMemCardLoadSaveVar.subState) {
    case MEMCARD_FILE_ERASE:
        if (!MemCardFileEraseASync(card, fileName)) {
            *result = false;
            retVal = true;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_WAIT_ERASE;
            retVal = false;
        }

        break;
    case MEMCARD_FILE_WAIT_ERASE:
        if (!MemCardWaitASyncFuncResult(result)) {
            retVal = false;
        } else {
            gMemCardLoadSaveVar.subState = MEMCARD_FILE_IDLE;
            retVal = true;
        }

        break;
    case MEMCARD_FILE_IDLE:
        break;
    }

    return retVal;
}

/*
================
MemCardThread

Starts the command that was sent. False if that fails
================
*/
static bool MemCardThread(void)
{
    eMemCardCommand command;
    bool result;    // BUG: not set when there is no command
    s32 param;

    command = MemCardGetCommand(&param);

    switch (command) {
    case MEMCARD_COMMAND_CHECK:
        result = MemCardDoGetState(param);
        break;
    case MEMCARD_COMMAND_EXISTS:
        result = MemCardDoSaveExists((sMemCardFileData *) param);
        break;
    case MEMCARD_COMMAND_GETDIR:
        result = MemCardDoGetDirectory(param);
        break;
    case MEMCARD_COMMAND_FORMAT:
        result = MemCardDoFormat(param);
        break;
    case MEMCARD_COMMAND_UNFORMAT:
        result = MemCardDoUnFormat(param);
        break;
    case MEMCARD_COMMAND_LOAD:
        result = MemCardDoLoadFile((sMemCardFileData *) param);
        break;
    case MEMCARD_COMMAND_SAVE:
        result = MemCardDoSaveFile((sMemCardFileData *) param);
        break;
    case MEMCARD_COMMAND_DELETE:
        result = MemCardDoDeleteFile((sMemCardFileData *) param);
        break;
    default:
        break;
    }

    return result;
}
