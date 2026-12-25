// input.h -- reads the buttons and sticks of the players' pads

#ifndef INPUT_H
#define INPUT_H

/*
================
InputPadIsPresent

Whether a pad is connected. padNo is the port here, and not the player as in the others
================
*/
static inline bool InputPadIsPresent(int padNo)
{
    return gInputPad[padNo].caps != 0;
}

/*
================
InputPadIsButtonHeld

Whether a button is held
================
*/
static inline bool InputPadIsButtonHeld(int padNo, eInputPadButton button)
{
    return gInputPad[gInputPadMapping[padNo]].buttonState[button] != 0;
}

/*
================
InputPadIsButtonHit

Whether a button was pressed in this frame
================
*/
static inline bool InputPadIsButtonHit(int padNo, eInputPadButton button)
{
    if (gInputPad[gInputPadMapping[padNo]].buttonHit[button]) {
        gInputPadLastPadAction = padNo;
        return true;
    }
    return false;
}

/*
================
InputPadGetStick1X

The left stick, from -127 to 127
================
*/
static inline s8 InputPadGetStick1X(int padNo)
{
    return gInputPad[gInputPadMapping[padNo]].stick[0][0];
}

/*
================
InputPadGetStick1Y

The same up and down
================
*/
static inline s8 InputPadGetStick1Y(int padNo)
{
    return gInputPad[gInputPadMapping[padNo]].stick[0][1];
}

/*
================
InputPadGetStick2X

The right stick
================
*/
static inline s8 InputPadGetStick2X(int padNo)
{
    return gInputPad[gInputPadMapping[padNo]].stick[1][0];
}

/*
================
InputPadGetStick2Y

The same up and down
================
*/
static inline s8 InputPadGetStick2Y(int padNo)
{
    return gInputPad[gInputPadMapping[padNo]].stick[1][1];
}

/*
================
InputPadGetStick

One of the sticks, 0 or 1. axis is 1 for up and down
================
*/
static inline s8 InputPadGetStick(int padNo, int stick, int axis)
{
    return gInputPad[gInputPadMapping[padNo]].stick[stick][axis];
}

/*
================
InputPadGetButtonAnalogue

How far a button is pressed, from 0 to 255
================
*/
static inline u8 InputPadGetButtonAnalogue(int padNo, eInputPadButton button)
{
    return gInputPad[gInputPadMapping[padNo]].buttonAnalogue[button];
}

#endif
