/*
===========================================================================
Call of Duty 2 (2005) - xmodel file loading (xanim/xmodel_load_obj), as linked into cod2rad (2006).
Reads the xmodel, xmodelparts and xmodelsurfs files (version 20).
===========================================================================
*/
#include <string.h>
#include <math.h>
#include <float.h>
#include <limits.h>
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "../../common/q_shared.h"
#include "../universal/surfaceflags.h"
#include "xmodel.h"
#include "../universal/consumedata.h"
int marker_xmodel_load_obj;
#define XMODEL_VERSION		20

struct XModelSurfs_s;

struct XModelConfigEntry
{
	char filename[1024];
	float dist;
};

typedef struct
{
	XModelConfigEntry entries[MAX_LODS];
	float mins[3];
	float maxs[3];
	int collLod;
	unsigned char flags;
} XModelConfig;

extern "C" int FS_ReadFile( const char *qpath, void **buffer );
extern "C" void FS_FreeFile( void *buffer );
void QuatMultiply( const vec4_t a, const vec4_t b, vec4_t out );
void PrintMsg( const char *fmt, ... );
XModelParts_s *XModelPartsFindData( const char *name );
void XModelPartsSetData( const char *name, XModelParts_s *modelParts, void *(*Alloc)( int size ) );
XModelSurfs_s *XModelSurfsFindData( const char *name );
void XModelSurfsSetData( const char *name, XModelSurfs_s *modelSurfs, void *(*Alloc)( int size ) );
unsigned int SL_GetStringOfLen( const char *str, unsigned int user, unsigned int len, int type );
unsigned int SL_GetString_( const char *str, unsigned int user, int type );
XSurface_s *XModelReadSurface( XModel *model, int partBits[DOBJ_MAX_PART_BITS], const unsigned char **pos, void *(*Alloc)( int size ) );

#line 16
/*
=============
ConsumeQuatNoSwap
=============
*/
static void ConsumeQuatNoSwap( const unsigned char **pos, short *quat )
{
	int iQ[4];
	int temp;
	quat[0] = ConsumeShort( pos );
	quat[1] = ConsumeShort( pos );
	quat[2] = ConsumeShort( pos );
	iQ[0] = quat[0];
	iQ[1] = quat[1];
	iQ[2] = quat[2];
	temp = SHRT_MAX * SHRT_MAX - iQ[2] * iQ[2] - iQ[1] * iQ[1] - iQ[0] * iQ[0];
	if ( temp > 0 )
		iQ[3] = (int)floor( sqrt( (float)temp ) + 0.5f );
	else
		iQ[3] = 0;
	assert( iQ[3] == (short)iQ[3] );
	quat[3] = iQ[3];
}

/*
=============
XModelCalcBasePose
=============
*/
static void XModelCalcBasePose( XModelParts_s *modelParts )
{
	const unsigned char *parentList;
	int numBones;
	const short *quats;
	const float *trans;
	DObjAnimMat *quatTrans;
	int boneCount;
	float tempQuat[4];
	float lenSq;

	parentList = modelParts->hierarchy->parentList;
	numBones = modelParts->numBones;
	quats = modelParts->quats;
	trans = modelParts->trans;
	quatTrans = modelParts->skel.mat;
	for ( boneCount = modelParts->numRootBones; boneCount; boneCount-- )
	{
		Vec3Set( quatTrans->quat, 0.0f, 0.0f, 0.0f );
		quatTrans->quat[3] = 1.0f;
		Vec3Set( quatTrans->trans, 0.0f, 0.0f, 0.0f );
		quatTrans->transWeight = 2.0f;
		quatTrans++;
	}
	for ( boneCount = numBones - modelParts->numRootBones; boneCount; boneCount-- )
	{
		tempQuat[0] = quats[0] * ( 1.0f / SHRT_MAX );
		tempQuat[1] = quats[1] * ( 1.0f / SHRT_MAX );
		tempQuat[2] = quats[2] * ( 1.0f / SHRT_MAX );
		tempQuat[3] = quats[3] * ( 1.0f / SHRT_MAX );
		QuatMultiply( tempQuat, ( quatTrans - *parentList )->quat, quatTrans->quat );
		lenSq = Vec4LengthSq( quatTrans->quat );
		if ( lenSq != 0.0f )
		{
			quatTrans->transWeight = 2.0f / lenSq;
		}
		else
		{
			quatTrans->quat[3] = 1.0f;
			quatTrans->transWeight = 2.0f;
		}
		LocalMatrixTransformVectorQuatTrans( trans, quatTrans - *parentList, quatTrans->trans );
		quats += 4;
		trans += 3;
		quatTrans++;
		parentList++;
	}
	memset( modelParts->skel.animPartBits, 0xff, sizeof( modelParts->skel.animPartBits ) );
	memset( modelParts->skel.skelPartBits, 0xff, sizeof( modelParts->skel.skelPartBits ) );
}

#line 91
/*
=============
XModelPartsLoadFile
=============
*/
static XModelParts_s *XModelPartsLoadFile( XModel *model, const char *name, void *(*Alloc)( int size ) )
{
	char filename[MAX_QPATH];
	unsigned char *buf;
	const unsigned char *pos;
	int fileSize;
	short version;
	short numChildBones;
	short numRootBones;
	short numBones;
	int size;
	unsigned short *boneNames;
	XBoneHierarchy_s *hierarchy;
	unsigned char *parentList;
	XModelParts_s *modelParts;
	short *quats;
	float *trans;
	int i;
	int index;
	int len;

	if ( Com_sprintf( filename, sizeof( filename ), "xmodelparts/%s", name ) < 0 )
	{
		PrintMsg( "^1ERROR: filename '%s' too long\n", filename );
		return NULL;
	}
	fileSize = FS_ReadFile( filename, (void **)&buf );
	if ( fileSize < 0 )
	{
		assert( !buf );
		PrintMsg( "^1ERROR: xmodelparts '%s' not found\n", name );
		return NULL;
	}
	if ( !fileSize )
	{
		PrintMsg( "^1ERROR: xmodelparts '%s' has 0 length\n", name );
		FS_FreeFile( buf );
		return NULL;
	}

#line 137
	assert( buf );
	pos = buf;
	version = ConsumeShort( &pos );
	if ( version != XMODEL_VERSION )
	{
		FS_FreeFile( buf );
		PrintMsg( "^1ERROR: xmodelparts '%s' out of date (version %d, expecting %d).\n", name, version, XMODEL_VERSION );
		return NULL;
	}
	numChildBones = ConsumeShort( &pos );
	numRootBones = ConsumeShort( &pos );
	numBones = numChildBones + numRootBones;
	size = sizeof( unsigned short ) * numBones;
	boneNames = (unsigned short *)Alloc( size );
	model->memUsage += size;
	if ( numBones >= DOBJ_MAX_PARTS )
	{
		FS_FreeFile( buf );
		PrintMsg( "^1ERROR: xmodel '%s' has more than %d bones\n", name, DOBJ_MAX_PARTS - 1 );
		return NULL;
	}
	size = sizeof( XBoneHierarchy_s ) + ( numChildBones - 1 ) * sizeof( hierarchy->parentList[0] );
	hierarchy = (XBoneHierarchy_s *)Alloc( size );
	model->memUsage += size;
	hierarchy->names = boneNames;
	parentList = hierarchy->parentList;
	size = sizeof( XModelParts_s ) + ( numBones - 1 ) * sizeof( DObjAnimMat );
	modelParts = (XModelParts_s *)Alloc( size );
	model->memUsage += size;
	modelParts->hierarchy = hierarchy;
	if ( numChildBones )
	{
		size = sizeof( short[4] ) * numChildBones;
		modelParts->quats = (short *)Alloc( size );
		model->memUsage += size;
		size = sizeof( float[4] ) * numChildBones;
		modelParts->trans = (float *)Alloc( size );
		model->memUsage += size;
	}
	else
	{
		modelParts->quats = NULL;
		modelParts->trans = NULL;
	}
	size = sizeof( unsigned char ) * numBones;
	modelParts->partClassification = (unsigned char *)Alloc( size );
	model->memUsage += size;

#line 201
	modelParts->numBones = numBones;
	modelParts->numRootBones = numRootBones;
	quats = modelParts->quats;
	trans = modelParts->trans;
	for ( i = numRootBones; i < numBones; i++ )
	{
		index = *pos++;
		assert( index >= 0 );
		assert( index < i );
		*parentList = i - index;
		assert( i - index == *parentList );
		trans[0] = ConsumeFloat( &pos );
		trans[1] = ConsumeFloat( &pos );
		trans[2] = ConsumeFloat( &pos );
		ConsumeQuatNoSwap( &pos, quats );
		quats += 4;
		trans += 3;
		parentList++;
	}
	for ( i = 0; i < numBones; i++ )
	{
		len = strlen( (const char *)pos ) + 1;
		boneNames[i] = SL_GetStringOfLen( (const char *)pos, 0, len, 10 );
		pos += len;
	}
	memcpy( modelParts->partClassification, pos, numBones );
	FS_FreeFile( buf );
	XModelCalcBasePose( modelParts );
	return modelParts;
}

/*
=============
XModelLoadConfigFile
=============
*/
static bool XModelLoadConfigFile( const char *name, const unsigned char **pos, XModelConfig *config )
{
	short version;
	int lodIndex;

	version = ConsumeShort( pos );
	if ( version != XMODEL_VERSION )
	{
		PrintMsg( "^1ERROR: xmodel '%s' out of date (version %d, expecting %d).\n", name, version, XMODEL_VERSION );
		return false;
	}
	config->flags = *(*pos)++;
	config->mins[0] = ConsumeFloat( pos );
	config->mins[1] = ConsumeFloat( pos );
	config->mins[2] = ConsumeFloat( pos );
	config->maxs[0] = ConsumeFloat( pos );
	config->maxs[1] = ConsumeFloat( pos );
	config->maxs[2] = ConsumeFloat( pos );
	for ( lodIndex = 0; lodIndex < MAX_LODS; lodIndex++ )
	{
		config->entries[lodIndex].dist = ConsumeFloat( pos );
		strcpy( config->entries[lodIndex].filename, (const char *)*pos );
		*pos += strlen( (const char *)*pos ) + 1;
	}
	config->collLod = ConsumeLong( pos );
	return true;
}

#line 268
/*
=============
XModelLoadCollData
=============
*/
static void XModelLoadCollData( const unsigned char **pos, XModel *model, void *(*AllocColl)( int size ), const char *name )
{
	int surfIndex;
	XModelCollSurf_s *surf;
	int triIndex;
	XModelCollTri_s *tri;

	assert( !model->contents );
	model->numCollSurfs = ConsumeLong( pos );
	if ( !model->numCollSurfs )
	{
		assert( !model->collSurfs );
		return;
	}

#line 293
	model->collSurfs = (XModelCollSurf_s *)AllocColl( sizeof( XModelCollSurf_s ) * model->numCollSurfs );
	for ( surfIndex = 0; surfIndex < model->numCollSurfs; surfIndex++ )
	{
		surf = &model->collSurfs[surfIndex];
		surf->numCollTris = ConsumeLong( pos );
		assert( surf->numCollTris );
		surf->collTris = (XModelCollTri_s *)AllocColl( sizeof( XModelCollTri_s ) * surf->numCollTris );

#line 304
		for ( triIndex = 0; triIndex < surf->numCollTris; triIndex++ )
		{
			tri = &surf->collTris[triIndex];
			tri->plane[0] = ConsumeFloat( pos );
			tri->plane[1] = ConsumeFloat( pos );
			tri->plane[2] = ConsumeFloat( pos );
			tri->plane[3] = ConsumeFloat( pos );
			assertMsg( I_fabs( Vec3Length( tri->plane ) - 1.0f ) < 0.01f, name );
			tri->svec[0] = ConsumeFloat( pos );
			tri->svec[1] = ConsumeFloat( pos );
			tri->svec[2] = ConsumeFloat( pos );
			tri->svec[3] = ConsumeFloat( pos );
			tri->tvec[0] = ConsumeFloat( pos );
			tri->tvec[1] = ConsumeFloat( pos );
			tri->tvec[2] = ConsumeFloat( pos );
			tri->tvec[3] = ConsumeFloat( pos );
		}

#line 327
		surf->mins[0] = ConsumeFloat( pos ) - 0.001f;
		surf->mins[1] = ConsumeFloat( pos ) - 0.001f;
		surf->mins[2] = ConsumeFloat( pos ) - 0.001f;
		surf->maxs[0] = ConsumeFloat( pos ) + 0.001f;
		surf->maxs[1] = ConsumeFloat( pos ) + 0.001f;
		surf->maxs[2] = ConsumeFloat( pos ) + 0.001f;
		surf->boneIdx = ConsumeLong( pos );
		surf->contents = ConsumeLong( pos ) & ~( CONTENTS_TRANSLUCENT | CONTENTS_NONCOLLIDING );
		assert( !surf->contents || (surf->boneIdx >= 0) );
		surf->surfFlags = ConsumeLong( pos );
		model->contents |= surf->contents;
	}
}

/*
=============
XModelPartsPrecache
=============
*/
static XModelParts_s *XModelPartsPrecache( XModel *model, const char *name, void *(*Alloc)( int size ) )
{
	XModelParts_s *modelParts;

	modelParts = XModelPartsFindData( name );
	if ( modelParts )
		return modelParts;
	modelParts = XModelPartsLoadFile( model, name, Alloc );
	if ( !modelParts )
	{
		PrintMsg( "^1ERROR: Cannot find xmodelparts '%s'.\n", name );
		return NULL;
	}
	XModelPartsSetData( name, modelParts, Alloc );
	return modelParts;
}

#line 360
/*
=============
XModelLoadFile
=============
*/
XModel *XModelLoadFile( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) )
{
	char filename[MAX_QPATH];
	unsigned char *buf;
	const unsigned char *pos;
	XModelConfig config;
	int nameLen[MAX_LODS];
	int nameSize;
	int i;
	int size;
	XModel *model;
	char *lodName;
	int surfIndex;
	const char *surfName;
	int numBones;

	XBoneInfo_s *boneInfo;
	float delta[3];

	if ( Com_sprintf( filename, sizeof( filename ), "xmodel/%s", name ) < 0 )
	{
		PrintMsg( "^1ERROR: filename '%s' too long\n", filename );
		return NULL;
	}
	size = FS_ReadFile( filename, (void **)&buf );
	if ( size < 0 )
	{
#line 397
		assert( !buf );
		if ( strstr( name, "shadow" ) )
			return NULL;
		PrintMsg( "^1ERROR: xmodel '%s' not found\n", name );
		return NULL;
	}
	if ( !size )
	{
		PrintMsg( "^1ERROR: xmodel '%s' has 0 length\n", name );
		FS_FreeFile( buf );
		return NULL;
	}
	pos = buf;
	if ( !XModelLoadConfigFile( name, &pos, &config ) )
	{
		FS_FreeFile( buf );
		return NULL;
	}
	nameSize = 0;
	for ( i = 0; i < MAX_LODS; i++ )
	{
		nameLen[i] = strlen( config.entries[i].filename ) + 1;
		nameSize += nameLen[i];
	}
	size = sizeof( XModel ) + nameSize;
	model = (XModel *)Alloc( size );
	model->memUsage = size;
	XModelLoadCollData( &pos, model, AllocColl, name );
	lodName = (char *)( model + 1 );
	model->numLods = 0;
	for ( i = 0; i < MAX_LODS; i++ )
	{
		strcpy( lodName, config.entries[i].filename );
		model->lodInfo[i].filename = lodName;
		if ( lodName[0] )
		{
			model->numLods++;
			model->lodInfo[i].numsurfs = ConsumeShort( &pos );
			size = sizeof( unsigned short ) * model->lodInfo[i].numsurfs;
			model->lodInfo[i].surfNames = (unsigned short *)Alloc( size );
			model->memUsage += size;
			for ( surfIndex = 0; surfIndex < model->lodInfo[i].numsurfs; surfIndex++ )
			{
				surfName = (const char *)pos;
				pos += strlen( surfName ) + 1;
				model->lodInfo[i].surfNames[surfIndex] = SL_GetString_( surfName, 0, 8 );
			}
		}
		else
		{
			model->lodInfo[i].surfNames = NULL;
		}
		model->lodInfo[i].dist = config.entries[i].dist;
		lodName += nameLen[i];
	}

#line 465
	assert( model->numLods );
	model->parts = XModelPartsPrecache( model, model->lodInfo[0].filename, Alloc );
	if ( !model->parts )
	{
		FS_FreeFile( buf );
		XModelFree( model );
		return NULL;
	}
	numBones = model->parts->numBones;
	size = sizeof( XBoneInfo_s ) * numBones;
	boneInfo = (XBoneInfo_s *)Alloc( size );
	model->memUsage += size;
	for ( i = 0; i < numBones; i++ )
	{
		float *mins = boneInfo[i].bounds[0];
		float *maxs = boneInfo[i].bounds[1];
		float *offset = boneInfo[i].offset;
		mins[0] = ConsumeFloat( &pos );
		mins[1] = ConsumeFloat( &pos );
		mins[2] = ConsumeFloat( &pos );
		maxs[0] = ConsumeFloat( &pos );
		maxs[1] = ConsumeFloat( &pos );
		maxs[2] = ConsumeFloat( &pos );
		Vec3Avg( mins, maxs, offset );
		Vec3Sub( maxs, offset, delta );
		boneInfo[i].radiusSquared = Vec3LengthSq( delta );
	}
	model->boneInfo = boneInfo;
	FS_FreeFile( buf );
	Vec3Copy( config.mins, model->mins );
	Vec3Copy( config.maxs, model->maxs );
	model->collLod = config.collLod;

#line 508
	assert( model->collLod < model->numLods );
	model->flags = config.flags;
	return model;
}

#line 544
/*
=============
XModelReadSurfaces
=============
*/
static void XModelReadSurfaces( XModel *model, const char *, XSurface_s **modelSurfs, int modelPartBits[DOBJ_MAX_PART_BITS], int surfCount, const unsigned char **pos,
								void *(*Alloc)( int size ) )
{
	int surfIndex;

	assert( modelSurfs );
	assert( modelPartBits );
	assert( surfCount > 0 );
	assert( pos );
	assert( *pos );
	for ( surfIndex = 0; surfIndex < surfCount; surfIndex++ )
		modelSurfs[surfIndex] = XModelReadSurface( model, modelPartBits, pos, Alloc );
}

#line 562
/*
=============
R_XModelSurfsLoadFile
=============
*/
static XModelSurfs_s *R_XModelSurfsLoadFile( XModel *model, const char *name, void *(*Alloc)( int size ), short modelNumSurfs, const char *modelName )
{
	char filename[MAX_QPATH];
	unsigned char *buf;
	const unsigned char *pos;
	int fileSize;
	short version;
	short numSurfs;
	int size;
	XModelSurfs_s *modelSurfs;

	if ( Com_sprintf( filename, sizeof( filename ), "xmodelsurfs/%s", name ) < 0 )
	{
		PrintMsg( "^1ERROR: filename '%s' too long\n", filename );
		return NULL;
	}
	fileSize = FS_ReadFile( filename, (void **)&buf );
	if ( fileSize < 0 )
	{
		assert( !buf );
		PrintMsg( "^1ERROR: xmodelsurf '%s' not found\n", name );
		return NULL;
	}
	if ( !fileSize )
	{
		PrintMsg( "^1ERROR: xmodelsurf '%s' has 0 length\n", name );
		FS_FreeFile( buf );
		return NULL;
	}

#line 598
	assert( buf );
	pos = buf;
	version = ConsumeShort( &pos );
	if ( version != XMODEL_VERSION )
	{
		FS_FreeFile( buf );
		PrintMsg( "^1ERROR: xmodelsurfs '%s' out of date (version %d, expecting %d).\n", name, version, XMODEL_VERSION );
		return NULL;
	}
	numSurfs = ConsumeShort( &pos );
	if ( numSurfs != modelNumSurfs )
	{
		FS_FreeFile( buf );
		PrintMsg( "^1ERROR: File conflict (between non-iwd and iwd file) on xmodelsurfs '%s' for xmodel '%s'.\n"
				  "Rename the export file to fix.\n", name, modelName );
		return NULL;
	}
	size = modelNumSurfs;
	size *= sizeof( XSurface_s * );
	size += sizeof( XModelSurfs_s );
	modelSurfs = (XModelSurfs_s *)Alloc( size );
	model->memUsage += size;
	modelSurfs->surfs = (XSurface_s **)( modelSurfs + 1 );
	XModelReadSurfaces( model, name, modelSurfs->surfs, modelSurfs->partBits, modelNumSurfs, &pos, Alloc );
	FS_FreeFile( buf );
	return modelSurfs;
}

#line 647
/*
=============
XModelSurfsPrecache
=============
*/
static XModelSurfs_s *XModelSurfsPrecache( XModel *model, const char *name, void *(*Alloc)( int size ), short numSurfs, const char *modelName )
{
	XModelSurfs_s *modelSurfs;

	modelSurfs = XModelSurfsFindData( name );
	if ( modelSurfs )
		return modelSurfs;
	modelSurfs = R_XModelSurfsLoadFile( model, name, Alloc, numSurfs, modelName );
	if ( !modelSurfs )
	{
		PrintMsg( "^1ERROR: Cannot find 'xmodelsurfs '%s'.\n", name );
		return NULL;
	}
	XModelSurfsSetData( name, modelSurfs, Alloc );
	return modelSurfs;
}

#line 648
/*
=============
XModelLoadSurfaces
=============
*/
static bool XModelLoadSurfaces( XModel *model, void *(*Alloc)( int size ) )
{
	int lodIndex;
	XModelLodInfo_s *lodInfo;

	assert( model );
	assert( model->lodInfo[0].filename[0] );
	for ( lodIndex = 0; lodIndex < MAX_LODS; lodIndex++ )
	{
		lodInfo = &model->lodInfo[lodIndex];
		if ( !lodInfo->filename[0] )
			return true;
		lodInfo->surfs = XModelSurfsPrecache( model, lodInfo->filename, Alloc, lodInfo->numsurfs, model->name );
		if ( !lodInfo->surfs )
			return false;
	}
	return true;
}

/*
=============
XModelLoad
=============
*/
XModel *XModelLoad( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) )
{
	XModel *model;

	model = XModelLoadFile( name, Alloc, AllocColl );
	if ( !model )
		return NULL;
	if ( !XModelLoadSurfaces( model, Alloc ) )
	{
		XModelFree( model );
		return NULL;
	}
	return model;
}

/*
Dead-code reconstruction (not original source).
Reconstructed from the complete original CoD2 Mac PPC and i386 routine in
xanim/xmodel_load_obj.cpp. Its inclusion in cod2rad is inferred; the original
Windows declaration and the inner component-loop local name are not preserved.
*/
#line 711
int XModelGetStaticBounds( const XModel *model, float axis[3][3], float *mins, float *maxs )
{
	XModelCollSurf_s *csurf;
	int i, k;
	vec3_t corner;
	vec3_t rotated;

	if ( !model->numCollSurfs )
		return 0;

	Vec3Set( mins, FLT_MAX, FLT_MAX, FLT_MAX );
	Vec3Set( maxs, -FLT_MAX, -FLT_MAX, -FLT_MAX );

#line 728
	for ( i = 0; i < model->numCollSurfs; i++ )
	{
		csurf = &model->collSurfs[i];

		for ( k = 0; k < 8; k++ )
		{
			corner[0] = ( k & 1 ) ? csurf->mins[0] : csurf->maxs[0];
			corner[1] = ( k & 2 ) ? csurf->mins[1] : csurf->maxs[1];
			corner[2] = ( k & 4 ) ? csurf->mins[2] : csurf->maxs[2];

			MatrixTransformVector( corner, axis, rotated );

			for ( int j = 0; j < ARRAY_COUNT( rotated ); j++ )
			{
				if ( rotated[j] < mins[j] )
					mins[j] = rotated[j];
				if ( rotated[j] > maxs[j] )
					maxs[j] = rotated[j];
			}
		}
	}

	return 1;
}
