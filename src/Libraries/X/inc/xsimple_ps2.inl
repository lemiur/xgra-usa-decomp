// xsimple_ps2.inl -- draws a few vertices, one call for each

#ifndef XSIMPLE_PS2_INL
#define XSIMPLE_PS2_INL

/*
================
XBegin

Starts to draw single vertices
================
*/
static inline void XBegin(eXPrimitive prim)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;
    s32 i;

    pXSimple->VertexData.colour = 0xFFFFFFFF;
    pXSimple->VertexData.normal.x = 0.0f;
    pXSimple->VertexData.normal.y = 1.0f;
    pXSimple->VertexData.normal.z = 0.0f;
    pXSimple->VertexData.pos.x = 0.0f;
    pXSimple->VertexData.pos.y = 0.0f;
    pXSimple->VertexData.pos.z = 0.0f;
    for (i = 0; i < 4; i++) {
        pXSimple->VertexData.texcoord[i].x = 0.0f;
        pXSimple->VertexData.texcoord[i].y = 0.0f;
    }
    pXSimple->VertexData.edgeFlag = 0;

    pXSimple->mode = 1;
    pXSimple->prim = prim;
    pXSimple->index = 0;
}

/*
================
XColor

Sets the colour for the vertices that follow
================
*/
static inline void XColor(u8 r, u8 g, u8 b, u8 a)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;

    pXSimple->VertexData.colour = r | (g << 8) | (b << 16) | (a << 24);
}

/*
================
XTexCoord

Sets the texture coordinates for the vertices that follow
================
*/
static inline void XTexCoord(s32 pass, f32 u, f32 v)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;

    pXSimple->VertexData.texcoord[pass].x = u;
    pXSimple->VertexData.texcoord[pass].y = v;
}

/*
================
XEdgeFlag

Sets the edge flag for the vertices that follow
================
*/
static inline void XEdgeFlag(s32 flag)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;

    pXSimple->VertexData.edgeFlag = flag;
}

/*
================
XVertex

Adds a vertex
================
*/
static inline void XVertex(f32 x, f32 y, f32 z)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;

    if (pXSimple->index >= 60) {
        XSimpleFlush();
    }

    pXSimple->VertexData.pos.x = x;
    pXSimple->VertexData.pos.y = y;
    pXSimple->VertexData.pos.z = z;

    pXSimple->VertexList[pXSimple->index] = pXSimple->VertexData;
    pXSimple->index++;
}

/*
================
XVertexv

The same with a vector
================
*/
// our name
static inline void XVertexv(sVec3 *pPos)
{
    XVertex(pPos->x, pPos->y, pPos->z);
}

/*
================
XEnd

Draws what is left
================
*/
static inline void XEnd(void)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;

    if (pXSimple->index > 0) {
        XSimpleFlush();
    }

    pXSimple->mode = 0;
}

#endif
