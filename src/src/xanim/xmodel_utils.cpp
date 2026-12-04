/*
===========================================================================
Call of Duty 2 (2005) - xmodel accessors (xanim/xmodel_utils), as linked into cod2rad (2006).
===========================================================================
*/
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "xmodel.h"
const char *SL_ConvertToString( unsigned int );

int marker_xmodel_utils;

struct TestLod
{
	bool enabled;
	float dist;
};

static TestLod g_testLods[MAX_LODS];
/*
=============
XModelGetName
=============
*/
const char *XModelGetName( const XModel *model )
{
	return model->name;
}

/*
Dead-code reconstruction (not original source)
The original game utility unit defines these accessors before the surface
accessor. Its checks share the utility file name with the live surface checks.
*/
#line 34
unsigned char XModelGetFlags( const XModel *model )
{
	return model->flags;
}

/*
=============
XModelGetSurfaceName
=============
*/
#line 45
const char *XModelGetSurfaceName( const XModel *model, int subMatIndex, int lod )
{
	unsigned short name;

	assert( lod >= 0 );
	assert( (unsigned)subMatIndex < model->lodInfo[lod].numsurfs );

	name = model->lodInfo[lod].surfNames[subMatIndex];
	return name ? SL_ConvertToString( name ) : "DEFAULT";
}

#line 57
/*
=============
XModelGetSurfaces
=============
*/
int XModelGetSurfaces( const XModel *model, XSurface_s ***surfaces, int lod, int **partBits )
{
	const XModelLodInfo_s *lodInfo;

	assert( model );
	assert( surfaces );
	assert( lod >= 0 );
	lodInfo = &model->lodInfo[lod];

	assert( lodInfo->surfs );
	*surfaces = lodInfo->surfs->surfs;
	*partBits = lodInfo->surfs->partBits;
	return lodInfo->numsurfs;
}

/*
Dead-code reconstruction (not original source)
The original game utility unit also defines these accessors and the test-LOD
setter. The base-pose accessor translates an offset in skeletal matrices into
an offset in animation matrices; the original checks do not round that offset.
*/
#line 84
int XModelGetNumLods( const XModel *model )
{
	return model->numLods;
}

/*
=============
XModelNumBones
=============
*/
#line 95
int XModelNumBones( const XModel *model )
{
	return model->parts->numBones;
}

/*
=============
XModelGetBasePose
=============
*/
#line 107
const DObjAnimMat *XModelGetBasePose( const XModel *model )
{
	return model->parts->skel.mat;
}

/*
=============
XModelGetBasePoseBone
=============
*/
#line 113
const DObjAnimMat *XModelGetBasePoseBone( const XModel *model, int skelMatBoneOffset )
{
#line 117
	assert( model );
	assert( model->parts );
	assertMsg( skelMatBoneOffset >= 0 && skelMatBoneOffset < model->parts->numBones * sizeof( DObjSkelMat ), va( "%i, %i", skelMatBoneOffset, model->parts->numBones ) );

	return (const DObjAnimMat *)( (const char *)model->parts->skel.mat + (unsigned)skelMatBoneOffset / (sizeof( DObjSkelMat ) / sizeof( DObjAnimMat )) );
}

/*
=============
XModelGetLodOutDist
=============
*/
#line 135
float XModelGetLodOutDist( const XModel *model )
{
	int lodMax;

	lodMax = model->numLods - 1;
	return g_testLods[lodMax].enabled ? g_testLods[lodMax].dist : model->lodInfo[lodMax].dist;
}

/*
=============
XModelGetLodForDist
=============
*/
#line 149
int XModelGetLodForDist( const XModel *model, float dist )
{
	const XModelLodInfo_s *lodInfo;
	int lodCount;
	int lodIndex;
	float lodDist;

	lodCount = XModelGetNumLods( model );
	lodInfo = model->lodInfo;
	for ( lodIndex = 0; lodIndex < lodCount; lodIndex++, lodInfo++ )
	{
		lodDist = g_testLods[lodIndex].enabled ? g_testLods[lodIndex].dist : lodInfo->dist;
		if ( lodDist == 0.0f || dist < lodDist )
			return lodIndex;
	}
	return -1;
}

/*
=============
XModelSetTestLods
=============
*/
#line 175
void XModelSetTestLods( int lodLevel, float dist )
{
	assert( (unsigned)lodLevel < MAX_LODS );
	g_testLods[lodLevel].dist = dist;
	g_testLods[lodLevel].enabled = dist >= 0.0f;
}
