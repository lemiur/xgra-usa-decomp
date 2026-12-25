// xg4camera.h -- position, matrix, mode and player of each camera

#ifndef XG4CAMERA_H
#define XG4CAMERA_H

#include "maths/inc/vecmat.h"

/*
================
XG4CameraGetPos

Where a camera is
================
*/
static inline sVec3 *XG4CameraGetPos(u32 camera)
{
    return &gXG4CameraVar.XG4Camera[camera].pos;
}

/*
================
XG4CameraGetMatrix

Which way it looks
================
*/
static inline sMat33 *XG4CameraGetMatrix(u32 camera)
{
    return &gXG4CameraVar.XG4Camera[camera].mat;
}

/*
================
XG4CameraGetVelocity

How it moves
================
*/
static inline sVec3 *XG4CameraGetVelocity(u32 camera)
{
    return &gXG4CameraVar.XG4Camera[camera].velocity;
}

/*
================
XG4CameraGetRect

our name
================
*/
static inline sXG4CameraRect *XG4CameraGetRect(u32 camera)
{
    return &gXG4CameraVar.XG4Camera[camera].XScissorRect;
}

/*
================
XG4CameraGetFOV

Its angle of view
================
*/
static inline f32 XG4CameraGetFOV(u32 camera)
{
    return gXG4CameraVar.XG4Camera[camera].fov;
}

/*
================
XG4CameraGetAspectRatio

The shape of its picture
================
*/
static inline f32 XG4CameraGetAspectRatio(u32 camera)
{
    return gXG4CameraVar.XG4Camera[camera].aspectRatio;
}

/*
================
XG4CameraActive

Whether it is used
================
*/
static inline bool XG4CameraActive(u32 camera)
{
    return gXG4CameraVar.XG4Camera[camera].flags & 1;
}

/*
================
XG4CameraSetPos

Moves a camera
================
*/
static inline void XG4CameraSetPos(u32 camera, sVec3 *pPos)
{
    Vec3_Copy(&gXG4CameraVar.XG4Camera[camera].pos, pPos);
}

/*
================
XG4CameraSetMatrix

Turns a camera
================
*/
static inline void XG4CameraSetMatrix(u32 camera, sMat33 *pMatrix)
{
    memcpy(&gXG4CameraVar.XG4Camera[camera].mat, pMatrix, sizeof(sMat33));
}

/*
================
XG4CameraSetRect

our name
================
*/
static inline void XG4CameraSetRect(u32 camera, sXG4CameraRect *pRect)
{
    gXG4CameraVar.XG4Camera[camera].XScissorRect = *pRect;
}

/*
================
XG4CameraSetDrawOffset

our name
================
*/
static inline void XG4CameraSetDrawOffset(u32 camera, s32 x, s32 y)
{
    gXG4CameraVar.XG4Camera[camera].XDrawOffsetX = x;
    gXG4CameraVar.XG4Camera[camera].XDrawOffsetY = y;
}

/*
================
XG4CameraSetFOV

our name
================
*/
static inline void XG4CameraSetFOV(u32 camera, f32 fov)
{
    gXG4CameraVar.XG4Camera[camera].fov = fov;
    XG4CameraParticleClip(camera, gXG4CameraVar.numActive);
}

/*
================
XG4CameraSetSelSet

our name
================
*/
static inline void XG4CameraSetSelSet(u32 camera, u32 selset)
{
    gXG4CameraVar.XG4Camera[camera].selset = selset;
}

/*
================
XG4CameraGetSelSet

our name
================
*/
static inline u32 XG4CameraGetSelSet(u32 camera)
{
    return gXG4CameraVar.XG4Camera[camera].selset;
}

/*
================
XG4CameraSetAspectRatio

our name
================
*/
static inline void XG4CameraSetAspectRatio(u32 camera, f32 aspectRatio)
{
    gXG4CameraVar.XG4Camera[camera].aspectRatio = aspectRatio;
}

/*
================
XG4CameraSetActive

Sets whether a camera is used
================
*/
static inline void XG4CameraSetActive(u32 camera, bool bActive)
{
    if (bActive) {
        gXG4CameraVar.XG4Camera[camera].flags |= 1;
    } else {
        gXG4CameraVar.XG4Camera[camera].flags &= ~1;
    }
}

/*
================
XG4CameraSetReplayCurr

our name
================
*/
static inline void XG4CameraSetReplayCurr(u32 camera, sXG4CameraReplaySubRes *pReplay)
{
    gXG4CameraVar.XG4Camera[camera].pReplayCurr = pReplay;
}

/*
================
InputDeadzoneS8

The value of a stick, without the small ones around the middle
================
*/
static inline s8 InputDeadzoneS8(s8 input)
{
    int freeCamDeadZone;

    freeCamDeadZone = gXG4CameraVar.freeCamDeadZone;

    if (abs(input) < freeCamDeadZone) {
        input = 0;
    } else if (input >= freeCamDeadZone) {
        input -= freeCamDeadZone;
    } else {
        input += freeCamDeadZone;
    }

    return input;
}

/*
================
XG4CameraGetCycle

The bike that a camera follows
================
*/
static inline s32 XG4CameraGetCycle(u32 camera)
{
    return gXG4CameraVar.XG4Camera[camera].cycleNo;
}

/*
================
XG4CameraGetNumActive

our name
================
*/
static inline s32 XG4CameraGetNumActive(void)
{
    return gXG4CameraVar.numActive;
}

/*
================
CameraGetPos

The same as XG4CameraGetPos
================
*/
static inline sVec3 *CameraGetPos(u32 camera)
{
    return XG4CameraGetPos(camera);
}

/*
================
CameraGetMatrix

The same as XG4CameraGetMatrix
================
*/
static inline sMat33 *CameraGetMatrix(u32 camera)
{
    return XG4CameraGetMatrix(camera);
}

/*
================
CameraActive

The same as XG4CameraActive
================
*/
static inline bool CameraActive(u32 camera)
{
    return XG4CameraActive(camera);
}

/*
================
CameraSetMatrix

The same as XG4CameraSetMatrix
================
*/
static inline void CameraSetMatrix(u32 camera, sMat33 *pMatrix)
{
    XG4CameraSetMatrix(camera, pMatrix);
}

/*
================
CameraSetActive

The same as XG4CameraSetActive
================
*/
static inline void CameraSetActive(u32 camera, bool bActive)
{
    XG4CameraSetActive(camera, bActive);
}

#endif
