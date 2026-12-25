// Script.c -- the script interpreter: evaluates expressions and calls the game's functions

#include "common.h"
#include "input/inc/input.h"

static s32 ScriptNOP(void);
static s32 ScriptGoto(void);
static s32 ScriptGosub(void);
static s32 ScriptResume(void);
static s32 ScriptIf(void);
static s32 ScriptElse(void);
static s32 ScriptWhile(void);
static s32 ScriptEndWhile(void);
static s32 ScriptUntil(void);
static s32 ScriptSwitch(void);
static s32 ScriptEndSwitch(void);
static s32 ScriptCase(void);
static s32 ScriptDefault(void);
static s32 ScriptBreak(void);
static s32 ScriptSet(void);
static s32 ScriptEnd(void);
static s32 ScriptCallInteger(void);
static s32 ScriptEvalIntegerExpression(void);
static f32 ScriptEvalFloatExpression(void);
static inline void ScriptPackageParameters(sScript *pCalledScript, sScript *pParameters, u8 *pOutput);
static inline void ScriptCopybackParameters(sScript *pOldScript, u8 *pInput);

u8 gScriptNumParams[6] = { 0, 0, 0, 1, 2 };
// by eScriptCommand
sScriptCommand gScriptCommand[SCRIPT_MAX_COMMANDS] = {
    { ScriptNOP },
    { ScriptNOP },
    { ScriptEnd },
    { ScriptIf },
    { ScriptElse },
    { ScriptNOP },
    { ScriptSwitch },
    { ScriptEndSwitch },
    { ScriptCase },
    { ScriptDefault },
    { ScriptBreak },
    { ScriptWhile },
    { ScriptEndWhile },
    { ScriptNOP },
    { ScriptUntil },
    { ScriptGoto },
    { ScriptGosub },
    { NULL },
    { ScriptResume },
    { ScriptCallInteger },
    { ScriptSet }
};
sScriptFnResHeader *gpScriptFnResHeader = NULL;
sScriptClass gScriptVar;

/*
================
ScriptInit

Loads the table of the functions that scripts can call, and clears the variables of the game
================
*/
void ScriptInit(int initVersion)
{
    sScriptClass *pScriptVars = &gScriptVar;

    switch (initVersion) {
    case 1:
        ResLoad("Script.TPC", (void **) &pScriptVars->pScriptFnResHeader, 0);
        break;
    case 2:
        ResLoad("Script.TPR", (void **) &pScriptVars->pScriptFnResHeader, 0);
        gpScriptFnResHeader = pScriptVars->pScriptFnResHeader;
        break;
    case 3:
        break;
    }

    pScriptVars->pGameVars = gpScriptFnResHeader->pGameVars;
    pScriptVars->pGameVarStruct = (sScriptGameVars *) gpScriptFnResHeader->pGameVars;

    memset(pScriptVars->pGameVars, 0, gpScriptFnResHeader->numberOfGameVars * sizeof(uScriptVariable));
}

/*
================
ScriptLevelInit

Prepares the variables of the level, and the memory for the scripts' stacks
================
*/
void ScriptLevelInit(void)
{
    sScriptClass *pScriptVars = &gScriptVar;

    pScriptVars->pLevelVars = gpScriptFnResHeader->pLevelVars;
    pScriptVars->pLevelVarStruct = (sScriptLevelVars *) gpScriptFnResHeader->pLevelVars;

    memset(pScriptVars->pLevelVars, 0, gpScriptFnResHeader->numberOfLevelVars * sizeof(uScriptVariable));

    MemFragPoolCreate(&pScriptVars->pPool, 10, 50, sizeof(sScriptStack) + SCRIPT_MAX_STACK_SIZE, 0);
}

/*
================
ScriptLevelTerm

Frees the memory for the stacks
================
*/
void ScriptLevelTerm(void)
{
    sScriptClass *pScriptVars = &gScriptVar;

    if (pScriptVars->pPool) {
        MemFragPoolDelete(&pScriptVars->pPool);
    }
}

/*
================
ScriptTerm

Frees the table
================
*/
void ScriptTerm(void)
{
    sScriptClass *pScriptVars = &gScriptVar;

    if (pScriptVars->pScriptFnResHeader) {
        ResFree((void **) &pScriptVars->pScriptFnResHeader);
    }

    if (pScriptVars->pScriptFnResHeader) {
        ResFree((void **) &pScriptVars->pScriptFnResHeader);
    }
}

/*
================
ScriptExecute

Runs a script to its end. The first byte of a script is the number of its parameters
================
*/
void ScriptExecute(sScriptInstance *pScriptInst, sScript *pScript)
{
    sScriptExecution *pScriptExec = &pScriptInst->execution;
    eScriptCommand command;
    sScriptClass *pScriptVars;
    sScriptStack *pStack;

    pScriptVars = &gScriptVar;

    pStack = MemFragCreate(pScriptVars->pPool);

    memset(pStack, 0, sizeof(sScriptStack) + SCRIPT_MAX_STACK_SIZE);

    pScriptExec->bComplete = false;
    pScriptExec->pScript = &pScript[1];
    pScriptExec->pStack = (u8 *) pStack;

    pStack->pPrevParams = NULL;
    pStack->pPrevScript = NULL;
    pStack->pPrevStack = NULL;

    pScriptVars->pInstance = pScriptInst;
    pScriptVars->pExecution = pScriptExec;
    pScriptVars->pParameters = NULL;

    do {
        command = *pScriptExec->pScript;

        gScriptCommand[command].pFunction();
    } while (pScriptExec->bComplete == false);
}

/*
================
ScriptNOP

Does nothing: for the commands that only mark a place
================
*/
static s32 ScriptNOP(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    return 0;
}

/*
================
ScriptGoto

Goes on with another script, and doesn't come back. Its parameters go on the stack of this one
================
*/
static s32 ScriptGoto(void)
{
    sScript *pGotoScript;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);

    pGotoScript = *(sScript **) pScriptExec->pScript;

    ScriptPackageParameters(pGotoScript, &pScriptExec->pScript[4], &pScriptExec->pStack[sizeof(sScriptStack)]);

    pScriptExec->pScript = pGotoScript;

    pScriptExec->pScript = &pScriptExec->pScript[*pScriptExec->pScript + 1];

    return 0;
}

/*
================
ScriptGosub

Runs another script, and goes on with this one after that
================
*/
static s32 ScriptGosub(void)
{
    sScript *pGosubScript;
    sScriptStack *pStack;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);

    pGosubScript = *(sScript **) pScriptExec->pScript;

    pStack = MemFragCreate(pScriptVars->pPool);
    if (!pStack) {
        return 0;
    }

    pStack->pPrevStack = (struct _sScriptStack *) pScriptExec->pStack;
    pStack->pPrevParams = pScriptExec->pScript;

    ScriptPackageParameters(pGosubScript, &pScriptExec->pScript[4], (u8 *) (pStack + 1));

    pStack->pPrevScript = pScriptExec->pScript;

    pScriptExec->pScript = pGosubScript;
    pScriptExec->pStack = (u8 *) pStack;

    pScriptExec->pScript = &pScriptExec->pScript[*pScriptExec->pScript + 1];

    return 0;
}

/*
================
ScriptResume

Does nothing
================
*/
static s32 ScriptResume(void)
{
    return 0;
}

/*
================
ScriptIf

Goes to the else block if the condition is 0. The byte behind the command is how far away that is
================
*/
static s32 ScriptIf(void)
{
    int result;
    sScript *pElseScript;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pElseScript = &pScriptExec->pScript[pScriptExec->pScript[1]] + 1;

    pScriptExec->pScript += 2;

    result = ScriptEvalIntegerExpression();

    if (result == 0) {
        pScriptExec->pScript = pElseScript;
    }

    return 0;
}

/*
================
ScriptElse

Stands at the end of the first block, and jumps over the else block
================
*/
static s32 ScriptElse(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript = &pScriptExec->pScript[pScriptExec->pScript[1] + 1];

    return 0;
}

/*
================
ScriptWhile

Leaves the loop if the condition is 0
================
*/
static s32 ScriptWhile(void)
{
    int result;
    sScript *pEndWhileScript;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pEndWhileScript = &pScriptExec->pScript[pScriptExec->pScript[1]] + 1;

    pScriptExec->pScript += 2;

    result = ScriptEvalIntegerExpression();

    if (result == 0) {
        pScriptExec->pScript = pEndWhileScript;
    }

    return 0;
}

/*
================
ScriptEndWhile

Goes back to the start of the loop
================
*/
static s32 ScriptEndWhile(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript -= (pScriptExec->pScript[1] - 1);

    return 0;
}

/*
================
ScriptUntil

Goes back to the start of the loop if the condition is 0
================
*/
static s32 ScriptUntil(void)
{
    int result;
    sScript *pRepeatScript;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pRepeatScript = pScriptExec->pScript - pScriptExec->pScript[1];

    pScriptExec->pScript += 2;

    result = ScriptEvalIntegerExpression();

    if (result == 0) {
        pScriptExec->pScript = pRepeatScript;
    }

    return 0;
}

/*
================
ScriptSwitch

Notes the value that the cases are compared with. There can only be one at a time
================
*/
static s32 ScriptSwitch(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    pScriptVars->switchResult = ScriptEvalIntegerExpression();

    return 0;
}

/*
================
ScriptEndSwitch

Goes on behind the switch
================
*/
static s32 ScriptEndSwitch(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    return 0;
}

/*
================
ScriptCase

Goes to the next case if the value is another one
================
*/
static s32 ScriptCase(void)
{
    sScript *pCaseScript;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pCaseScript = &pScriptExec->pScript[pScriptExec->pScript[1]] + 1;

    pScriptExec->pScript += 2;

    if (pScriptVars->switchResult != ScriptEvalIntegerExpression()) {
        pScriptExec->pScript = pCaseScript;
    }

    return 0;
}

/*
================
ScriptDefault

Goes on with the block
================
*/
static s32 ScriptDefault(void)
{
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    // the byte behind the command is where the block ends
    pScriptExec->pScript += 2;

    return 0;
}

/*
================
ScriptBreak

Goes to the end of the switch or loop
================
*/
static s32 ScriptBreak(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;

    pScriptExec = pScriptVars->pExecution;

    pScriptExec->pScript++;

    pScriptExec->pScript = &pScriptExec->pScript[*pScriptExec->pScript];

    return 0;
}

/*
================
ScriptSet

Sets a variable to the value of an expression
================
*/
static s32 ScriptSet(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptInstance *pScriptInst;
    sScriptExecution *pScriptExec;
    u8 argType;
    u8 argument;

    pScriptInst = pScriptVars->pInstance;

    pScriptExec = pScriptVars->pExecution;

    argType = pScriptExec->pScript[1];
    argument = pScriptExec->pScript[2];

    pScriptExec->pScript += 3;

    if (argType & SCRIPT_TYPE_VARIABLE) {
        switch ((eScriptVarScope) (argType & 0xC)) {
        case SCRIPT_VARSCOPE_LEVEL:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT:
                pScriptVars->pLevelVars[argument].scInt = ScriptEvalIntegerExpression();
                break;
            case SCRIPT_SIZE_FLOAT:
                pScriptVars->pLevelVars[argument].scFloat = ScriptEvalFloatExpression();
                break;
            }

            break;
        case SCRIPT_VARSCOPE_GAME:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT:
                pScriptVars->pGameVars[argument].scInt = ScriptEvalIntegerExpression();
                break;
            case SCRIPT_SIZE_FLOAT:
                pScriptVars->pGameVars[argument].scFloat = ScriptEvalFloatExpression();
                break;
            }
            break;
        case SCRIPT_VARSCOPE_OBJECT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 *pVar;

                pVar = (s32 *) &pScriptInst->pObjectVars[argument];

                *pVar = ScriptEvalIntegerExpression();
                break;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 *pVar;

                pVar = (f32 *) &pScriptInst->pObjectVars[argument];

                *pVar = ScriptEvalFloatExpression();
                break;
            }
            }

            break;
        case SCRIPT_VARSCOPE_SCRIPT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT:
                *(int *) &pScriptExec->pStack[argument] = ScriptEvalIntegerExpression();
                break;
            case SCRIPT_SIZE_FLOAT:
                *(float *) &pScriptExec->pStack[argument] = ScriptEvalFloatExpression();
                break;
            }
            break;
        }
    }

    return 0;
}

/*
================
ScriptEnd

Ends a script, and goes on with the one that called it
================
*/
static s32 ScriptEnd(void)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptExecution *pScriptExec;
    sScriptStack *pStack;

    pScriptExec = pScriptVars->pExecution;

    pStack = (sScriptStack *) pScriptExec->pStack;

    if (!pStack->pPrevStack) {
        pScriptExec->bComplete = true;

        pScriptExec->pScript = NULL;
    } else {
        pScriptExec->pStack = (u8 *) pStack->pPrevStack;

        ScriptCopybackParameters(pStack->pPrevParams, (u8 *) (pStack + 1));

        pScriptExec->pScript = pStack->pPrevScript;
    }

    MemFragDelete(pScriptVars->pPool, pStack);

    return 0;
}

/*
================
ScriptCallInteger

Calls a function of the game that returns a whole number
================
*/
static s32 ScriptCallInteger(void)
{
    u32 i;
    u32 numArguments;
    u32 functionNumber;
    s32 retVal;                                            // BUG: undefined if the function isn't registered
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;
    sScriptFnResDefinition *pScriptResFunc;
    sScriptParameters parameters;
    sScriptParameters *pScriptParams;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pScriptParams = &parameters;

    functionNumber = pScriptExec->pScript[1];
    numArguments = pScriptExec->pScript[2];

    pScriptExec->pScript += 3;

    pScriptResFunc = &gpScriptFnResHeader->pScriptFnResDefinitions[functionNumber];

    pScriptParams->numValidParams = numArguments;

    for (i = 0; i < numArguments; i++) {
        if (pScriptResFunc->varType[i] == SCRIPT_VARTYPE_INTEGER) {
            pScriptParams->uParameters.scInt[i] = ScriptEvalIntegerExpression();
        } else {
            pScriptParams->uParameters.scFloat[i] = ScriptEvalFloatExpression();
        }
    }

    if (pScriptResFunc->pFunctionCode) {
        retVal = pScriptResFunc->pFunctionCode(pScriptParams);
    }

    return retVal;
}

/*
================
ScriptCallFloat

Calls a function of the game that returns a float
================
*/
static f32 ScriptCallFloat(void)
{
    u32 i;
    u32 numArguments;
    u32 functionNumber;
    f32 retVal;
    sScriptClass *pScriptVars;
    sScriptExecution *pScriptExec;
    sScriptFnResDefinition *pScriptResFunc;
    sScriptParameters parameters;
    sScriptParameters *pScriptParams;

    pScriptVars = &gScriptVar;

    pScriptExec = pScriptVars->pExecution;

    pScriptParams = &parameters;

    functionNumber = pScriptExec->pScript[1];
    numArguments = pScriptExec->pScript[2];

    pScriptExec->pScript += 3;

    pScriptResFunc = &gpScriptFnResHeader->pScriptFnResDefinitions[functionNumber];

    pScriptParams->numValidParams = numArguments;

    for (i = 0; i < numArguments; i++) {
        if (pScriptResFunc->varType[i] == SCRIPT_VARTYPE_INTEGER) {
            pScriptParams->uParameters.scInt[i] = ScriptEvalIntegerExpression();
        } else {
            pScriptParams->uParameters.scFloat[i] = ScriptEvalFloatExpression();
        }
    }

    i = pScriptResFunc->pFunctionCode(pScriptParams);
    retVal = *(float *) &i;

    return retVal;
}

/*
================
ScriptEvalIntegerExpression

The value of an expression as a whole number. Operators stand in front of their operands. The byte at the start says what follows: an
operator (eScriptExpression), a value or a variable
================
*/
static s32 ScriptEvalIntegerExpression(void)
{
    u8 argType;
    u8 argument0;
    sScriptClass *pScriptVars;
    sScriptInstance *pScriptInst;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptInst = pScriptVars->pInstance;

    pScriptExec = pScriptVars->pExecution;

    argType = *pScriptExec->pScript;
    argument0 = pScriptExec->pScript[1];

    pScriptExec->pScript++;

    switch ((eScriptType) (argType & 0xC0)) {
    case SCRIPT_TYPE_VALUE:
        switch ((eScriptSize) (argType & 0x30)) {
        case SCRIPT_SIZE_8BIT:
            pScriptExec->pScript++;
            return argument0;
        case SCRIPT_SIZE_16BIT: {
            u16 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 1) & 0xFFFFFFFE);
            argument = *(u16 *) pScriptExec->pScript;
            pScriptExec->pScript += 2;
            return argument;
        }
        case SCRIPT_SIZE_32BIT: {
            s32 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);
            argument = *(s32 *) pScriptExec->pScript;
            pScriptExec->pScript += 4;
            return argument;
        }
        case SCRIPT_SIZE_FLOAT: {
            f32 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);
            argument = *(f32 *) pScriptExec->pScript;
            pScriptExec->pScript += 4;
            return (int) argument;
        }
        }

        break;
    case SCRIPT_TYPE_VARIABLE:
    case SCRIPT_TYPE_COPYBACK:
        switch ((eScriptVarScope) (argType & 0xC)) {
        case SCRIPT_VARSCOPE_LEVEL:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pLevelVars[argument0].scInt;

                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pLevelVars[argument0].scFloat;
                return (int) temp;
            }
            }
            break;
        case SCRIPT_VARSCOPE_GAME:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pGameVars[argument0].scInt;
                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pGameVars[argument0].scFloat;

                return (int) temp;
            }
            }
            break;
        case SCRIPT_VARSCOPE_OBJECT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 *pVar;

                pVar = (s32 *) &pScriptInst->pObjectVars[argument0];

                pScriptExec->pScript++;

                return *pVar;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 *pVar;

                pVar = (f32 *) &pScriptInst->pObjectVars[argument0];

                pScriptExec->pScript++;

                return (int) *pVar;
            }
            }
            break;
        case SCRIPT_VARSCOPE_SCRIPT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;

                temp = *(s32 *) &pScriptExec->pStack[argument0];

                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;

                temp = *(f32 *) &pScriptExec->pStack[argument0];

                return (int) temp;
            }
            }
            break;
        }
        break;
    case SCRIPT_TYPE_OPERATOR: {
        s32 op0;
        s32 op1;

        switch (argType) {
        case SCRIPT_ADD:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 + op1;
        case SCRIPT_SUB:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 - op1;
        case SCRIPT_MUL:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 * op1;
        case SCRIPT_DIV:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 / op1;
        case SCRIPT_MOD:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 % op1;
        case SCRIPT_INC:
            op0 = ScriptEvalIntegerExpression();
            return op0 + 1;
        case SCRIPT_DEC:
            op0 = ScriptEvalIntegerExpression();
            return op0 - 1;
        case SCRIPT_UNARYPLUS:
            op0 = ScriptEvalIntegerExpression();
            return op0;
        case SCRIPT_UNARYMINUS:
            op0 = ScriptEvalIntegerExpression();
            return -op0;
        case SCRIPT_NEG:
            op0 = ScriptEvalIntegerExpression();
            return ~op0;
        case SCRIPT_NOT:
            op0 = ScriptEvalIntegerExpression();
            return op0 == 0;
        case SCRIPT_BOR:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 | op1;
        case SCRIPT_BAND:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 & op1;
        case SCRIPT_XOR:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 ^ op1;
        case SCRIPT_LSHIFT:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 << op1;
        case SCRIPT_RSHIFT:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 >> op1;
        case SCRIPT_OR:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 || op1;
        case SCRIPT_AND:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 && op1;
        case SCRIPT_GT:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 > op1;
        case SCRIPT_GTEQ:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 >= op1;
        case SCRIPT_EQ:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 == op1;
        case SCRIPT_NE:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 != op1;
        case SCRIPT_LT:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 < op1;
        case SCRIPT_LTEQ:
            op0 = ScriptEvalIntegerExpression();
            op1 = ScriptEvalIntegerExpression();
            return op0 <= op1;
        case SCRIPT_FUNC:
            pScriptExec->pScript--;
            return ScriptCallInteger();
        }
        break;
    }
    }

    return 0;
}

/*
================
ScriptEvalFloatExpression

The value of an expression as a float
================
*/
static f32 ScriptEvalFloatExpression(void)
{
    u8 argType;
    u8 argument0;
    sScriptClass *pScriptVars;
    sScriptInstance *pScriptInst;
    sScriptExecution *pScriptExec;

    pScriptVars = &gScriptVar;

    pScriptInst = pScriptVars->pInstance;

    pScriptExec = pScriptVars->pExecution;

    argType = *pScriptExec->pScript;
    argument0 = pScriptExec->pScript[1];

    pScriptExec->pScript++;

    switch ((eScriptType) (argType & 0xC0)) {
    case SCRIPT_TYPE_VALUE:
        switch ((eScriptSize) (argType & 0x30)) {
        case SCRIPT_SIZE_32BIT: {
            s32 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);
            argument = *(s32 *) pScriptExec->pScript;
            pScriptExec->pScript += 4;
            return argument;
        }
        case SCRIPT_SIZE_FLOAT: {
            f32 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 3) & 0xFFFFFFFC);
            argument = *(f32 *) pScriptExec->pScript;
            pScriptExec->pScript += 4;
            return argument;
        }
        case SCRIPT_SIZE_8BIT:
            pScriptExec->pScript++;
            return argument0;
        case SCRIPT_SIZE_16BIT: {
            u16 argument;

            pScriptExec->pScript = (sScript *) ((int) (pScriptExec->pScript + 1) & 0xFFFFFFFE);
            argument = *(u16 *) pScriptExec->pScript;
            pScriptExec->pScript += 2;
            return argument;
        }
        }

        break;
    case SCRIPT_TYPE_VARIABLE:
    case SCRIPT_TYPE_COPYBACK:
        switch ((eScriptVarScope) (argType & 0xC)) {
        case SCRIPT_VARSCOPE_LEVEL:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pLevelVars[argument0].scInt;

                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pLevelVars[argument0].scFloat;
                return temp;
            }
            }
            break;
        case SCRIPT_VARSCOPE_GAME:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pGameVars[argument0].scInt;

                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;
                temp = pScriptVars->pGameVars[argument0].scFloat;

                return temp;
            }
            }
            break;
        case SCRIPT_VARSCOPE_OBJECT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 *pVar;

                pVar = (s32 *) &pScriptInst->pObjectVars[argument0];

                pScriptExec->pScript++;

                return *pVar;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 *pVar;

                pVar = (f32 *) &pScriptInst->pObjectVars[argument0];

                pScriptExec->pScript++;

                return *pVar;
            }
            }
            break;
        case SCRIPT_VARSCOPE_SCRIPT:
            switch ((eScriptSize) (argType & 0x30)) {
            case SCRIPT_SIZE_32BIT: {
                s32 temp;

                pScriptExec->pScript++;

                temp = *(s32 *) &pScriptExec->pStack[argument0];

                return temp;
            }
            case SCRIPT_SIZE_FLOAT: {
                f32 temp;

                pScriptExec->pScript++;

                temp = *(f32 *) &pScriptExec->pStack[argument0];

                return temp;
            }
            }
            break;
        }
        break;
    case SCRIPT_TYPE_OPERATOR: {
        f32 op0;
        f32 op1;

        // the operators that floats have: no modulus, no bits, no logic
        switch (argType) {
        case SCRIPT_ADD:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 + op1;
        case SCRIPT_SUB:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 - op1;
        case SCRIPT_MUL:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 * op1;
        case SCRIPT_DIV:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 / op1;
        case SCRIPT_INC:
            op0 = ScriptEvalFloatExpression();
            return op0 + 1.0f;
        case SCRIPT_DEC:
            op0 = ScriptEvalFloatExpression();
            return op0 - 1.0f;
        case SCRIPT_UNARYPLUS:
            op0 = ScriptEvalFloatExpression();
            return op0;
        case SCRIPT_UNARYMINUS:
            op0 = ScriptEvalFloatExpression();
            return -op0;
        case SCRIPT_GT:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 > op1 ? 1.0f : 0.0f;
        case SCRIPT_GTEQ:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 >= op1 ? 1.0f : 0.0f;
        case SCRIPT_EQ:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 == op1 ? 1.0f : 0.0f;
        case SCRIPT_NE:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 != op1 ? 1.0f : 0.0f;
        case SCRIPT_LT:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 < op1 ? 1.0f : 0.0f;
        case SCRIPT_LTEQ:
            op0 = ScriptEvalFloatExpression();
            op1 = ScriptEvalFloatExpression();
            return op0 <= op1 ? 1.0f : 0.0f;
        case SCRIPT_FUNC:
            pScriptExec->pScript--;
            return ScriptCallFloat();
        }
        break;
    }
    }

    return 0.0f;
}

/*
================
ScriptPackageParameters

Works out the parameters for another script, and puts them on its stack
================
*/
static void ScriptPackageParameters(sScript *pCalledScript, sScript *pParameters, u8 *pOutput)
{
    sScriptExecution *pScriptExec = gScriptVar.pExecution;
    u8 paramType;
    u8 numParameters;

    numParameters = *pParameters;

    pScriptExec->pScript = &pParameters[1];

    pCalledScript++;

    while (numParameters) {
        paramType = *pCalledScript;

        pCalledScript++;

        switch ((eScriptSize) (paramType & 0x30)) {
        case SCRIPT_SIZE_32BIT:
            pOutput = (u8 *) ((int) (pOutput + 3) & 0xFFFFFFFC);
            *(int *) pOutput = ScriptEvalIntegerExpression();
            pOutput += 4;
            break;
        case SCRIPT_SIZE_FLOAT:
            pOutput = (u8 *) ((int) (pOutput + 3) & 0xFFFFFFFC);
            *(float *) pOutput = ScriptEvalFloatExpression();
            pOutput += 4;
            break;
        }

        numParameters--;
    }
}

/*
================
ScriptCopybackParameters

Copies the parameters that a script has changed back to the variables of the one that called it
================
*/
static void ScriptCopybackParameters(sScript *pOldScript, u8 *pInput)
{
    sScriptClass *pScriptVars = &gScriptVar;
    sScriptInstance *pScriptInst;
    sScriptExecution *pScriptExec;
    s32 iValue;
    f32 fValue;
    u8 paramType;
    u8 numParameters;
    sScript *pScript;

    pScriptInst = pScriptVars->pInstance;

    pScriptExec = pScriptVars->pExecution;

    iValue = 0;

    fValue = 0.0f;

    pScript = *(sScript **) pOldScript;
    pOldScript += 4;

    numParameters = *pOldScript;

    pScript++;
    pOldScript++;

    pScriptExec->pScript = pOldScript;

    while (numParameters) {
        paramType = *pScript;

        pScript++;

        switch ((eScriptSize) (paramType & 0x30)) {
        case SCRIPT_SIZE_32BIT:
            pInput = (u8 *) ((int) (pInput + 3) & 0xFFFFFFFC);
            iValue = *(s32 *) pInput;
            pInput += 4;
            break;
        case SCRIPT_SIZE_FLOAT:
            pInput = (u8 *) ((int) (pInput + 3) & 0xFFFFFFFC);
            fValue = *(f32 *) pInput;
            pInput += 4;
            break;
        }

        if ((paramType & 0xC0) != SCRIPT_TYPE_COPYBACK) {
            ScriptEvalIntegerExpression();
        } else {
            u8 varType = *pScriptExec->pScript;
            u8 varIndex = pScriptExec->pScript[1];

            pScriptExec->pScript += 2;

            switch ((eScriptVarScope) (varType & 0xC)) {
            case SCRIPT_VARSCOPE_LEVEL:
                switch ((eScriptSize) (varType & 0x30)) {
                case SCRIPT_SIZE_32BIT:
                    pScriptVars->pLevelVars[varIndex].scInt = iValue;
                    break;
                case SCRIPT_SIZE_FLOAT:
                    pScriptVars->pLevelVars[varIndex].scFloat = fValue;
                    break;
                }
                break;
            case SCRIPT_VARSCOPE_GAME:
                switch ((eScriptSize) (varType & 0x30)) {
                case SCRIPT_SIZE_32BIT:
                    pScriptVars->pGameVars[varIndex].scInt = iValue;
                    break;
                case SCRIPT_SIZE_FLOAT:
                    pScriptVars->pGameVars[varIndex].scFloat = fValue;
                    break;
                }
                break;
            case SCRIPT_VARSCOPE_OBJECT:
                switch ((eScriptSize) (varType & 0x30)) {
                case SCRIPT_SIZE_32BIT:
                    *(int *) &pScriptInst->pObjectVars[varIndex] = iValue;
                    break;
                case SCRIPT_SIZE_FLOAT:
                    *(float *) &pScriptInst->pObjectVars[varIndex] = fValue;
                    break;
                }
                break;
            case SCRIPT_VARSCOPE_SCRIPT:
                switch ((eScriptSize) (varType & 0x30)) {
                case SCRIPT_SIZE_32BIT:
                    *(int *) &pScriptExec->pStack[varIndex] = iValue;
                    break;
                case SCRIPT_SIZE_FLOAT:
                    *(float *) &pScriptExec->pStack[varIndex] = fValue;
                    break;
                }
                break;
            }
        }
        numParameters--;
    }
}

/*
================
ScriptRegisterFnBlock

Tells the scripts about a list of functions, which ends with NULL
================
*/
void ScriptRegisterFnBlock(void **ppFunctionCodeList)
{
    ScriptRegisterFnBlockAt(ppFunctionCodeList, 0);
}

/*
================
ScriptRegisterFnBlockAt

The same, from a certain number on
================
*/
void ScriptRegisterFnBlockAt(void **ppFunctionCodeList, int start)
{
    int index = 0;

    while (ppFunctionCodeList[index]) {
        ScriptRegisterFn(index + start, ppFunctionCodeList[index]);

        index++;
    }
}

/*
================
ScriptRegisterFn

Tells the scripts about a function
================
*/
void ScriptRegisterFn(int scriptFunctionIndex, void *pFunctionCode)
{
    gpScriptFnResHeader->pScriptFnResDefinitions[scriptFunctionIndex].pFunctionCode = pFunctionCode;
}

/*
================
ScriptTimedFunctionsInit

Empties the list of the scripts that run again and again
================
*/
void ScriptTimedFunctionsInit(void)
{
    int i;

    for (i = 0; i < 32; i++) {
        gScriptVar.scriptTimedFnList[i].delayMs = 0;
        gScriptVar.scriptTimedFnList[i].nextMs = 0;
        gScriptVar.scriptTimedFnList[i].pScriptCode = NULL;
    }
}

/*
================
ScriptAddTimedFunction

Has a script run every delayTime milliseconds. Returns its number, or -1 if the list is full
================
*/
int ScriptAddTimedFunction(u8 *pScriptCode, int delayTime, tTime time)
{
    int id = -1;
    int i;

    for (i = 0; i < 32; i++) {
        if (gScriptVar.scriptTimedFnList[i].delayMs == 0) {
            gScriptVar.scriptTimedFnList[i].delayMs = delayTime;
            gScriptVar.scriptTimedFnList[i].nextMs = time + delayTime;
            gScriptVar.scriptTimedFnList[i].pScriptCode = pScriptCode;
            id = i;
            break;
        }
    }

    return id;
}

/*
================
ScriptDeleteTimedFunction

Takes a script from the list, by its number. With a number below 0 it takes away that many entries of pScriptCode
================
*/
void ScriptDeleteTimedFunction(u8 *pScriptCode, int id)
{
    if (id >= 0) {
        gScriptVar.scriptTimedFnList[id].delayMs = 0;
        gScriptVar.scriptTimedFnList[id].nextMs = 0;
        gScriptVar.scriptTimedFnList[id].pScriptCode = NULL;
    } else {
        int i;
        int count;

        count = -id;

        for (i = 0; i < 32; i++) {
            if (gScriptVar.scriptTimedFnList[i].pScriptCode == pScriptCode) {
                gScriptVar.scriptTimedFnList[i].delayMs = 0;
                gScriptVar.scriptTimedFnList[i].nextMs = 0;
                gScriptVar.scriptTimedFnList[i].pScriptCode = NULL;
                count--;
                if (count == 0) {
                    break;
                }
            }
        }
    }
}

/*
================
ScriptProcessTimedFunctions

Runs the scripts of the list that are due
================
*/
void ScriptProcessTimedFunctions(tTime time)
{
    int i;

    for (i = 0; i < 32; i++) {
        if (gScriptVar.scriptTimedFnList[i].pScriptCode) {
            if (time > (int) gScriptVar.scriptTimedFnList[i].nextMs) {
                u8 *pScript = gScriptVar.scriptTimedFnList[i].pScriptCode;
                sScriptInstance scriptInst;
                sScriptClass *pScriptVars;

                pScriptVars = &gScriptVar;

                scriptInst.numObjectVars = 0;
                scriptInst.pObject = NULL;
                scriptInst.pObjectVars = NULL;

                // BUG: ScriptLevelInit makes the pool as well
                MemFragPoolCreate(&pScriptVars->pPool, 10, 50, sizeof(sScriptStack) + SCRIPT_MAX_STACK_SIZE, 0);

                ScriptLevelInit();

                ScriptExecute(&scriptInst, pScript);

                if (pScriptVars->pPool) {
                    MemFragPoolDelete(&pScriptVars->pPool);
                }

                ScriptLevelTerm();

                gScriptVar.scriptTimedFnList[i].nextMs += gScriptVar.scriptTimedFnList[i].delayMs;
            }
        }
    }
}

/*
================
ScriptFnDummy

Script function that does nothing
================
*/
void ScriptFnDummy(sScriptParameters *pIgnored)
{
}

/*
================
ScriptGetGameVar

The value of a variable of the game (eScriptGameVars)
================
*/
u32 ScriptGetGameVar(u32 eScriptGameVar)
{
    sScriptClass *pScriptVars = &gScriptVar;

    return pScriptVars->pGameVars[eScriptGameVar].scInt;
}

/*
================
ScriptGetLevelVar

The value of a variable of the level (eScriptLevelVars)
================
*/
u32 ScriptGetLevelVar(u32 eScriptLevelVar)
{
    sScriptClass *pScriptVars = &gScriptVar;

    return pScriptVars->pLevelVars[eScriptLevelVar].scInt;
}

/*
================
ScriptSetGameVar

Sets a variable of the game. Returns the old value
================
*/
u32 ScriptSetGameVar(u32 eScriptGameVar, u32 value)
{
    sScriptClass *pScriptVars = &gScriptVar;
    u32 previous;

    previous = pScriptVars->pGameVars[eScriptGameVar].scInt;
    pScriptVars->pGameVars[eScriptGameVar].scInt = value;
    return previous;
}

/*
================
ScriptSetLevelVar

Sets a variable of the level. Returns the old value
================
*/
u32 ScriptSetLevelVar(u32 eScriptLevelVar, u32 value)
{
    sScriptClass *pScriptVars = &gScriptVar;
    u32 previous;

    previous = pScriptVars->pLevelVars[eScriptLevelVar].scInt;
    pScriptVars->pLevelVars[eScriptLevelVar].scInt = value;
    return previous;
}

/*
================
ScriptGetGameVarF

ScriptGetGameVar for a float
================
*/
f32 ScriptGetGameVarF(u32 eScriptGameVar)
{
    sScriptClass *pScriptVars = &gScriptVar;

    return pScriptVars->pGameVars[eScriptGameVar].scFloat;
}

/*
================
ScriptGetLevelVarF

ScriptGetLevelVar for a float
================
*/
f32 ScriptGetLevelVarF(u32 eScriptLevelVar)
{
    sScriptClass *pScriptVars = &gScriptVar;

    return pScriptVars->pLevelVars[eScriptLevelVar].scFloat;
}

/*
================
ScriptSetGameVarF

ScriptSetGameVar for a float
================
*/
f32 ScriptSetGameVarF(u32 eScriptGameVar, f32 value)
{
    sScriptClass *pScriptVars = &gScriptVar;
    f32 previous;

    previous = pScriptVars->pGameVars[eScriptGameVar].scFloat;
    pScriptVars->pGameVars[eScriptGameVar].scFloat = value;
    return previous;
}

/*
================
ScriptSetLevelVarF

ScriptSetLevelVar for a float
================
*/
f32 ScriptSetLevelVarF(u32 eScriptLevelVar, f32 value)
{
    sScriptClass *pScriptVars = &gScriptVar;
    f32 previous;

    previous = pScriptVars->pLevelVars[eScriptLevelVar].scFloat;
    pScriptVars->pLevelVars[eScriptLevelVar].scFloat = value;
    return previous;
}

/*
================
ScriptFnReadMemoryU32

Script function: a word of the memory, with an index
================
*/
u32 ScriptFnReadMemoryU32(sScriptParameters *pParams)
{
    u32 *pMemory;
    u32 index;

    pMemory = (u32 *) pParams->uParameters.scInt[0];
    index = pParams->uParameters.scInt[1];

    return pMemory[index];
}
