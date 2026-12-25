// cardsys.c -- the memory card's part of the front end: a machine of states for saving, loading, formatting and deleting

#include "common.h"
#include "input/inc/input.h"

char *gpStateNames[] = {
    "IDLE", "CHECKING CARD", "CHECKING SPACE", "FORMAT Q", "FORMAT CONFIRM", "FORMATTING", "UNFORMATTING",
    "DELETE Q", "DELETING", "SAVING", "LOADING", "FIND FILE", "CHOOSE FILE", "OVERWRITE CONFIRM"
};
char *gpModeNames[] = { "IDLE", "SAVE", "AUTOSAVE", "LOAD", "BOOT CHECK FIND FILE", "UNFORMAT", "FORMAT", "DELETE" };
char *gpMemCardResultStrings[] = {
    "NOT READY", "READY", "FAILED", "NOT FORMATTED", "CARD UNUSABLE", "WRONG SECTOR SIZE", "WRONGDEVICE",
    "NO CARD", "NOFILE", "IOERROR", "BROKEN", "EXIST", "BAD CHECKSUM", "FATAL ERROR", "ENCODING", "BUSY",
    "CANCELED", "NAMETOOLONG", "LIMIT", "INSSPACE", "NOPERM", "NOENT", "INVALID"
};
char gTestGameData[1024] = "XXXXGame Data Test Buffer";
char gTestConfigData[1024] = "Config Data Test Buffer";
sCardSysClass gCardSysVar;

/*
================
CardSysInit

Starts the memory card's part, with the data that is saved
================
*/
void CardSysInit(void *pGameData, void *pConfigData, u32 gameDataSize, u32 configSize, u32 numGameDataSlots)
{
    sCardSysClass *pG = &gCardSysVar;

    memset(pG, 0, sizeof(*pG));

    pG->bInitialised = true;
    pG->prevMessageNum = 3787;    // no message has this number

    MemCardInit();
    CardSlotInit(configSize, gameDataSize, numGameDataSlots);

    pG->finalResult = CARDSYS_RESULT_NOT_READY;

    pG->pGameData = pGameData;
    pG->pConfigData = pConfigData;

    CardSysDoChangeState(CARDSYS_STATE_IDLE);
}

/*
================
CardSysTerm

Ends it
================
*/
void CardSysTerm(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->bInitialised = false;
    CardSlotTerm();
    MemCardTerm();
}

/*
================
CardSysChangeState

Asks for another state. CardSysMachine goes over to it
================
*/
void CardSysChangeState(eCardSysState newState)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->nextState = newState;
}

/*
================
CardSysDoChangeState

A state without a question for the player stays for at least 1.8 seconds, so that its message can be read
================
*/
bool CardSysDoChangeState(eCardSysState newState)
{
    sCardSysClass *pG = &gCardSysVar;
    u32 currentTime = GetTimeMS();

    if (pG->state != CARDSYS_STATE_DELETE_Q && pG->state != CARDSYS_STATE_IDLE && pG->state != CARDSYS_STATE_DASHBOARD_CONFIRM
            && pG->state != CARDSYS_STATE_FORMAT_Q && pG->state != CARDSYS_STATE_CHOOSE_FILE
            && pG->state != CARDSYS_STATE_OVERWRITE_CONFIRM && pG->state != CARDSYS_STATE_FORMAT_CONFIRM && pG->state != newState) {
        if (currentTime < pG->stateTimer + 1800) {
            return false;
        }
    }

    CardSlotWaitTillReady();
    DebugPrintf(4, "CardSys State: %s -> %s\n", gpStateNames[pG->state], gpStateNames[newState]);

    switch (newState) {
    case CARDSYS_STATE_IDLE:
    case CARDSYS_STATE_CHECKING_SPACE:
        break;

    case CARDSYS_STATE_CHECKING_CARD:
        pG->bCheckedFileTime = false;
        pG->bCheckingFileTime = false;
        pG->checkingRetries = 3;
        break;

    case CARDSYS_STATE_FIND_FILE:
        if (CardSlotFindSavedGame(0) != MEMCARD_RESULT_READY) {
            pG->memCardResult = MEMCARD_RESULT_FAILED;
            pG->finalResult = CARDSYS_RESULT_FAILED;
            newState = CARDSYS_STATE_IDLE;
        }
        break;

    case CARDSYS_STATE_LOADING:
        if (CardSlotLoad(0) != MEMCARD_RESULT_READY) {
            pG->memCardResult = MEMCARD_RESULT_FAILED;
            pG->finalResult = CARDSYS_RESULT_FAILED;
            newState = CARDSYS_STATE_IDLE;
        }
        break;

    case CARDSYS_STATE_SAVING:
        if (pG->slotNum == -1) {
            if (pG->fileExists && pG->pGameData) {
                s32 i;
                u32 lookFor = *(u32 *) pG->pGameData;

                // the slot of this game first, then an empty one
                do {
                    for (i = 0; i < (s32) gCardSlotVar.numSlots; i++) {
                        if (*(u32 *) CardSlotGetSaveInfoPtr(0, i, NULL) == lookFor) {
                            pG->slotNum = i;
                            break;
                        }
                    }

                    if (pG->slotNum == -1) {
                        if (lookFor != 0 && pG->memCardResult != MEMCARD_RESULT_INSSPACE) {
                            lookFor = 0;
                        } else {
                            pG->input = CARDSYS_INPUT_NONE;
                            newState = CARDSYS_STATE_CHOOSE_FILE;
                            break;
                        }
                    }
                } while (pG->slotNum == -1);
            } else {
                pG->slotNum = 0;
            }
        }

        if (pG->slotNum >= 0) {
            if (*(u32 *) pG->pGameData == 0) {
                *(u32 *) pG->pGameData = GetTimeMS() * rand();
            }

            *(s32 *) pG->pConfigData = pG->slotNum;
            DebugPrintf(0xDFFFFFFF, "Saving to slotNum %d\n", pG->slotNum);
            if (CardSlotSaveGameAndConfig(0, pG->slotNum, pG->pGameData, pG->pConfigData, pG->fileExists) != MEMCARD_RESULT_READY) {
                pG->memCardResult = MEMCARD_RESULT_FAILED;
                pG->finalResult = CARDSYS_RESULT_FAILED;
                newState = CARDSYS_STATE_IDLE;
            }
        }
        break;

    case CARDSYS_STATE_FORMAT_Q:
    case CARDSYS_STATE_FORMAT_CONFIRM:
    case CARDSYS_STATE_DELETE_Q:
    case CARDSYS_STATE_CHOOSE_FILE:
    case CARDSYS_STATE_OVERWRITE_CONFIRM:
    case CARDSYS_STATE_DASHBOARD_CONFIRM:
        pG->input = CARDSYS_INPUT_NONE;
        break;

    case CARDSYS_STATE_FORMATTING:
        if (CardSlotFormatCard(0) != MEMCARD_RESULT_READY) {
            pG->memCardResult = MEMCARD_RESULT_NOT_FORMATTED;
            pG->finalResult = CARDSYS_RESULT_FAILED;
            newState = CARDSYS_STATE_IDLE;
        }
        break;

    case CARDSYS_STATE_UNFORMATTING:
        if (CardSlotUnFormatCard(0) != MEMCARD_RESULT_READY) {
            pG->memCardResult = MEMCARD_RESULT_FAILED;
            pG->finalResult = CARDSYS_RESULT_FAILED;
            newState = CARDSYS_STATE_IDLE;
        }
        break;

    case CARDSYS_STATE_DELETING:
        if (CardSlotDeleteFile(0) != MEMCARD_RESULT_READY) {
            pG->memCardResult = MEMCARD_RESULT_FAILED;
            pG->finalResult = CARDSYS_RESULT_FAILED;
            newState = CARDSYS_STATE_IDLE;
        }
        break;
    }

    if (pG->state == CARDSYS_STATE_IDLE) {
        pG->prevState = newState;
    } else {
        pG->prevState = pG->state;
    }

    pG->nextState = pG->state = newState;

    return true;
}

/*
================
CardSysBootUpCheck

Looks at the start of the game whether there is a card with a saved game, or with space for one
================
*/
eCardSysResult CardSysBootUpCheck(void)
{
    sCardSysClass *pG = &gCardSysVar;

    CardSysStart(CARDSYS_MODE_BOOT_CHECK_FIND_FILE);
    while (!CardSysMachine()) {
        XSwapBuffers();
    }

    if (pG->finalResult == CARDSYS_RESULT_SUCCESS) {
        DebugPrintf(0xDFFFFFFF, "[CARD] Memory Card Valid\n");
    } else {
        printf("[CARD] Memory Card INValid\n");
    }

    if (gCardSysVar.fileExists) {
        DebugPrintf(0xDFFFFFFF, "[CARD] Profile Exists on Memory Card\n");
    } else {
        DebugPrintf(0xDFFFFFFF, "[CARD] NO Profile on Memory Card\n");
    }

    pG->bShowBootMsgs = true;
    return pG->finalResult;
}

/*
================
CardSysStart

Starts an action: mode says which
================
*/
void CardSysStart(eCardSysMode newMode)
{
    sCardSysClass *pG = &gCardSysVar;

    DebugPrintf(0xDFFFFFFF, "Starting CardSys in Mode: %s\n", gpModeNames[newMode]);

    pG->mode = newMode;
    pG->slotNum = -1;
    pG->stateTimer = 0;
    pG->fileExists = false;
    pG->finalResult = CARDSYS_RESULT_NOT_READY;
    pG->bCheckedFileTime = false;
    pG->bCheckingFileTime = false;
    pG->messageNum = CARDSYS_MSG_IDLE;
    pG->selectButton = CARDSYS_MSG_IDLE;
    pG->backButton = CARDSYS_MSG_IDLE;
    pG->extraButton = CARDSYS_MSG_IDLE;
    pG->input = CARDSYS_INPUT_NONE;

    pG->bAutoSave = newMode == CARDSYS_MODE_AUTOSAVE;

    CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
}

/*
================
CardSysSetSlot

Chooses the slot for the next action
================
*/
void CardSysSetSlot(s32 slotNum)
{
    gCardSysVar.slotNum = slotNum;
}

/*
================
CardSysLaunchDashboard

Does nothing: only the Xbox has a dashboard
================
*/
void CardSysLaunchDashboard(void)
{
}

/*
================
CardSysIdleFunc

The action is over: CROSS goes on, TRIANGLE tries it again
================
*/
void CardSysIdleFunc(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        pG->prevState = CARDSYS_STATE_IDLE;
        pG->mode = CARDSYS_MODE_IDLE;
    }

    if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        if (pG->backButton == CARDSYS_MSG_RETRY) {
            s32 keepSlotNum = pG->slotNum;

            CardSysStart(pG->mode);
            if (pG->mode == CARDSYS_MODE_DELETE) {
                CardSysSetSlot(keepSlotNum);
            }
        }
    }
}

/*
================
CardSysChecking

Looks at the card, and goes on as the action needs
================
*/
void CardSysChecking(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetState(0);
    if (--pG->checkingRetries > 0) {
        pG->memCardResult = MEMCARD_RESULT_NOT_READY;
        return;
    }

    if (pG->memCardResult == MEMCARD_RESULT_NOT_READY) {
        if (pG->checkingRetries < -1500) {
            gCardSlotVar.bCheckingCard = false;
        }
        return;
    }

    switch (pG->mode) {
    case CARDSYS_MODE_FORMAT:
        if (pG->memCardResult == MEMCARD_RESULT_READY || pG->memCardResult == MEMCARD_RESULT_ENCODING
                || pG->memCardResult == MEMCARD_RESULT_WRONG_SECTOR_SIZE || pG->memCardResult == MEMCARD_RESULT_NOT_FORMATTED) {
            CardSysChangeState(CARDSYS_STATE_FORMATTING);
        } else {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    case CARDSYS_MODE_SAVE:
    case CARDSYS_MODE_AUTOSAVE:
        if (pG->memCardResult == MEMCARD_RESULT_READY) {
            CardSysChangeState(CARDSYS_STATE_FIND_FILE);
        } else if (pG->memCardResult == MEMCARD_RESULT_NOT_FORMATTED) {
            CardSysChangeState(CARDSYS_STATE_FORMAT_Q);
        } else {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    case CARDSYS_MODE_BOOT_CHECK_FIND_FILE:
        if (pG->memCardResult == MEMCARD_RESULT_READY) {
            CardSysChangeState(CARDSYS_STATE_FIND_FILE);
        } else if (pG->memCardResult == MEMCARD_RESULT_NOT_FORMATTED) {
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
            CardSysChangeState(CARDSYS_STATE_IDLE);
            pG->memCardResult = MEMCARD_RESULT_READY;
        } else {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    case CARDSYS_MODE_LOAD:
    case CARDSYS_MODE_DELETE:
        if (pG->memCardResult == MEMCARD_RESULT_READY) {
            CardSysChangeState(CARDSYS_STATE_FIND_FILE);
        } else if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        } else {
            CardSysChangeState(CARDSYS_STATE_IDLE);
            pG->finalResult = CARDSYS_RESULT_FAILED;
            pG->memCardResult = MEMCARD_RESULT_NOFILE;
        }
        break;

    case CARDSYS_MODE_UNFORMAT:
        if (pG->memCardResult == MEMCARD_RESULT_READY) {
            CardSysChangeState(CARDSYS_STATE_UNFORMATTING);
        } else if (pG->memCardResult == MEMCARD_RESULT_NOT_FORMATTED) {
            CardSysChangeState(CARDSYS_STATE_IDLE);
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
            pG->memCardResult = MEMCARD_RESULT_READY;
        } else {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;
    }
}

/*
================
CardSysFindFile

Looks for the saved game
================
*/
void CardSysFindFile(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetResult();
    pG->fileExists = false;

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        pG->fileExists = true;
        // fall through

    case MEMCARD_RESULT_NOFILE:
        if (pG->mode == CARDSYS_MODE_DELETE) {
            if (pG->fileExists) {
                CardSysChangeState(CARDSYS_STATE_DELETE_Q);
            } else {
                CardSysChangeState(CARDSYS_STATE_IDLE);
                pG->finalResult = CARDSYS_RESULT_FAILED;
            }
        } else if (pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
            if (pG->fileExists) {
                CardSysChangeState(CARDSYS_STATE_IDLE);
                pG->finalResult = CARDSYS_RESULT_SUCCESS;
            } else {
                CardSysChangeState(CARDSYS_STATE_CHECKING_SPACE);
            }
        } else if (pG->mode == CARDSYS_MODE_LOAD) {
            CardSlotReset();
            if (pG->fileExists) {
                CardSysChangeState(CARDSYS_STATE_LOADING);
            } else {
                CardSysChangeState(CARDSYS_STATE_IDLE);
                pG->finalResult = CARDSYS_RESULT_FAILED;
            }
        } else if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            CardSlotReset();
            if (pG->fileExists) {
                CardSysChangeState(CARDSYS_STATE_LOADING);
            } else {
                CardSysChangeState(CARDSYS_STATE_CHECKING_SPACE);
            }
        }
        break;

    default:
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        break;
    }
}

/*
================
CardSysCheckSpace

Looks whether there is enough space on the card
================
*/
void CardSysCheckSpace(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (CardSlotCheckFreeSpace(0) == MEMCARD_RESULT_READY) {
        pG->memCardResult = MEMCARD_RESULT_READY;
    } else {
        pG->memCardResult = MEMCARD_RESULT_INSSPACE;
    }

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        DebugPrintf(0xDFFFFFFF, "Free space ok\n");
        if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            CardSysChangeState(CARDSYS_STATE_SAVING);
        } else {
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    case MEMCARD_RESULT_INSSPACE:
        if (pG->fileExists) {
            CardSysChangeState(CARDSYS_STATE_SAVING);
        } else {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    default:
        printf("Space check failed\n");
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        break;
    }
}

/*
================
CardSysLoading

Waits until the game is loaded. Saving loads it first
================
*/
void CardSysLoading(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetResult();

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        DebugPrintf(0xDFFFFFFF, "Loading Successful\n");
        if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            CardSysChangeState(CARDSYS_STATE_CHECKING_SPACE);
        } else {
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    case MEMCARD_RESULT_BAD_CHECKSUM:
        if (pG->mode == CARDSYS_MODE_LOAD) {
            pG->finalResult = CARDSYS_RESULT_FAILED;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        } else {
            CardSysChangeState(CARDSYS_STATE_DELETING);
        }
        break;

    default:
        printf("Loading Failed\n");
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        break;
    }
}

/*
================
CardSysSaving

Waits until the game is saved
================
*/
void CardSysSaving(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetResult();

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        DebugPrintf(0xDFFFFFFF, "Saving Successful\n");
        pG->finalResult = CARDSYS_RESULT_SUCCESS;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        break;

    default:
        printf("Saving Failed\n");
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        break;
    }
}

/*
================
CardSysFormatQ

Asks whether to format the card
================
*/
void CardSysFormatQ(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_OK;
    } else if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        pG->memCardResult = MEMCARD_RESULT_NOT_FORMATTED;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        CardSysChangeState(CARDSYS_STATE_FORMAT_CONFIRM);
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysFormatConfirm

Asks again whether to format the card
================
*/
void CardSysFormatConfirm(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    } else if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_OK;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        pG->memCardResult = MEMCARD_RESULT_NOT_FORMATTED;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        pG->fileExists = false;
        CardSlotReset();
        CardSysChangeState(CARDSYS_STATE_FORMATTING);
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysFormatting

Waits until the card is formatted
================
*/
void CardSysFormatting(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetResult();

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            CardSysChangeState(CARDSYS_STATE_SAVING);
        } else {
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
            CardSysChangeState(CARDSYS_STATE_IDLE);
        }
        break;

    default:
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        break;
    }
}

/*
================
CardSysDeleteQ

Asks whether to delete the saved game
================
*/
void CardSysDeleteQ(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_OK;
    } else if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->memCardResult = MEMCARD_RESULT_BAD_CHECKSUM;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        CardSysChangeState(CARDSYS_STATE_DELETING);
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysDashboardConfirm

Asks whether to go to the dashboard of the Xbox
================
*/
void CardSysDashboardConfirm(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_OK;
    } else if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        pG->finalResult = CARDSYS_RESULT_FAILED;
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->memCardResult = MEMCARD_RESULT_INSSPACE;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        CardSysLaunchDashboard();
        while (1) {
        }
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysDeleting

Waits until the saved game is deleted
================
*/
void CardSysDeleting(void)
{
    sCardSysClass *pG = &gCardSysVar;

    pG->memCardResult = CardSlotGetResult();

    switch (pG->memCardResult) {
    case MEMCARD_RESULT_NOT_READY:
        break;

    case MEMCARD_RESULT_READY:
        if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            CardSysChangeState(CARDSYS_STATE_SAVING);
        } else {
            CardSlotReset();
            CardSysChangeState(CARDSYS_STATE_IDLE);
            pG->finalResult = CARDSYS_RESULT_SUCCESS;
        }
        break;

    default:
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        break;
    }
}

/*
================
CardSysChooseFile

Lets the player choose a slot
================
*/
void CardSysChooseFile(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_OK;
    } else if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    } else if (ANY_PAD_HIT(PAD_DPAD_DOWN)) {
        if (pG->slotNum < (s32) gCardSlotVar.numSlots - 1) {
            pG->slotNum++;
        }
    } else if (ANY_PAD_HIT(PAD_STICK1_DOWN)) {
        if (pG->slotNum < (s32) gCardSlotVar.numSlots - 1) {
            pG->slotNum++;
        }
    } else if (ANY_PAD_HIT(PAD_DPAD_UP)) {
        if (pG->slotNum > 0) {
            pG->slotNum--;
        }
    } else if (ANY_PAD_HIT(PAD_STICK1_DOWN)) {
        // BUG: this should be PAD_STICK1_UP, as in CardSysOverwriteConfirm. The stick can't move up here
        if (pG->slotNum > 0) {
            pG->slotNum--;
        }
    }

    if (pG->slotNum < 0) {
        pG->slotNum = 0;
    }
    if (pG->slotNum >= (s32) gCardSlotVar.numSlots) {
        pG->slotNum = gCardSlotVar.numSlots - 1;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        pG->memCardResult = MEMCARD_RESULT_FAILED;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        CardSysChangeState(CARDSYS_STATE_OVERWRITE_CONFIRM);
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysOverwriteConfirm

Asks whether to overwrite the slot, which can still be changed
================
*/
void CardSysOverwriteConfirm(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (ANY_PAD_HIT(PAD_CROSS)) {
        pG->input = CARDSYS_INPUT_OK;
    } else if (ANY_PAD_HIT(PAD_TRIANGLE)) {
        pG->input = CARDSYS_INPUT_CANCEL;
    } else if (ANY_PAD_HIT(PAD_DPAD_DOWN)) {
        if (pG->slotNum < (s32) gCardSlotVar.numSlots - 1) {
            pG->slotNum++;
        }
    } else if (ANY_PAD_HIT(PAD_STICK1_DOWN)) {
        if (pG->slotNum < (s32) gCardSlotVar.numSlots - 1) {
            pG->slotNum++;
        }
    } else if (ANY_PAD_HIT(PAD_DPAD_UP)) {
        if (pG->slotNum > 0) {
            pG->slotNum--;
        }
    } else if (ANY_PAD_HIT(PAD_STICK1_UP)) {
        if (pG->slotNum > 0) {
            pG->slotNum--;
        }
    }

    if (pG->slotNum < 0) {
        pG->slotNum = 0;
    }
    if (pG->slotNum >= (s32) gCardSlotVar.numSlots) {
        pG->slotNum = gCardSlotVar.numSlots - 1;
    }

    if (pG->input == CARDSYS_INPUT_CANCEL) {
        CardSysChangeState(CARDSYS_STATE_IDLE);
        pG->finalResult = CARDSYS_RESULT_FAILED;
        pG->memCardResult = MEMCARD_RESULT_FAILED;
    } else if (pG->input == CARDSYS_INPUT_OK) {
        CardSysChangeState(CARDSYS_STATE_SAVING);
    }

    if (CardSlotGetState(0) == MEMCARD_RESULT_NO_CARD) {
        CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
    }
}

/*
================
CardSysLastError

The message about how the last action ended, and the buttons that go with it
================
*/
s32 CardSysLastError(void)
{
    sCardSysClass *pG = &gCardSysVar;
    s32 failed;
    s32 success;
    s32 nextMessage;

    switch (pG->mode) {
    case CARDSYS_MODE_SAVE:
    case CARDSYS_MODE_AUTOSAVE:
        if (pG->memCardResult == MEMCARD_RESULT_INSSPACE) {
            failed = CARDSYS_MSG_NO_SPACE;
        } else if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            failed = CARDSYS_MSG_NO_CARD;
        } else {
            failed = CARDSYS_MSG_FAILED_SAVE;
        }
        success = CARDSYS_MSG_SUCCESS_SAVE;
        break;

    case CARDSYS_MODE_LOAD:
        if (pG->memCardResult == MEMCARD_RESULT_NOFILE) {
            failed = CARDSYS_MSG_NO_FILE;
        } else if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            failed = CARDSYS_MSG_NO_CARD;
        } else {
            failed = CARDSYS_MSG_FAILED_LOAD;
        }
        success = CARDSYS_MSG_SUCCESS_LOAD;
        break;

    case CARDSYS_MODE_BOOT_CHECK_FIND_FILE:
        if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            failed = CARDSYS_MSG_AUTOSAVE_WARN_NO_CARD;
        } else if (pG->memCardResult == MEMCARD_RESULT_INSSPACE) {
            failed = CARDSYS_MSG_AUTOSAVE_WARN_NO_SPACE;
        } else if (pG->memCardResult == MEMCARD_RESULT_WRONGDEVICE) {
            failed = CARDSYS_MSG_NGC_AUTOSAVE_WRONG_DEVICE;
        } else {
            failed = CARDSYS_MSG_AUTOSAVE_WARN;
        }
        success = CARDSYS_MSG_AUTOSAVE_WARN;
        break;

    case CARDSYS_MODE_UNFORMAT:
        failed = CARDSYS_MSG_FAILED;
        success = CARDSYS_MSG_SUCCESS_FORMAT;
        break;

    case CARDSYS_MODE_FORMAT:
        if (pG->memCardResult == MEMCARD_RESULT_NOFILE) {
            failed = CARDSYS_MSG_NO_FILE;
        } else if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            failed = CARDSYS_MSG_NO_CARD;
        } else {
            failed = CARDSYS_MSG_FAILED_FORMAT;
        }
        success = CARDSYS_MSG_SUCCESS_FORMAT;
        break;

    case CARDSYS_MODE_DELETE:
        if (pG->memCardResult == MEMCARD_RESULT_NOFILE) {
            failed = CARDSYS_MSG_NO_FILE;
        } else if (pG->memCardResult == MEMCARD_RESULT_NO_CARD) {
            failed = CARDSYS_MSG_NO_CARD;
        } else {
            failed = CARDSYS_MSG_FAILED_DELETE;
        }
        success = CARDSYS_MSG_SUCCESS_DELETE;
        break;

    default:
        failed = -1;
        success = -1;
        break;
    }

    if (pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
        if (!pG->bShowBootMsgs) {
            pG->selectButton = CARDSYS_MSG_IDLE;
            pG->backButton = CARDSYS_MSG_IDLE;
            return CARDSYS_MSG_IDLE;
        }

        if (pG->finalResult == CARDSYS_RESULT_SUCCESS) {
            pG->selectButton = CARDSYS_MSG_CONTINUE;
            pG->backButton = CARDSYS_MSG_IDLE;
            return success;
        } else {
            pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
            pG->backButton = CARDSYS_MSG_RETRY;
            return failed;
        }
    }

    switch (pG->prevState) {
    case CARDSYS_STATE_IDLE:
        nextMessage = CARDSYS_MSG_IDLE;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        break;

    case CARDSYS_STATE_FORMAT_Q:
    case CARDSYS_STATE_FORMAT_CONFIRM:
        nextMessage = CARDSYS_MSG_UNFORMATTED;
        pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
        pG->backButton = CARDSYS_MSG_RETRY;
        break;

    case CARDSYS_STATE_CHOOSE_FILE:
    case CARDSYS_STATE_OVERWRITE_CONFIRM:
        nextMessage = CARDSYS_MSG_SAVE_CANCELLED;
        pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
        pG->backButton = CARDSYS_MSG_RETRY;
        pG->extraButton = CARDSYS_MSG_IDLE;
        break;

    case CARDSYS_STATE_FORMATTING:
        if (pG->mode == CARDSYS_MODE_FORMAT) {
            if (pG->memCardResult == MEMCARD_RESULT_READY) {
                pG->selectButton = CARDSYS_MSG_CONTINUE;
                pG->backButton = CARDSYS_MSG_IDLE;
                nextMessage = CARDSYS_MSG_SUCCESS_FORMAT;
            } else {
                nextMessage = CARDSYS_MSG_FAILED_FORMAT;
                pG->selectButton = CARDSYS_MSG_CONTINUE;
                pG->backButton = CARDSYS_MSG_RETRY;
            }
        } else {
            nextMessage = CARDSYS_MSG_FAILED_FORMAT;
            pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
            pG->backButton = CARDSYS_MSG_RETRY;
        }
        break;

    case CARDSYS_STATE_DELETING:
        if (pG->mode == CARDSYS_MODE_LOAD) {
            if (pG->memCardResult == MEMCARD_RESULT_READY) {
                nextMessage = CARDSYS_MSG_SUCCESS_DELETE;
                pG->selectButton = CARDSYS_MSG_CONTINUE;
                pG->backButton = CARDSYS_MSG_RETRY;
            } else {
                nextMessage = CARDSYS_MSG_FAILED_DELETE;
                pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
                pG->backButton = CARDSYS_MSG_RETRY;
            }
            break;
        } else if (pG->mode == CARDSYS_MODE_DELETE) {
            pG->selectButton = CARDSYS_MSG_CONTINUE;
            if (pG->memCardResult == MEMCARD_RESULT_READY) {
                nextMessage = CARDSYS_MSG_SUCCESS_DELETE;
            } else {
                pG->backButton = CARDSYS_MSG_RETRY;
                nextMessage = CARDSYS_MSG_FAILED_DELETE;
            }
            break;
        }
        // fall through

    default:
        if (pG->memCardResult == MEMCARD_RESULT_READY) {
            nextMessage = success;
            if (pG->mode == CARDSYS_MODE_LOAD || pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
                pG->selectButton = CARDSYS_MSG_IDLE;
                pG->backButton = CARDSYS_MSG_IDLE;
            } else {
                pG->selectButton = CARDSYS_MSG_CONTINUE;
                pG->backButton = CARDSYS_MSG_IDLE;
            }
        } else if (pG->memCardResult == MEMCARD_RESULT_IOERROR) {
            nextMessage = CARDSYS_MSG_NGC_CARD_CORRUPT;
            pG->backButton = CARDSYS_MSG_RETRY;
            if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE || pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
                pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
            } else {
                pG->selectButton = CARDSYS_MSG_CONTINUE;
            }
        } else if (pG->memCardResult == MEMCARD_RESULT_WRONGDEVICE) {
            nextMessage = CARDSYS_MSG_NGC_WRONG_DEVICE;
            pG->backButton = CARDSYS_MSG_RETRY;
            if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE || pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
                pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
            } else {
                pG->selectButton = CARDSYS_MSG_CONTINUE;
            }
        } else {
            nextMessage = failed;
            if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE || pG->mode == CARDSYS_MODE_BOOT_CHECK_FIND_FILE) {
                pG->selectButton = CARDSYS_MSG_CONTINUE_WITHOUT_SAVING;
            } else {
                pG->selectButton = CARDSYS_MSG_CONTINUE;
            }
            pG->backButton = CARDSYS_MSG_RETRY;
        }
        break;
    }

    return nextMessage;
}

/*
================
CardSysGetMessageNum

The message to show
================
*/
eCardSysMessage CardSysGetMessageNum(void)
{
    sCardSysClass *pG = &gCardSysVar;

    return pG->messageNum;
}

/*
================
CardSysGetExtraButtonLabel

The label of the third button
================
*/
eCardSysMessage CardSysGetExtraButtonLabel(void)
{
    sCardSysClass *pG = &gCardSysVar;

    return pG->extraButton;
}

/*
================
CardSysGetSelectButtonLabel

The label of CROSS
================
*/
eCardSysMessage CardSysGetSelectButtonLabel(void)
{
    sCardSysClass *pG = &gCardSysVar;

    return pG->selectButton;
}

/*
================
CardSysGetBackButtonLabel

The label of TRIANGLE
================
*/
eCardSysMessage CardSysGetBackButtonLabel(void)
{
    sCardSysClass *pG = &gCardSysVar;

    return pG->backButton;
}

/*
================
CardSysDoesFileExist

Whether there is a saved game on the card
================
*/
bool CardSysDoesFileExist(void)
{
    return gCardSysVar.fileExists;
}

/*
================
CardSysMachine

Runs the state's function and says how the whole action ended, once it has and the player has read the message
================
*/
eCardSysResult CardSysMachine(void)
{
    sCardSysClass *pG = &gCardSysVar;

    if (pG->nextState != pG->state) {
        if (!CardSysDoChangeState(pG->nextState)) {
            if (pG->state != CARDSYS_STATE_CHECKING_CARD) {
                return CARDSYS_RESULT_NOT_READY;
            }

            pG->prevState = CARDSYS_STATE_IDLE;
            CardSysDoChangeState(CARDSYS_STATE_CHECKING_CARD);
        }
    }

    if (pG->prevMessageNum != pG->messageNum) {
        pG->stateTimer = GetTimeMS();
        pG->prevMessageNum = pG->messageNum;
    }

    switch (pG->state) {
    case CARDSYS_STATE_IDLE:
        pG->messageNum = CardSysLastError();
        CardSysIdleFunc();
        break;

    case CARDSYS_STATE_CHECKING_CARD:
        pG->messageNum = CARDSYS_MSG_CHECKING;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysChecking();
        break;

    case CARDSYS_STATE_CHECKING_SPACE:
        pG->messageNum = CARDSYS_MSG_CHECKING;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysCheckSpace();
        break;

    case CARDSYS_STATE_FIND_FILE:
        pG->messageNum = CARDSYS_MSG_CHECKING;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysFindFile();
        break;

    case CARDSYS_STATE_FORMAT_Q:
        pG->messageNum = CARDSYS_MSG_FORMAT_Q;
        pG->selectButton = CARDSYS_MSG_CANCEL;
        pG->backButton = CARDSYS_MSG_CONFIRM;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysFormatQ();
        break;

    case CARDSYS_STATE_FORMAT_CONFIRM:
        pG->messageNum = CARDSYS_MSG_CONFIRM_FORMAT;
        pG->selectButton = CARDSYS_MSG_CONFIRM;
        pG->backButton = CARDSYS_MSG_CANCEL;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysFormatConfirm();
        break;

    case CARDSYS_STATE_FORMATTING:
    case CARDSYS_STATE_UNFORMATTING:
        pG->messageNum = CARDSYS_MSG_FORMATTING;
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysFormatting();
        break;

    case CARDSYS_STATE_SAVING:
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        if (pG->bAutoSave) {
            pG->messageNum = CARDSYS_MSG_AUTOSAVING;
        } else {
            pG->messageNum = CARDSYS_MSG_SAVING;
        }
        CardSysSaving();
        break;

    case CARDSYS_STATE_LOADING:
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        if (pG->mode == CARDSYS_MODE_SAVE || pG->mode == CARDSYS_MODE_AUTOSAVE) {
            pG->messageNum = CARDSYS_MSG_CHECKING;
        } else {
            pG->messageNum = CARDSYS_MSG_LOADING;
        }
        CardSysLoading();
        break;

    case CARDSYS_STATE_DELETE_Q:
        pG->selectButton = CARDSYS_MSG_CONFIRM;
        pG->backButton = CARDSYS_MSG_CANCEL;
        pG->extraButton = CARDSYS_MSG_IDLE;
        pG->messageNum = CARDSYS_MSG_DELETE_Q;
        CardSysDeleteQ();
        break;

    case CARDSYS_STATE_DELETING:
        pG->selectButton = CARDSYS_MSG_IDLE;
        pG->backButton = CARDSYS_MSG_IDLE;
        pG->extraButton = CARDSYS_MSG_IDLE;
        if (pG->mode == CARDSYS_MODE_LOAD || pG->mode == CARDSYS_MODE_DELETE) {
            pG->messageNum = CARDSYS_MSG_DELETING;
        } else if (pG->bAutoSave) {
            pG->messageNum = CARDSYS_MSG_AUTOSAVING;
        } else {
            pG->messageNum = CARDSYS_MSG_SAVING;
        }
        CardSysDeleting();
        break;

    case CARDSYS_STATE_CHOOSE_FILE:
        pG->selectButton = CARDSYS_MSG_CONFIRM;
        pG->backButton = CARDSYS_MSG_CANCEL;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysChooseFile();
        break;

    case CARDSYS_STATE_OVERWRITE_CONFIRM:
        pG->messageNum = CARDSYS_MSG_CONFIRM_OVERWRITE;
        pG->selectButton = CARDSYS_MSG_CONFIRM;
        pG->backButton = CARDSYS_MSG_CANCEL;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysOverwriteConfirm();
        break;

    case CARDSYS_STATE_DASHBOARD_CONFIRM:
        pG->messageNum = CARDSYS_MSG_XBOX_CONFIRM_DASHBOARD;
        pG->selectButton = CARDSYS_MSG_CONFIRM;
        pG->backButton = CARDSYS_MSG_CANCEL;
        pG->extraButton = CARDSYS_MSG_IDLE;
        CardSysDashboardConfirm();
        break;
    }

    if (pG->state == CARDSYS_STATE_IDLE && pG->selectButton == CARDSYS_MSG_IDLE && pG->backButton == CARDSYS_MSG_IDLE) {
        return pG->finalResult;
    }

    return CARDSYS_RESULT_NOT_READY;
}
