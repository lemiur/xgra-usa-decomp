// keyboard_ps2.c -- a USB keyboard, with the key codes of Windows

#include "common.h"
#include "input.h"

static const u8 scanCodeToWinVK[] = {
    0, 0, 0, 0, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89,
    90, 49, 50, 51, 52, 53, 54, 55, 56, 57, 48, 13, 27, 8, 9, 32, 189, 187, 219, 221, 222, 0, 186, 192, 223, 188,
    190, 191, 20, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 42, 145, 19, 45, 36, 33, 46, 35, 34,
    39, 37, 40, 38, 144, 111, 106, 109, 107, 108, 97, 98, 99, 100, 101, 102, 103, 104, 105, 96, 110, 220, 93
};
static int kbdBufUsed = 0;
static int kbdSlot = -1;
static eKbdState kbdState = STATE_INVALID;
static sKeyStroke kbdBuffer[64];
static int kbdMax;
static USBKBINFO_t kbdInfo;
static USBKBDATA_t kbdData;

/*
================
CharFromKeystroke

The character of a key on an American keyboard, or 0. flags are 1 control, 2 shift, 4 alt, 8 caps lock, 16 num lock and 32 scroll lock
================
*/
static char CharFromKeystroke(u8 keycode, u8 flags)
{
    static const char shiftNum[11] = ")!@#$%^&*(";
    bool bShift;
    bool bCaps;
    bool bNumLock;
    char ch;

    ch = 0;

    bCaps = (flags & 8) != 0;
    bShift = (flags & 2) != 0;
    bNumLock = (flags & 16) != 0;

    if (keycode >= 'A' && keycode <= 'Z') {
        if (bCaps) {
            ch = bShift ? tolower(keycode) : keycode;
        } else {
            ch = !bShift ? tolower(keycode) : keycode;
        }
    } else if (keycode >= '0' && keycode <= '9') {
        ch = bShift ? shiftNum[keycode - '0'] : keycode;
    } else {
        if (keycode == 192) {
            ch = bShift ? '"' : '\'';
        } else if (keycode == 9) {
            ch = '\t';
        } else if (keycode == 13 || keycode == 108) {
            ch = '\n';
        } else if (keycode == 27) {
            ch = 27;
        } else if (keycode == 189) {
            ch = bShift ? '_' : '-';
        } else if (keycode == 187) {
            ch = bShift ? '+' : '=';
        } else if (keycode == 8) {
            ch = 8;
        } else if (keycode == 186) {
            ch = bShift ? ':' : ';';
        } else if (keycode == 191) {
            ch = bShift ? '?' : '/';
        } else if (keycode == 219) {
            ch = bShift ? '{' : '[';
        } else if (keycode == 220) {
            ch = bShift ? '|' : '\\';
        } else if (keycode == 221) {
            ch = bShift ? '}' : ']';
        } else if (keycode == 222) {
            ch = bShift ? '|' : '\\';
        } else if (keycode == 223) {
            ch = bShift ? '~' : '`';
        } else if (keycode == 188) {
            ch = bShift ? '<' : ',';
        } else if (keycode == 190) {
            ch = bShift ? '>' : '.';
        } else if (keycode == 111) {
            ch = '/';
        } else if (keycode == 106) {
            ch = '*';
        } else if (keycode == 107) {
            ch = '+';
        } else if (keycode == 109) {
            ch = '-';
        } else if (keycode == 110) {
            if (bNumLock) {
                ch = bShift ? 127 : '.';
            } else {
                ch = bShift ? '.' : 127;
            }
        } else if (keycode >= 96 && keycode <= 105) {
            if ((bNumLock && !bShift) || (!bNumLock && bShift)) {
                ch = keycode - 48;
            }
        }
    }

    return ch;
}

/*
================
AddKeystroke

Puts a key into the buffer, with its Windows code. Without a key it is one of shift, control and so on, if it wasn't held before
================
*/
static bool AddKeystroke(u16 keycode, u32 leds, u32 mods)
{
    static u32 oldMods;
    sKeyStroke *pKey;
    u32 newMods;

    if (kbdBufUsed < 64) {
        pKey = &kbdBuffer[kbdBufUsed];
        pKey->keyCode = 0;
        pKey->ch = 0;
        pKey->flags = 0;
        if (keycode == 0 && mods) {
            // control, shift, alt and the Windows key, on the left and then on the right
            newMods = mods & ~oldMods;
            if (newMods & 1) {
                pKey->keyCode = 162;
            }
            if (newMods & 2) {
                pKey->keyCode = 160;
            }
            if (newMods & 4) {
                pKey->keyCode = 164;
            }
            if (newMods & 8) {
                pKey->keyCode = 91;
            }
            if (newMods & 0x10) {
                pKey->keyCode = 163;
            }
            if (newMods & 0x20) {
                pKey->keyCode = 161;
            }
            if (newMods & 0x40) {
                pKey->keyCode = 165;
            }
            if (newMods & 0x80) {
                pKey->keyCode = 92;
            }
        } else {
            if (keycode) {
                if (keycode < sizeof(scanCodeToWinVK)) {
                    pKey->keyCode = scanCodeToWinVK[keycode];
                }
            }
        }
        if (pKey->keyCode) {
            oldMods = mods;
            if (oldMods & 0x11) {
                pKey->flags |= 1;
            }
            if (oldMods & 0x22) {
                pKey->flags |= 2;
            }
            if (oldMods & 0x44) {
                pKey->flags |= 4;
            }
            if (leds & 1) {
                pKey->flags |= 0x10;
            }
            if (leds & 2) {
                pKey->flags |= 8;
            }
            if (leds & 4) {
                pKey->flags |= 0x20;
            }

            pKey->ch = CharFromKeystroke(pKey->keyCode, pKey->flags);

            kbdBufUsed++;
            return true;
        }
    }
    return false;
}

/*
================
KbdStartDetect

Asks which keyboards are there. Returns the next state, as do all of these
================
*/
static eKbdState KbdStartDetect(void)
{
    sceUsbKbGetInfo(&kbdInfo);
    return STATE_WAIT_INFO;
}

/*
================
KbdGetInfoResult

Takes the first keyboard
================
*/
static eKbdState KbdGetInfoResult(void)
{
    int result;
    int k;

    if (!sceUsbKbSync(1, &result)) {
        if (result == USBKB_OK) {
            for (k = 0; k < kbdMax; k++) {
                if (kbdInfo.status[k]) {
                    kbdSlot = k;
                    result = sceUsbKbSetLEDStatus(kbdSlot, 1);
                    if (result == USBKB_OK) {
                        return STATE_WAIT_LEDSTATUS;
                    }
                }
            }
        }
        return KbdStartDetect();
    }
    return kbdState;
}

/*
================
KbdGetLedStatusResult

Goes on when the lights are set
================
*/
static eKbdState KbdGetLedStatusResult(void)
{
    int result;

    if (!sceUsbKbSync(1, &result)) {
        if (result == USBKB_OK) {
            result = sceUsbKbSetLEDMode(kbdSlot, 1);
            if (result == USBKB_OK) {
                return STATE_WAIT_LEDMODE;
            }
        }
        return KbdStartDetect();
    }
    return kbdState;
}

/*
================
KbdIssueRead

Asks for the keys that were pressed
================
*/
static eKbdState KbdIssueRead(void)
{
    int result;

    result = sceUsbKbRead(kbdSlot, &kbdData);
    if (result == USBKB_OK) {
        return STATE_WAIT_READ;
    }
    return KbdStartDetect();
}

/*
================
KbdGetLedModeResult

Sets up the keyboard when the lights work
================
*/
static eKbdState KbdGetLedModeResult(void)
{
    int result;

    if (!sceUsbKbSync(1, &result)) {
        if (result == USBKB_OK) {
            result = sceUsbKbSetLEDMode(kbdSlot, 1);
            if (result == USBKB_OK) {
                result = sceUsbKbClearRbuf(kbdSlot);

                result = sceUsbKbSetRepeat(kbdSlot, 30, 4);

                result = sceUsbKbSetCodeType(kbdSlot, 0);

                result = sceUsbKbSetArrangement(kbdSlot, 0);

                result = sceUsbKbSetReadMode(kbdSlot, 0);

                return KbdIssueRead();
            }
        }
        return KbdStartDetect();
    }
    return kbdState;
}

/*
================
KbdGetReadResult

Takes the keys that were pressed, and asks again
================
*/
static eKbdState KbdGetReadResult(void)
{
    int result;
    int i;

    if (!sceUsbKbSync(1, &result)) {
        if (result == USBKB_OK) {
            for (i = 0; i < kbdData.len; i++) {
                AddKeystroke(kbdData.keycode[i], kbdData.led, kbdData.mkey);
            }

            return KbdIssueRead();
        } else {
            kbdSlot = -1;
            return KbdStartDetect();
        }
    }
    return kbdState;
}

/*
================
InputKbdStateMachine

Goes on with the state when an answer has come
================
*/
static void InputKbdStateMachine(void)
{
    switch (kbdState) {
    case STATE_INVALID:
        break;
    case STATE_WAIT_INFO:
        kbdState = KbdGetInfoResult();
        break;
    case STATE_WAIT_LEDSTATUS:
        kbdState = KbdGetLedStatusResult();
        break;
    case STATE_WAIT_LEDMODE:
        kbdState = KbdGetLedModeResult();
        break;
    case STATE_WAIT_READ:
        kbdState = KbdGetReadResult();
        break;
    }
}

/*
================
InputKeyboardInit

Starts the keyboard if its module is there
================
*/
bool InputKeyboardInit(void)
{
    int result;

    if (sceSifSearchModuleByName("USB_Keyboard_Driver") < 0) {
        return false;
    }

    result = sceUsbKbInit(&kbdMax);
    if (result) {
        return false;
    }

    kbdState = KbdStartDetect();

    return true;
}

/*
================
InputKeyboardIsPresent

Whether a keyboard is there
================
*/
bool InputKeyboardIsPresent(void)
{
    InputKbdStateMachine();

    if (kbdSlot >= 0) {
        return true;
    }
    return false;
}

/*
================
InputKeyboardGetKeystroke

Takes the oldest key from the buffer. False if there is none
================
*/
bool InputKeyboardGetKeystroke(u8 *pKeyCode, char *pAscii, u8 *pFlags)
{
    InputKbdStateMachine();

    if (kbdBufUsed > 0) {
        if (pKeyCode) {
            *pKeyCode = kbdBuffer[0].keyCode;
        }
        if (pAscii) {
            *pAscii = kbdBuffer[0].ch;
        }
        if (pFlags) {
            *pFlags = kbdBuffer[0].flags;
        }
        kbdBufUsed--;

        memmove(kbdBuffer, &kbdBuffer[1], kbdBufUsed * sizeof(kbdBuffer[0]));
        return true;
    }

    if (pKeyCode) {
        *pKeyCode = 0;
    }
    if (pAscii) {
        *pAscii = '\0';
    }
    if (pFlags) {
        *pFlags = 0;
    }
    return false;
}

/*
================
InputKeyboardGetAscii

Takes the oldest key that is a character. False if there is none
================
*/
bool InputKeyboardGetAscii(char *pAscii)
{
    for (;;) {
        u8 flags;
        u8 keycode;
        char ch;
        bool result = InputKeyboardGetKeystroke(&keycode, &ch, &flags);

        if (result && ch > 0) {
            *pAscii = ch;
            return true;
        }

        if (!result) {
            break;
        }
    }

    *pAscii = '\0';
    return false;
}
