/*
===========================================================================
Model surface types and interfaces.
===========================================================================
*/
#ifndef R_XSURFACE_H
#define R_XSURFACE_H

struct DObjSkelMat_s;

struct XVertexInfo_s
{
	float normal[3];
	unsigned char color[4];
	float binormal[3];
	float texCoordX;
	float tangent[3];
	float texCoordY;
	float offset[3];
	unsigned char numWeights;
	unsigned char boneWeight;
	short boneOffset;
};

typedef struct XBlendInfo_s
{
	float offset[3];
	short boneOffset;
	unsigned short boneWeight;
} XBlendInfo;

struct XVertexBuffer
{
	XVertexInfo_s v;
	XBlendInfo w[1];
};

struct IDirect3DVertexBuffer9;
struct IDirect3DIndexBuffer9;

struct XRigidSurface
{
	IDirect3DVertexBuffer9 *vb;
};

struct XSurface_s
{
	unsigned char tileMode;
	short vertCount;
	short triCount;
	short boneOffset;
	unsigned short *triIndices;
	XVertexBuffer *verts;
	XRigidSurface surfRigid;
	IDirect3DIndexBuffer9 *indexBuffer;
};

int XSurfaceGetNumTris( const XSurface_s *surface );
void XSurfaceGetTris( const XSurface_s *surface, unsigned short *dstIndices, unsigned short baseVertex );
void XSurfaceGetVerts( const XSurface_s *surf, DObjSkelMat_s *boneMatrix, float *pVert, float *pTexCoord, float *pNormal );
struct XModel;
XSurface_s *XModelReadSurface( XModel *model, int partBits[4], const unsigned char **pos, void *(*Alloc)( int size ) );

#endif
