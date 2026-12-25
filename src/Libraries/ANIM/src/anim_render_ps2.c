// anim_render_ps2.c -- draws a skinned model in the pose of its skeleton (PS2)

#include "common.h"
#include "x/inc/xmem_ps2.inl"
#include "anim_internal_ps2.h"
#include "maths/inc/vecmat.h"
#include "x/inc/xdma_ps2.inl"

s32 gRP2 = 0;

/*
================
AnimRender

Moves the vertices of a skin to the pose, each with one or two nodes, and draws it. ppXMDC gets the model that was made for that
================
*/
void AnimRender(sAnimSkin *pSkin, sAnimOutput *pAnimOut, sXMD **ppXMDC)
{
    sAnimSkinMaterial *pMtl;
    sAnimSkinVertPos *pVtx;
    s32 mtl;
    s32 vtx;
    u32 *pColours = NULL;
    sVec4 *pVertF;
    sVec4 *pNormF;
    sXMD *pXMD;
    sXMD *paXMD[2];
    void *pD;
    sXMDMat *pXMDMtl;

    XIsEnabled(X_LIGHTING);

    paXMD[0] = NULL;
    paXMD[1] = NULL;
    {
        u32 size;

        // the object, its materials, and a position and a normal for each vertex
        size = ((sizeof(sXMD) + (pSkin->numMaterials - 1) * sizeof(sXMDMat *) + 15) & 0xFFFFFFF0)
                + pSkin->numMaterials * ((sizeof(sXMDMat) + 15) & 0xFFFFFFF0);
        for (mtl = 0; mtl < pSkin->numMaterials; mtl++) {
            pMtl = pSkin->pMaterials[mtl];
            size += ((pMtl->numVerts * sizeof(sVec4) + 15) & 0xFFFFFFF0) * 2;
        }

        pD = XMemAlloc(size);

        pXMD = pD;
        pD = (void *) ((int) pD + ((sizeof(sXMD) + (pSkin->numMaterials - 1) * sizeof(sXMDMat *) + 15) & 0xFFFFFFF0));

        pXMD->materials = pSkin->numMaterials;

        for (mtl = 0; mtl < pSkin->numMaterials; mtl++) {
            pMtl = pSkin->pMaterials[mtl];

            pXMDMtl = pD;

            pXMDMtl->numPasses = 1;
            pXMDMtl->flags = 0;
            pXMDMtl->vertices = pMtl->numVerts;
            pXMDMtl->selfIllumination = 0.0f;

            pXMDMtl->pass[0].pTexture = pMtl->pTexture[0];
            pXMDMtl->pass[0].blend = X_BLEND_NONE;
            pXMDMtl->pass[0].texCoordMode = X_TEXCOORD_PASS_THRU;

            pD = (void *) ((int) pD + ((sizeof(sXMDMat) + 15) & 0xFFFFFFF0));

            pXMDMtl->format.flexible.pXYZ = pD;
            pD = (void *) ((int) pD + ((pMtl->numVerts * sizeof(sVec4) + 15) & 0xFFFFFFF0));
            pXMDMtl->format.flexible.pNorm = pD;
            pD = (void *) ((int) pD + ((pMtl->numVerts * sizeof(sVec4) + 15) & 0xFFFFFFF0));

            pXMDMtl->format.flexible.pUV[0] = (f32 *) pMtl->pUV;

            if (pMtl->pRGB[0]) {
                pXMDMtl->format.flexible.pRGB = (f32 *) pMtl->pRGB[0];
            }

            pXMD->pMaterialList[mtl] = pXMDMtl;
        }

        pXMD->flags = 0x20000;
        pXMD->triangles = 0;
        pXMD->vertices = 0;
        pXMD->pFixups = NULL;
        pXMD->materials = pSkin->numMaterials;

        paXMD[0] = pXMD;
    }

    if (pAnimOut) {
        for (mtl = 0; mtl < pSkin->numMaterials; mtl++) {
            pMtl = pSkin->pMaterials[mtl];
            pVertF = (sVec4 *) pXMD->pMaterialList[mtl]->format.flexible.pXYZ;
            pNormF = (sVec4 *) pXMD->pMaterialList[mtl]->format.flexible.pNorm;

            for (vtx = 0; vtx < pMtl->numVerts; vtx++) {
                pVtx = &pMtl->pVertPos[vtx];

                if (pVtx->weight == 1.0f) {
                    AnimMulLoadMat(&pAnimOut->aMat[pVtx->boneIdx]);
                    AnimMul(pVtx, &pVertF[vtx], &pNormF[vtx]);
                } else {
                    AnimMulLoadMat(&pAnimOut->aMat[pVtx->boneIdx]);
                    AnimMulLoadPar(&pAnimOut->aMat[pVtx->parentIdx]);
                    AnimBlend(pVtx, &pVertF[vtx], &pNormF[vtx]);
                }
            }
        }
    }

    if (ppXMDC) {
        *ppXMDC = paXMD[0];
    }
    XRenderObject(paXMD[0]);

    if (pColours) {
        MemBlockFree((memHandle *) &pColours);
    }
}
