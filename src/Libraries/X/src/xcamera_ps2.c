// xcamera_ps2.c -- projection, and the planes that cut off what the camera can't see

#include "common.h"
#include "xlibvu0_ps2.inl"
#include "maths/inc/vecmat.h"
#include "xdma_ps2.inl"

/*
================
XCameraInit

Sets the defaults
================
*/
void XCameraInit(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->znear = 1.0f;
    pXClass->zfar = 100.0f;
    pXClass->fov = 60.0f;
    pXClass->aspect = 4.0f / 3.0f;
    pXClass->xClipVolume = 1600.0f;
    pXClass->yClipVolume = 1700.0f;
    pXClass->fovZScale = 1.0f;

    pXClass->keepRenderVars[0] = -2048.0f;
    pXClass->keepRenderVars[1] = -2048.0f;
    pXClass->keepRenderVars[2] = -32768.5f;
    pXClass->keepRenderVars[3] = 0.0f;
    pXClass->keepRenderVars[4] = 1.0f / 1600.0f;
    pXClass->keepRenderVars[5] = 1.0f / 1700.0f;
    pXClass->keepRenderVars[6] = 1.0f / 32767.5f;
    pXClass->keepRenderVars[7] = 0.0f;
}

s32 gOldMethod = 1;

/*
================
XReCalcProjMatrices

Makes the matrices from the space of the camera to the screen, and the planes at its left and its bottom, for the
picture and for the larger space in which nothing needs clipping. The other sides mirror them
================
*/
void XReCalcProjMatrices(void)
{
    sXClass *pXClass = &gXClass;
    sMat44 proj;
    f32 ay;
    f32 gsx;
    f32 gsy;
    f32 scrz;
    f32 zmin;
    f32 zmax;
    f32 angle;
    f32 h;
    f32 w;
    sceVu0FMATRIX mat;
    sceVu0FMATRIX ident;

    ay = (float) pXClass->currVideoHeight / pXClass->currVideoWidth * pXClass->aspect;
    if (gOldMethod) {
        zmin = pXClass->minZValue + (s32) (pXClass->offsetZ * pXClass->maxZValue);
        zmax = pXClass->maxZValue;
    } else {
        zmin = pXClass->minZValue;
        zmax = pXClass->maxZValue * (1.0f - pXClass->offsetZ);
    }
    scrz = pXClass->currVideoWidth * 0.5f / tanf(pXClass->fov * 0.5f * RADIANS_PER_DEGREE);
    gsx = pXClass->xClipVolume * 0.5f / scrz;
    gsy = pXClass->yClipVolume * 0.5f / scrz;

    XVu0UnitMatrix(pXClass->projViewClip);
    pXClass->projViewClip[0][0] = 1.0f / gsx;
    pXClass->projViewClip[1][1] = 1.0f / gsy;
    pXClass->projViewClip[2][2] = (pXClass->zfar + pXClass->znear) / (pXClass->zfar - pXClass->znear);
    pXClass->projViewClip[3][2] = pXClass->zfar * pXClass->znear * -2.0f / (pXClass->zfar - pXClass->znear);
    pXClass->projViewClip[2][3] = 1.0f;
    pXClass->projViewClip[3][3] = 0.0f;

    XVu0UnitMatrix(pXClass->projClipScreen);
    pXClass->projClipScreen[0][0] = scrz * gsx;
    pXClass->projClipScreen[1][1] = scrz * ay * gsy;
    pXClass->projClipScreen[2][2] = (-zmax + zmin) * 0.5f;
    pXClass->projClipScreen[3][2] = (zmax + zmin) * 0.5f;
    pXClass->projClipScreen[3][0] = pXClass->offsetX;
    pXClass->projClipScreen[3][1] = 4096 - pXClass->offsetY;
    pXClass->projClipScreen[3][3] = 1.0f;

    XVu0MulMatrix(pXClass->projViewScreen, pXClass->projClipScreen, pXClass->projViewClip);

    pXClass->projClipScreen[3][1] = pXClass->offsetY;

    h = cosf(pXClass->fov * 0.5f * RADIANS_PER_DEGREE) / sinf(pXClass->fov * 0.5f * RADIANS_PER_DEGREE);
    w = pXClass->currVideoWidth / pXClass->aspect;
    proj.Xx = pXClass->znear * 2.0f / w;
    proj.Xy = 0.0f;
    proj.Xz = 0.0f;
    proj.Xw = 0.0f;

    proj.Yx = 0.0f;
    proj.Yy = pXClass->znear * 2.0f / h;
    proj.Yz = 0.0f;
    proj.Yw = 0.0f;

    proj.Zx = 0.0f;
    proj.Zy = 0.0f;
    proj.Zz = pXClass->zfar / (pXClass->zfar - pXClass->znear);
    proj.Zw = 1.0f;

    proj.Wx = 0.0f;
    proj.Wy = 0.0f;
    proj.Wz = pXClass->znear * pXClass->zfar / (pXClass->znear - pXClass->zfar);
    proj.Ww = 0.0f;

    XMatrixMode(X_PROJECTION);
    XLoadMatrix44(&proj);
    XMatrixMode(X_MODEL);

    XVu0UnitMatrix(ident);

    angle = pXClass->fov * 0.5f * RADIANS_PER_DEGREE;
    sceVu0RotMatrixY(mat, ident, -angle);
    pXClass->clippingPlanes[0][0] = -1.0f;
    pXClass->clippingPlanes[0][1] = 0.0f;
    pXClass->clippingPlanes[0][2] = 0.0f;
    pXClass->clippingPlanes[0][3] = 0.0f;
    XVu0ApplyMatrix(pXClass->clippingPlanes[0], mat, pXClass->clippingPlanes[0]);

    sceVu0RotMatrixX(mat, ident, angle);
    pXClass->clippingPlanes[1][0] = 0.0f;
    pXClass->clippingPlanes[1][1] = -1.0f;
    pXClass->clippingPlanes[1][2] = 0.0f;
    pXClass->clippingPlanes[1][3] = 0.0f;
    XVu0ApplyMatrix(pXClass->clippingPlanes[1], mat, pXClass->clippingPlanes[1]);

    angle = atanf(pXClass->xClipVolume / scrz);

    sceVu0RotMatrixY(mat, ident, -angle);
    pXClass->clippingPlanes[2][0] = -1.0f;
    pXClass->clippingPlanes[2][1] = 0.0f;
    pXClass->clippingPlanes[2][2] = 0.0f;
    pXClass->clippingPlanes[2][3] = 0.0f;
    XVu0ApplyMatrix(pXClass->clippingPlanes[2], mat, pXClass->clippingPlanes[2]);

    sceVu0RotMatrixX(mat, ident, angle);
    pXClass->clippingPlanes[3][0] = 0.0f;
    pXClass->clippingPlanes[3][1] = -1.0f;
    pXClass->clippingPlanes[3][2] = 0.0f;
    pXClass->clippingPlanes[3][3] = 0.0f;
    XVu0ApplyMatrix(pXClass->clippingPlanes[3], mat, pXClass->clippingPlanes[3]);

    pXClass->fovZScale = 1.0f / (scrz / 554.2562f);    // 320 / tan(30 degrees): scrz at 60 degrees and 640 pixels

    pXClass->projInvalid = false;
}

/*
================
XProjection

Sets the angle of view, the shape of the picture, and the least and the greatest distance
================
*/
void XProjection(f32 fov, f32 aspect, f32 znear, f32 zfar)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->fov != fov || pXClass->aspect != aspect || pXClass->znear != znear || pXClass->zfar != zfar) {
        pXClass->fov = fov;
        pXClass->aspect = aspect;
        pXClass->znear = znear;
        pXClass->zfar = zfar;

        XReCalcProjMatrices();
    }
}

/*
================
XProjectionSetData

Sets all that XProjectionGetData has kept
================
*/
void XProjectionSetData(f32 *pData)
{
    sXClass *pXClass = &gXClass;

    memcpy(&pXClass->projViewClip, pData, 3 * sizeof(sceVu0FMATRIX));
    pData += 48;

    pXClass->znear = *pData++;
    pXClass->zfar = *pData++;
    pXClass->offsetX = *pData++;
    pXClass->offsetY = *pData++;
    pXClass->aspect = *pData++;
    pXClass->fovZScale = *pData++;
    pXClass->fov = *pData;
}

/*
================
XProjectionGetData

Keeps the projection: three matrices, and the seven values they were made from
================
*/
void XProjectionGetData(f32 *pData)
{
    sXClass *pXClass = &gXClass;

    memcpy(pData, &pXClass->projViewClip, 3 * sizeof(sceVu0FMATRIX));
    pData += 48;

    *pData++ = pXClass->znear;
    *pData++ = pXClass->zfar;
    *pData++ = pXClass->offsetX;
    *pData++ = pXClass->offsetY;
    *pData++ = pXClass->aspect;
    *pData++ = pXClass->fovZScale;
    *pData = pXClass->fov;
}

/*
================
XSetViewPort

Does nothing on the PS2
================
*/
void XSetViewPort(s32 x, s32 y, s32 width, s32 height, f32 minz, f32 maxz)
{
}
