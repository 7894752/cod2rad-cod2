/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - static model collision for shadow traces.
===========================================================================
*/
#include "cmdline.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_shared.h"
#include "../src/qcommon/cm_tracebox.h"
#include "../cod2map/aabbtree.h"
extern "C" {
#include "../common/bspfile.h"
}
extern "C" {
#include "../cod2map/shaders.h"
}
#include "../src/xanim/dobj.h"
#include "../src/gfx_d3d/r_xsurface.h"
#include "../src/universal/surfaceflags.h"
#include "geometry.h"

#define MODEL_COLLISION_TREE_NODES	1024

struct ModelCollisionTri
{
	float plane[4];
	float edgePlanes[2][4];
	shaderInfo_s *material;
	float uv[3][2];
};

struct ModelCollisionAabbTree
{
	float bounds[2][3];
	int triangleCount;
	ModelCollisionTri *triangles;
	int childCount;
	ModelCollisionAabbTree *children;
};

struct ModelCollisionMesh
{
	const XModel *model;
	ModelCollisionAabbTree *tree;
	ModelCollisionMesh *next;
};

struct ModelCollision
{
	const ModelCollisionMesh *mesh;
	void *unused[2];
	float origin[3];
	float inverseAxis[3][3];
	float mins[3];
	float maxs[3];
	ModelCollision *next;
};

struct ModelCollisionPartition
{
	int axis;
	float distance;
	int modelCount;
	ModelCollision *models;
};

struct ModelCollisionGlobals
{
	ModelCollisionMesh *meshes;
	float maxZ;
	ModelCollision *unfiltered;
	ModelCollisionPartition nodes[MODEL_COLLISION_TREE_NODES - 1];	// complete binary tree: 2^10 - 1 nodes
};

ModelCollisionGlobals modelCollisionGlob;

void GetRotatedBounds( const float bounds[2][3], const float origin[3], const float axis[3][3], float rotatedBounds[2][3] );
void CollVec_ComputeTrianglePlanes( const float *p0, const float *p1, const float *p2, const float *normal, float *plane1,
									float *plane2 );

/*
=============
InitModelCollisionTree_r
=============
*/
static void InitModelCollisionTree_r( int index, const float mins[2], const float maxs[2] )
{
	float splitBounds[2];
	int axis;
	float distance;

	if ( index > ARRAY_COUNT( modelCollisionGlob.nodes ) )
		return;
	axis = maxs[0] - mins[0] < maxs[1] - mins[1];
	distance = ( mins[axis] + maxs[axis] ) * 0.5f;
	modelCollisionGlob.nodes[index].axis = axis;
	modelCollisionGlob.nodes[index].distance = distance;
	splitBounds[axis] = distance;
	splitBounds[1 - axis] = maxs[1 - axis];
	InitModelCollisionTree_r( 2 * index + 1, mins, splitBounds );
	splitBounds[1 - axis] = mins[1 - axis];
	InitModelCollisionTree_r( 2 * index + 2, splitBounds, maxs );
}

/*
=============
FilterModelCollisionIntoTree
=============
*/
static void FilterModelCollisionIntoTree( ModelCollision *model )
{
	unsigned int index;
	ModelCollisionPartition *node;

	if ( modelCollisionGlob.maxZ < model->maxs[2] )
		modelCollisionGlob.maxZ = model->maxs[2];
	index = 0;
	modelCollisionGlob.nodes[0].modelCount++;
	node = modelCollisionGlob.nodes;
	do
	{
		if ( model->maxs[node->axis] < node->distance - 0.001f )
			index = 2 * index + 1;
		else if ( model->mins[node->axis] > node->distance + 0.001f )
			index = 2 * index + 2;
		else
			break;
		node = &modelCollisionGlob.nodes[index];
		node->modelCount++;
	}
	while ( 2 * index + 2 < MODEL_COLLISION_TREE_NODES - 1 );
	model->next = node->models;
	node->models = model;
}

/*
=============
BuildModelCollision
=============
*/
void BuildModelCollision( const float mins[3], const float maxs[3] )
{
	ModelCollision *model;
	ModelCollision *next;

	InitModelCollisionTree_r( 0, mins, maxs );
	model = modelCollisionGlob.unfiltered;
	modelCollisionGlob.maxZ = -131072.0f;
	while ( model )
	{
		next = model->next;
		FilterModelCollisionIntoTree( model );
		model = next;
	}
	modelCollisionGlob.unfiltered = NULL;
}

#line 156
/*
=============
BuildStaticModelCollTree
=============
*/
static ModelCollisionAabbTree *BuildStaticModelCollTree( int triCount, ModelCollisionTri *triangles, float (*mins)[3], float (*maxs)[3] )
{
	GenericAabbTree treeNodes[8192];
	GenericAabbTreeOptions options;
	int nodeCount;
	ModelCollisionAabbTree *tree;
	int nodeIndex;
	int triIndex;

	options.itemCount = triCount;
	options.items = triangles;
	options.itemSize = sizeof( ModelCollisionTri );
	options.reorderBounds = 1;
	options.mins = mins;
	options.maxs = maxs;
	options.nodes = treeNodes;
	options.maxNodes = ARRAY_COUNT( treeNodes );
	options.minItemsPerLeaf = 16;
	options.maxLeafItems = 32;
	nodeCount = BuildAabbTree( &options );
	tree = new ModelCollisionAabbTree[nodeCount];
	if ( !tree )
		ErrorMsg( "Couldn't allocate %i bytes for model collision AABB tree", sizeof( ModelCollisionAabbTree ) * nodeCount );
	for ( nodeIndex = 0; nodeIndex < nodeCount; nodeIndex++ )
	{
		assert( treeNodes[nodeIndex].firstItem >= 0 );
		assert( treeNodes[nodeIndex].firstItem + treeNodes[nodeIndex].itemCount <= triCount );
		tree[nodeIndex].triangleCount = treeNodes[nodeIndex].itemCount;
		tree[nodeIndex].triangles = &triangles[treeNodes[nodeIndex].firstItem];
		tree[nodeIndex].childCount = treeNodes[nodeIndex].childCount;
		tree[nodeIndex].children = &tree[treeNodes[nodeIndex].firstChild];
		ClearBounds( tree[nodeIndex].bounds[0], tree[nodeIndex].bounds[1] );
		for ( triIndex = treeNodes[nodeIndex].firstItem; triIndex < treeNodes[nodeIndex].firstItem + treeNodes[nodeIndex].itemCount; triIndex++ )
			ExpandBounds( mins[triIndex], maxs[triIndex], tree[nodeIndex].bounds[0], tree[nodeIndex].bounds[1] );
	}
	return tree;
}

/*
=============
BuildStaticModelCollisionTri
=============
*/
static void BuildStaticModelCollisionTri( ModelCollisionTri *triangle, const unsigned short indices[3], shaderInfo_s *material,
										  const float (*positions)[3], const float (*texcoords)[2], float mins[3], float maxs[3] )
{
	PlaneFromPoints( triangle->plane, positions[indices[0]], positions[indices[1]], positions[indices[2]] );
	CollVec_ComputeTrianglePlanes( positions[indices[0]], positions[indices[1]], positions[indices[2]], triangle->plane,
								   triangle->edgePlanes[0], triangle->edgePlanes[1] );
	triangle->material = material;
	Vec2Copy( texcoords[indices[0]], triangle->uv[0] );
	Vec2Copy( texcoords[indices[1]], triangle->uv[1] );
	Vec2Copy( texcoords[indices[2]], triangle->uv[2] );
	Vec3Copy( positions[indices[0]], mins );
	Vec3Copy( positions[indices[0]], maxs );
	AddPointToBounds( positions[indices[1]], mins, maxs );
	AddPointToBounds( positions[indices[2]], mins, maxs );
}

/*
=============
BuildStaticModelCollisionMesh
=============
*/
const ModelCollisionMesh *BuildStaticModelCollisionMesh( const XModel *model )
{
	ModelCollisionMesh *mesh;
	DObjModel_s dobjModel;
	__declspec(align(16)) char objBuf[sizeof( DObj_s )];
	DObj_s *obj;
	__declspec(align(16)) char skelBuf[sizeof( DSkel ) - sizeof( DObjAnimMat ) + sizeof( DObjAnimMat ) * DOBJ_MAX_PARTS];
	int partBits[DOBJ_MAX_PART_BITS];
	char lods[DOBJ_MAX_SUBMODELS];
	DSurface_s surfaces[DOBJ_MAX_SURFS];
	int surfCount;
	__declspec(align(16)) DObjSkelMat boneMats[DOBJ_MAX_PARTS];
	shaderInfo_s *materials[DOBJ_MAX_SURFS];
	const char *materialName;
	int surfIndex;
	int triCount;
	ModelCollisionTri *triangles;
	float (*mins)[3];
	float (*maxs)[3];
	float positions[5450][3];
	float texcoords[5450][2];
	unsigned short indices[32704];
	XSurface_s *surface;
	int surfTriCount;
	int triIndex;

	mesh = new ModelCollisionMesh;
	if ( !mesh )
		ErrorMsg( "Out of memory for model collision mesh (%i bytes)", sizeof( *mesh ) );
	mesh->model = model;
	mesh->tree = NULL;
	mesh->next = modelCollisionGlob.meshes;
	modelCollisionGlob.meshes = mesh;
	if ( XModelBad( model ) )
		return mesh;
	obj = (DObj_s *)objBuf;
	dobjModel.model = (XModel *)model;
	dobjModel.boneName = NULL;
	dobjModel.ignoreCollision = 0;
	DObjCreate( &dobjModel, 1, NULL, objBuf, 0 );
	DObjCreateSkel( obj, skelBuf, 0 );
	memset( partBits, 0xff, sizeof( partBits ) );
	DObjCalcAnim( obj, partBits );
	DObjCalcSkel( obj, partBits );
	memset( lods, 0, sizeof( lods ) );
	surfCount = DObjGetSurfaces( obj, surfaces, partBits, lods );
	DObjGetSkelMatrices( obj, partBits, boneMats );
	triCount = 0;
	for ( surfIndex = 0; surfIndex < surfCount; surfIndex++ )
	{
		materialName = DObjGetSurfaceName( obj, surfaces[surfIndex].modelIndex, surfaces[surfIndex].surfaceIndex,
																		 lods[surfaces[surfIndex].modelIndex] );
		materials[surfIndex] = ShaderInfoForShader( materialName );
		if ( !( materials[surfIndex]->contents & ( CONTENTS_SOLID | CONTENTS_FOLIAGE | CONTENTS_CLIPSHOT ) )
			|| ( materials[surfIndex]->surfaceFlags & SURF_NOCASTSHADOW ) )
			materials[surfIndex] = NULL;
		else
			triCount += XSurfaceGetNumTris( DObjGetSurface( obj, surfaces[surfIndex].modelIndex, surfaces[surfIndex].surfaceIndex,
															lods[surfaces[surfIndex].modelIndex] ) );
	}
	if ( !triCount )
		return mesh;
	triangles = new ModelCollisionTri[triCount];
	if ( !triangles )
		ErrorMsg( "Out of memory for model collision triangles (%i bytes for %i tris)", sizeof( ModelCollisionTri ) * triCount, triCount );
	mins = new float[2 * triCount][3];
	if ( !mins )
		ErrorMsg( "Out of memory for model collision triangle bounds (%i bytes for %i tris)", sizeof( float[2][3] ) * triCount, triCount );
	maxs = mins + triCount;
	triCount = 0;
	for ( surfIndex = 0; surfIndex < surfCount; surfIndex++ )
	{
		if ( !materials[surfIndex] )
			continue;
		surface = DObjGetSurface( obj, surfaces[surfIndex].modelIndex, surfaces[surfIndex].surfaceIndex, lods[surfaces[surfIndex].modelIndex] );
		XSurfaceGetTris( surface, indices, 0 );
		XSurfaceGetVerts( surface, boneMats, positions[0], texcoords[0], NULL );
		surfTriCount = XSurfaceGetNumTris( surface );
		if ( indices[3 * surfTriCount - 3] == indices[3 * surfTriCount - 2] )
			surfTriCount--;
		for ( triIndex = 0; triIndex < surfTriCount; triIndex++ )
			BuildStaticModelCollisionTri( &triangles[triCount + triIndex], &indices[3 * triIndex], materials[surfIndex], positions, texcoords,
										  mins[triCount + triIndex], maxs[triCount + triIndex] );
		triCount += surfTriCount;
	}
	mesh->tree = BuildStaticModelCollTree( triCount, triangles, mins, maxs );
	delete[] mins;
	return mesh;
#line 309
}

/*
=============
FindStaticModelCollisionMesh
=============
*/
static const ModelCollisionMesh *FindStaticModelCollisionMesh( const XModel *model )
{
	const ModelCollisionMesh *mesh;

	for ( mesh = modelCollisionGlob.meshes; mesh; mesh = mesh->next )
	{
		if ( mesh->model == model )
			return !mesh->tree ? NULL : mesh;
	}
	mesh = BuildStaticModelCollisionMesh( model );
	return !mesh->tree ? NULL : mesh;
}

#line 333
/*
=============
AddStaticModelCollision
=============
*/
void AddStaticModelCollision( const XModel *model, const float scale[3], const orientation_t *orientation, float outCenter[3], float *outBoxHeight )
{
	const ModelCollisionMesh *mesh;
	float axis[3][3];
	float absBounds[2][3];
	ModelCollision *instance;

	mesh = FindStaticModelCollisionMesh( model );
	if ( !mesh )
	{
		Vec3Copy( orientation->origin, outCenter );
		return;
	}
	Vec3Scale( orientation->axis[0], scale[0], axis[0] );
	Vec3Scale( orientation->axis[1], scale[1], axis[1] );
	Vec3Scale( orientation->axis[2], scale[2], axis[2] );
	GetRotatedBounds( mesh->tree->bounds, orientation->origin, axis, absBounds );
	Vec3Avg( absBounds[0], absBounds[1], outCenter );
	*outBoxHeight = Vec3Distance( absBounds[0], absBounds[1] );
	assertWithFloat( *outBoxHeight >= 0, *outBoxHeight );

	if ( !options.modelShadows )
		return;

	assert( absBounds[1][0] - absBounds[0][0] >= 0 );
	assert( absBounds[1][1] - absBounds[0][1] >= 0 );
	assert( absBounds[1][2] - absBounds[0][2] >= 0 );
	instance = new ModelCollision;
	if ( !instance )
		ErrorMsg( "Out of memory on static model instance" );
	instance->next = modelCollisionGlob.unfiltered;
	modelCollisionGlob.unfiltered = instance;
	instance->mesh = mesh;
	Vec3Copy( orientation->origin, instance->origin );
	MatrixInverse( axis, instance->inverseAxis );
	Vec3Copy( absBounds[0], instance->mins );
	Vec3Copy( absBounds[1], instance->maxs );
}

/*
=============
TraceModelCollisionTree_r
=============
*/
static bool TraceModelCollisionTree_r( const ModelCollisionAabbTree *tree, const TraceExtents *extents )
{
	int childIndex;
	int triIndex;
	const ModelCollisionTri *triangle;
	float bary0;
	float bary1;
	float st[2];

	if ( CM_TraceBox( extents, tree->bounds[0], tree->bounds[1], 1.0f ) )
		return false;
	if ( tree->childCount )
	{
		for ( childIndex = 0; childIndex < tree->childCount; childIndex++ )
		{
			if ( TraceModelCollisionTree_r( &tree->children[childIndex], extents ) )
				return true;
		}
		return false;
	}
	for ( triIndex = 0; triIndex < tree->triangleCount; triIndex++ )
	{
		triangle = &tree->triangles[triIndex];
		if ( !IntersectSegmentWithTriangle( triangle->plane, triangle->edgePlanes, extents->start, extents->end, &bary0, &bary1 ) )
			continue;
		if ( !triangle->material->alphaMask )
			return true;
		Vec2Scale( triangle->uv[0], 1.0f - bary0 - bary1, st );
		Vec2Mad( st, bary0, triangle->uv[1], st );
		Vec2Mad( st, bary1, triangle->uv[2], st );
		if ( MaterialAlphaIsOpaque( triangle->material, st ) )
			return true;
	}
	return false;
}

/*
=============
TraceModelList
=============
*/
static bool TraceModelList( const ModelCollision *models, const TraceExtents *extents )
{
	const ModelCollision *model;
	TraceExtents localExtents;
	float point[3];

	for ( model = models; model; model = model->next )
	{
		if ( CM_TraceBox( extents, model->mins, model->maxs, 1.0f ) )
			continue;
		Vec3Sub( extents->start, model->origin, point );
		MatrixTransformVector( point, model->inverseAxis, localExtents.start );
		Vec3Sub( extents->end, model->origin, point );
		MatrixTransformVector( point, model->inverseAxis, localExtents.end );
		CM_CalcTraceEntents( &localExtents );
		if ( TraceModelCollisionTree_r( model->mesh->tree, &localExtents ) )
			return true;
	}
	return false;
}

#line 452
/*
=============
TraceStaticModels_r
=============
*/
static bool TraceStaticModels_r( int index, const float start[3], const float end[3] )
{
	TraceExtents extents;
	const ModelCollisionPartition *node;
	float fraction;
	float middle[3];

	if ( start[2] >= modelCollisionGlob.maxZ && end[2] >= modelCollisionGlob.maxZ )
		return false;
	Vec3Copy( start, extents.start );
	Vec3Copy( end, extents.end );
	CM_CalcTraceEntents( &extents );
	for ( ;; )
	{
		node = &modelCollisionGlob.nodes[index];
		if ( !node->modelCount )
			return false;
		if ( TraceModelList( node->models, &extents ) )
			return true;
		if ( (unsigned int)( 2 * index + 2 ) >= MODEL_COLLISION_TREE_NODES - 1 )
			return false;
		if ( start[node->axis] <= node->distance && end[node->axis] <= node->distance )
		{
			index = 2 * index + 1;
			continue;
		}
		if ( start[node->axis] >= node->distance && end[node->axis] >= node->distance )
		{
			index = 2 * index + 2;
			continue;
		}
#line 485
		sanityCheck( end[node->axis] - start[node->axis] != 0 );
		fraction = ( node->distance - start[node->axis] ) / ( end[node->axis] - start[node->axis] );
		Vec3Lerp( start, end, fraction, middle );
		middle[node->axis] = node->distance;
		if ( start[node->axis] < node->distance )
		{
			if ( TraceStaticModels_r( 2 * index + 1, start, middle ) )
				return true;
			return TraceStaticModels_r( 2 * index + 2, middle, end );
		}
		if ( TraceStaticModels_r( 2 * index + 2, start, middle ) )
			return true;
		return TraceStaticModels_r( 2 * index + 1, middle, end );
	}
}

/*
=============
TraceStaticModels
=============
*/
bool TraceStaticModels( const float start[3], const float end[3] )
{
	return TraceStaticModels_r( 0, start, end );
}
