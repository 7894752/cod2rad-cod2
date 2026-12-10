/*
===========================================================================
Call of Duty 2 (2005) - xmodel management (xanim/xmodel), as linked into cod2rad (2006).
===========================================================================
*/
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "../universal/com_memory.h"
#include "xmodel.h"
#include "../qcommon/cm_tracebox.h"
int marker_xmodel;
/* Replacement model of the game's xmodel code; unused in this tool. The name is a guess
   (the game's xmodel code has ReplaceXModel and "Could not load replacement model"). */
XModel *g_replacementModel;
#line 12

/*
Dead-code reconstruction (not original source).
Fallback model storage, corroborated by original type records and sibling
symbols. The source declaration and inclusion here are inferred.
*/
struct XModelDefault
{
	unsigned short boneNames[1];
	XBoneHierarchy_s hierarchy;
	XModelParts_s modelParts;
	XModelSurfs_s modelSurf;
	XBoneInfo_s boneInfo;
	unsigned char partClassification[1];
	unsigned short surfNames[1];
};

XModelDefault g_default = { 0 };
void SL_RemoveRefToString( unsigned int stringValue );
/*
Dead-code reconstruction (not original source).
Optimization-state setter corroborated by a sibling implementation.
The local state declaration and its inclusion here are inferred.
*/
static int g_optimize = 0;

void XModelSetOptimize( int optimize )
{
    g_optimize = optimize;
}


#line 32
/*
=============
XModelBad
=============
*/
int XModelBad( const XModel *model )
{
	assert( model );
	return model->bad;
}

/*
=============
XModelFree
=============
*/
void XModelFree( XModel *model )
{
	int lod;
	int surfIndex;

	if ( XModelBad( model ) )
		return;
	for ( lod = 0; lod < MAX_LODS; lod++ )
	{
		if ( model->lodInfo[lod].surfNames )
		{
			for ( surfIndex = 0; surfIndex < model->lodInfo[lod].numsurfs; surfIndex++ )
				SL_RemoveRefToString( model->lodInfo[lod].surfNames[surfIndex] );
			model->lodInfo[lod].surfNames = NULL;
		}
	}
}

/*
=============
XModelPartsFindData
=============
*/
XModelParts_s *XModelPartsFindData( const char *name )
{
	return (XModelParts_s *)Hunk_FindDataForFile( 3, name );
}

/*
=============
XModelPartsSetData
=============
*/
void XModelPartsSetData( const char *name, XModelParts_s *modelParts, void *( *Alloc )( int size ) )
{
	Hunk_SetDataForFile( 3, name, modelParts, Alloc );
}

/*
=============
XModelSurfsFindData
=============
*/
XModelSurfs_s *XModelSurfsFindData( const char *name )
{
	return (XModelSurfs_s *)Hunk_FindDataForFile( 2, name );
}

/*
=============
XModelSurfsSetData
=============
*/
void XModelSurfsSetData( const char *name, XModelSurfs_s *modelSurfs, void *( *Alloc )( int size ) )
{
	Hunk_SetDataForFile( 2, name, modelSurfs, Alloc );
}

/*
=============
XModelPrecache
=============
*/
XModel *XModelPrecache( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) )
{
	XModel *model;

	model = (XModel *)Hunk_FindDataForFile( 4, name );
	if ( model )
		return model;
	model = XModelLoad( name, Alloc, AllocColl );
	if ( model )
	{
		model->name = Hunk_SetDataForFile( 4, name, model, Alloc );
		return model;
	}
	return NULL;
}

#line 340
/*
=============
XModelGetBoneIndex
=============
*/
int XModelGetBoneIndex( const XModel *model, unsigned int name )
{
	int numBones;
	const unsigned short *boneNames;
	int boneIndex;

	boneNames = model->parts->hierarchy->names;
	numBones = model->parts->numBones;
	assert( numBones < DOBJ_MAX_PARTS );
	for ( boneIndex = numBones - 1; boneIndex >= 0; boneIndex-- )
	{
		if ( name == boneNames[boneIndex] )
			break;
	}
	return boneIndex;
}

/*
=============
XModelGetBounds
=============
*/
void XModelGetBounds( const XModel *model, float mins[3], float maxs[3] )
{
	Vec3Copy( model->mins, mins );
	Vec3Copy( model->maxs, maxs );
}

/*
Dead-code reconstruction (not original source).
Original function records and sibling diagnostics corroborate the line trace
and local transforms. Their inclusion here is inferred from shared constant
placement; these functions are discarded from the tool.
*/

#line 402
int XModelNumBones( const XModel *model );

/*
=============
LocalMatrixTransformVector
=============
*/
__inline void LocalMatrixTransformVector( const vec3_t in, const vec3_t matrix[3], vec3_t out )
{
    out[0] = in[0] * matrix[0][0] + in[1] * matrix[1][0] + in[2] * matrix[2][0];
    out[1] = in[0] * matrix[0][1] + in[1] * matrix[1][1] + in[2] * matrix[2][1];
    out[2] = in[0] * matrix[0][2] + in[1] * matrix[1][2] + in[2] * matrix[2][2];
}

/*
=============
LocalMatrixTransposeTransformVector
=============
*/
__inline void LocalMatrixTransposeTransformVector( const vec3_t in, const vec3_t matrix[3], vec3_t out )
{
    out[0] = in[0] * matrix[0][0] + in[1] * matrix[0][1] + in[2] * matrix[0][2];
    out[1] = in[0] * matrix[1][0] + in[1] * matrix[1][1] + in[2] * matrix[1][2];
    out[2] = in[0] * matrix[2][0] + in[1] * matrix[2][1] + in[2] * matrix[2][2];
}

#line 483
int XModelTraceLine( const XModel *model, trace_t *results, const DObjAnimMat *boneMtxList,
                    vec3_t localStart, vec3_t localEnd, int contentmask )
{
    int numBones;
    int boneIdx;
    const DObjAnimMat *boneMtx;
    vec3_t axis[3];
    vec3_t start, end;
    TraceExtents boneExtents;
    int partIndex;
    XModelCollSurf_s *csurf;
    XModelCollTri_s *ctri;
    vec3_t delta, hitpoint, normal;
    float endDist, startDist;
    float frac, hitFrac, s, t;
    int i, j;

    numBones = XModelNumBones( model );
    partIndex = -1;
    for ( i = 0; i < model->numCollSurfs; i++ )
    {
        csurf = &model->collSurfs[i];
        if ( !(csurf->contents & contentmask) )
            continue;

        boneIdx = csurf->boneIdx;
#line 516
        assert( boneIdx >= 0 );
        assert( boneIdx < numBones );
        boneMtx = &boneMtxList[boneIdx];
        Vec3Sub( localStart, boneMtx->trans, start );
        Vec3Sub( localEnd, boneMtx->trans, end );
        LocalConvertQuatToMat( boneMtx, axis );
        LocalMatrixTransposeTransformVector( start, axis, boneExtents.start );
        LocalMatrixTransposeTransformVector( end, axis, boneExtents.end );
        CM_CalcTraceEntents( &boneExtents );
        if ( CM_TraceBox( &boneExtents, csurf->mins, csurf->maxs, results->fraction ) )
            continue;

        Vec3Sub( boneExtents.end, boneExtents.start, delta );
        for ( j = 0; j < csurf->numCollTris; j++ )
        {
            ctri = &csurf->collTris[j];
            endDist = Vec3Dot( boneExtents.end, ctri->plane ) - ctri->plane[3];
            if ( endDist >= 0.0f )
                continue;
            startDist = Vec3Dot( boneExtents.start, ctri->plane ) - ctri->plane[3];
            if ( startDist <= 0.0f )
                continue;

            frac = I_fmax( 0.0f, (startDist - 0.125f) / (startDist - endDist) );
            if ( frac >= results->fraction )
                continue;

            hitFrac = startDist / (startDist - endDist);
            Vec3Mad( boneExtents.start, hitFrac, delta, hitpoint );
            s = Vec3Dot( hitpoint, ctri->svec ) - ctri->svec[3];
            if ( s < -0.001f || s > 1.001f )
                continue;
            t = Vec3Dot( hitpoint, ctri->tvec ) - ctri->tvec[3];
            if ( t < -0.001f || s + t > 1.001f )
                continue;

            results->startsolid = 0;
            results->allsolid = 0;
            results->fraction = frac;
#line 573
            sanityCheckWithFloat( results->fraction >= 0 && results->fraction <= 1.0f, results->fraction );
            results->surfaceFlags = csurf->surfFlags;
            results->contents = csurf->contents;
            Vec3Copy( ctri->plane, results->normal );
            partIndex = boneIdx;
        }
    }

    if ( partIndex < 0 )
        return -1;

    LocalConvertQuatToMat( &boneMtxList[partIndex], axis );
    LocalMatrixTransformVector( results->normal, axis, normal );
#line 587
    assertMsg( I_fabs( Vec3Length( normal ) - 1.0f ) < 0.01f, model->name );
    Vec3Copy( normal, results->normal );
    return partIndex;
}

/*
===========================================================================
Dead-code reconstruction (not original source).

The original CoD2 Mac unit and Xbox executable preserve this complete
family, its types, and its assertion expressions. Inclusion and placement
in the tool source are inferred. The name validator follows the Xbox
handling of both directory separators.
===========================================================================
*/

/*
=============
XModelPartsFree
=============
*/
void XModelPartsFree( XModelParts_s *model )
{
	unsigned short *boneNames;
	int i;
	int size;

	assert( model );
	boneNames = model->hierarchy->names;
	size = model->numBones;
	for ( i = 0; i < size; i++ )
		SL_RemoveRefToString( boneNames[i] );
}

/*
=============
XModelBoneNames
=============
*/
unsigned short *XModelBoneNames( XModel *model )
{
	return model->parts->hierarchy->names;
}

/*
=============
XModelGetLodName
=============
*/
const char *XModelGetLodName( const XModel *model, int lod )
{
	assert( lod >= 0 );
	return model->lodInfo[lod].filename;
}

/*
=============
XModelGetContents
=============
*/
int XModelGetContents( const XModel *model )
{
	assert( model );
	return model->contents;
}

/*
=============
XModelGetSkins
=============
*/
const trXSkin_t *XModelGetSkins( const XModel *model )
{
	return model->xskins;
}

/*
=============
XModelGetMemUsage
=============
*/
int XModelGetMemUsage( const XModel *model )
{
	return model->memUsage;
}

/*
=============
Com_ValidXModelName
=============
*/
bool Com_ValidXModelName( const char *name )
{
	return !strnicmp( name, "xmodel", 6 ) &&
		( name[6] == '/' || name[6] == '\\' );
}
