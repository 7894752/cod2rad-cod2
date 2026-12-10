/*
===========================================================================
Call of Duty 2 (2005) - model surface loading (gfx_d3d), as linked into cod2rad (2006).
===========================================================================
*/
#include <string.h>
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "../../common/q_shared.h"
#include "../xanim/xmodel.h"
#include "../universal/consumedata.h"
#include "r_xsurface.h"
int marker_r_xsurface_load_obj;
#line 8
/*
=============
ReadBlend
=============
*/
static void ReadBlend( int partBits[DOBJ_MAX_PART_BITS], XBlendInfo *blend, const unsigned char **pos )
{
	int boneIndex;
	int boneOffset;

	boneIndex = ConsumeShort( pos );
	partBits[boneIndex >> 5] |= 1 << (boneIndex & 31);
	boneOffset = boneIndex * sizeof( DObjSkelMat );
	blend->boneOffset = boneOffset;
	assert( boneOffset == blend->boneOffset );
	blend->offset[0] = ConsumeFloat( pos );
	blend->offset[1] = ConsumeFloat( pos );
	blend->offset[2] = ConsumeFloat( pos );
	blend->boneWeight = ModelReadUnsignedShort( pos );
}

#line 45
/*
=============
XModelReadSurface
=============
*/
XSurface_s *XModelReadSurface( XModel *model, int partBits[DOBJ_MAX_PART_BITS], const unsigned char **pos, void *(*Alloc)( int size ) )
{
	XSurface_s *surface;
	int boneIndex;
	int blendCount;
	int size;
	XVertexBuffer *surfVerts;
	union
	{
		XVertexInfo_s *verts;
		XBlendInfo *blends;
	};
	int j;
	unsigned char numWeights;
	int blendBoneIndex;
	int blendBoneOffset;
	int i;
	int allocCount;
	int vertIndex;

	surface = (XSurface_s *)Alloc( sizeof( XSurface_s ) );
	model->memUsage += sizeof( XSurface_s );
	surface->tileMode = *(*pos)++;
	surface->vertCount = ConsumeShort( pos );
	surface->triCount = ConsumeShort( pos );
	boneIndex = ConsumeShort( pos );
	if ( boneIndex == -1 )
	{
		blendCount = ConsumeShort( pos );
		surface->boneOffset = -1;
		size = surface->vertCount * sizeof( XVertexInfo_s ) + blendCount * sizeof( XBlendInfo );
		surfVerts = (XVertexBuffer *)Alloc( size );
		model->memUsage += size;
		surface->verts = surfVerts;
	}
	else
	{
#line 81
		assert( sizeof( DObjSkelMat ) * boneIndex == static_cast< short >( sizeof( DObjSkelMat ) * boneIndex ) );
		surface->boneOffset = sizeof( DObjSkelMat ) * boneIndex;
		partBits[boneIndex >> 5] |= 1 << (boneIndex & 31);
		size = surface->vertCount * sizeof( XVertexInfo_s );
		surfVerts = (XVertexBuffer *)Alloc( size );
		model->memUsage += size;
		surface->verts = surfVerts;
	}
	verts = &surfVerts->v;
	for ( j = 0; j < surface->vertCount; j++ )
	{
		verts->normal[0] = ConsumeFloat( pos );
		verts->normal[1] = ConsumeFloat( pos );
		verts->normal[2] = ConsumeFloat( pos );
		verts->color[0] = (*pos)[0];
		verts->color[1] = (*pos)[1];
		verts->color[2] = (*pos)[2];
		verts->color[3] = (*pos)[3];
		*pos += sizeof( verts->color );
		verts->texCoordX = ConsumeFloat( pos );
		verts->texCoordY = ConsumeFloat( pos );
		verts->binormal[0] = ConsumeFloat( pos );
		verts->binormal[1] = ConsumeFloat( pos );
		verts->binormal[2] = ConsumeFloat( pos );
		verts->tangent[0] = ConsumeFloat( pos );
		verts->tangent[1] = ConsumeFloat( pos );
		verts->tangent[2] = ConsumeFloat( pos );
		vec3_t check =
		{
			Vec3Dot( verts->normal, verts->tangent ),
			Vec3Dot( verts->tangent, verts->binormal ),
			Vec3Dot( verts->normal, verts->binormal )
		};
#line 130
		assert( Vec3CompareEpsilon( check, vec3_origin ) );
		if ( boneIndex == -1 )
		{
			numWeights = *(*pos)++;
			verts->numWeights = numWeights;
			blendBoneIndex = ConsumeShort( pos );
			partBits[blendBoneIndex >> 5] |= 1 << (blendBoneIndex & 31);
			blendBoneOffset = blendBoneIndex * sizeof( DObjSkelMat );
			verts->boneOffset = blendBoneOffset;
#line 143
			assert( blendBoneOffset == verts->boneOffset );
			verts->offset[0] = ConsumeFloat( pos );
			verts->offset[1] = ConsumeFloat( pos );
			verts->offset[2] = ConsumeFloat( pos );
			if ( numWeights )
			{
				verts->boneWeight = *(*pos)++;
				blends = (XBlendInfo *)(verts + 1);
				for ( i = 0; i < numWeights; i++ )
				{
					ReadBlend( partBits, blends, pos );
					blends++;
				}
				continue;
			}
			verts++;
		}
		else
		{
			verts->offset[0] = ConsumeFloat( pos );
			verts->offset[1] = ConsumeFloat( pos );
			verts->offset[2] = ConsumeFloat( pos );
			verts++;
		}
	}

	allocCount = (surface->triCount + 1) & ~1;
	size = (surface->triCount + 1) * 3 * sizeof( unsigned short );
	surface->triIndices = (unsigned short *)Alloc( size );
#line 188
	assert( surface->triIndices );
	for ( vertIndex = 0; vertIndex < surface->triCount * 3; vertIndex++ )
	{
		surface->triIndices[vertIndex] = ConsumeShort( pos );
	}
	if ( allocCount != surface->triCount )
	{
#line 199
		sanityCheck( allocCount == surface->triCount + 1 );
		surface->triIndices[vertIndex] = surface->triIndices[vertIndex - 1];
		surface->triIndices[vertIndex + 1] = surface->triIndices[vertIndex - 1];
		surface->triIndices[vertIndex + 2] = surface->triIndices[vertIndex - 1];
		surface->triCount++;
	}
	return surface;
}
