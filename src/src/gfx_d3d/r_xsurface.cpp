/*
===========================================================================
Call of Duty 2 (2005) - model surface access (gfx_d3d), as linked into cod2rad (2006).
===========================================================================
*/
#include <string.h>
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "../xanim/xanim_public.h"
#include "r_xsurface.h"
int marker_r_xsurface;
/*
=============
LocalMatrixTransformVector43
=============
*/
inline void LocalMatrixTransformVector43( const float in[3], const DObjSkelMat *mat, float out[3] )
{
	out[0] = in[0] * mat->axis[0][0] + in[1] * mat->axis[1][0] + in[2] * mat->axis[2][0] + mat->origin[0];
	out[1] = in[0] * mat->axis[0][1] + in[1] * mat->axis[1][1] + in[2] * mat->axis[2][1] + mat->origin[1];
	out[2] = in[0] * mat->axis[0][2] + in[1] * mat->axis[1][2] + in[2] * mat->axis[2][2] + mat->origin[2];
}

/*
=============
LocalMatrixTransformVector
=============
*/
inline void LocalMatrixTransformVector( const float in[3], const DObjSkelMat *mat, float out[3] )
{
	out[0] = in[0] * mat->axis[0][0] + in[1] * mat->axis[1][0] + in[2] * mat->axis[2][0];
	out[1] = in[0] * mat->axis[0][1] + in[1] * mat->axis[1][1] + in[2] * mat->axis[2][1];
	out[2] = in[0] * mat->axis[0][2] + in[1] * mat->axis[1][2] + in[2] * mat->axis[2][2];
}

/*
=============
LocalAddScaledMatrixTransformVector43
=============
*/
inline void LocalAddScaledMatrixTransformVector43( const float in[3], float s, const DObjSkelMat *mat, float out[3] )
{
	out[0] += ( in[0] * mat->axis[0][0] + in[1] * mat->axis[1][0] + in[2] * mat->axis[2][0] + mat->origin[0] ) * s;
	out[1] += ( in[0] * mat->axis[0][1] + in[1] * mat->axis[1][1] + in[2] * mat->axis[2][1] + mat->origin[1] ) * s;
	out[2] += ( in[0] * mat->axis[0][2] + in[1] * mat->axis[1][2] + in[2] * mat->axis[2][2] + mat->origin[2] ) * s;
}

/*
=============
XSurfaceGetNumTris
=============
*/
int XSurfaceGetNumTris( const XSurface_s *surface )
{
	return surface->triCount;
}

#line 43
/*
=============
XSurfaceGetTris
=============
*/
void XSurfaceGetTris( const XSurface_s *surface, unsigned short *dstIndices, unsigned short baseVertex )
{
	const unsigned int *src;
	unsigned int *dst;
	unsigned int packedBase;
	int pairCount;

	assert( (reinterpret_cast< size_t >( surface->triIndices ) & 3) == 0 );
	assert( (reinterpret_cast< size_t >( dstIndices ) & 3) == 0 );
	assert( (surface->triCount & 1) == 0 );

	if ( baseVertex )
	{
		src = (const unsigned int *)surface->triIndices;
		packedBase = baseVertex | (baseVertex << 16);
		dst = (unsigned int *)dstIndices;
		pairCount = surface->triCount >> 1;
		do
		{
			*dst++ = *src++ + packedBase;
			*dst++ = *src++ + packedBase;
			*dst++ = *src++ + packedBase;
		}
		while ( --pairCount );
	}
	else
	{
		memcpy( dstIndices, surface->triIndices, sizeof( dstIndices[0] ) * 3 * surface->triCount );
	}
}

/*
=============
XSurfaceGetBoneOffset
=============
*/
#line 95
int XSurfaceGetBoneOffset( const XSurface_s *surf )
{
	return surf->boneOffset;
}

#line 110
/*
=============
XSurfaceGetVerts
=============
*/
void XSurfaceGetVerts( const XSurface_s *surf, DObjSkelMat *boneMatrix, float *pVert, float *pTexCoord, float *pNormal )
{
	int boneIndex;
	const DObjSkelMat *commonBoneMatrix;
	int render_count;
	int numWeights;
	union
	{
		XVertexInfo_s *v;
		XBlendInfo *w;
	};

	v = (XVertexInfo_s *)surf->verts;
	boneIndex = XSurfaceGetBoneOffset( surf );
	if ( boneIndex != -1 )
	{
		commonBoneMatrix = (const DObjSkelMat *)((const char *)boneMatrix + boneIndex);
#line 133
		assert( v );
		for ( render_count = surf->vertCount; render_count; render_count-- )
		{
			if ( pNormal )
			{
				LocalMatrixTransformVector( v->normal, commonBoneMatrix, pNormal );
				pNormal += 3;
			}
			if ( pTexCoord )
			{
				pTexCoord[0] = v->texCoordX;
				pTexCoord[1] = v->texCoordY;
				pTexCoord += 2;
			}
			LocalMatrixTransformVector43( v->offset, commonBoneMatrix, pVert );
			pVert += 3;
			v++;
		}
	}
	else
	{
#line 181
		assert( v );
		render_count = surf->vertCount;
		while ( render_count )
		{
			if ( pNormal )
			{
				LocalMatrixTransformVector( v->normal,
					(const DObjSkelMat *)((const char *)boneMatrix + v->boneOffset), pNormal );
				pNormal += 3;
			}
			LocalMatrixTransformVector43( v->offset,
				(const DObjSkelMat *)((const char *)boneMatrix + v->boneOffset), pVert );
			numWeights = v->numWeights;
			if ( numWeights )
			{
				Vec3Scale( pVert, v->boneWeight * ( 1.0f / 256 ), pVert );
				v++;
				do
				{
					--numWeights;
					LocalAddScaledMatrixTransformVector43( w->offset, w->boneWeight * ( 1.0f / 65536 ),
						(const DObjSkelMat *)((const char *)boneMatrix + w->boneOffset), pVert );
					w++;
				} while ( numWeights );
			}
			else
			{
				v++;
			}
			render_count--;
			pVert += 3;
		}
	}
#line 215
}
