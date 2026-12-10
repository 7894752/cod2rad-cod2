/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - lit triangles, the triangle bsp and ray traces.
===========================================================================
*/
#include "cmdline.h"
#include <limits.h>
#include <float.h>
#include "../common/q_shared.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../src/universal/linearmapping.h"
#include "../common/q_round.h"

extern "C" {
#include "../common/bspfile.h"
}

extern "C" {
#include "../cod2map/shaders.h"
}
#include "geometry.h"
#include "lighting.h"
#include "threads.h"
#include "poly2d.h"

#define IS_POW2( x )		(((x) & ((x) - 1)) == 0)
#define MAX_LIGHTING_BSP_NODES	((32 * 1024) * 8)
#define MAX_LIGHTING_BSP_LEAFS	(MAX_LIGHTING_BSP_NODES + 1)
#define MAX_TRIANGLES_WITHOUT_BSP_SPLIT	16
#define MAX_TRIANGLES_FOR_NONAXIAL_SPLIT_SEARCH	128
#define MATERIAL_TOOLFLAG_MODE_MASK 0x70
#define MATERIAL_TOOLFLAG_OPAQUE_SHADOW_MODE 0x10

struct LightingBspNode
{
	float plane[4];
	int children[2];
};

struct LightingBspLeaf
{
	int triangleCount;
	int firstTriangleRef;
};

struct VectorFromCoordinates
{
	float origin[3];
	float x[3];
	float y[3];
};

struct TransferThreadData
{
	int threadIndex;
	int lightmapIndex;
	VectorFromCoordinates point;
	VectorFromCoordinates tangent;
	VectorFromCoordinates binormal;
	VectorFromCoordinates normal;
};

struct GeometryGlobals
{
	int triangleCount;
	LitTriangle triangles[MAX_MAP_TRIANGLES];
	int vertexCount;
	float worldSpaceXyz[MAX_MAP_DRAW_VERTS][3];
	orientation_t modelOrientation[MAX_MAP_MODELS];
	int traceCount[MAX_QUANTUM_THREADS];
	int triRefCount;
	int triRefCapacity;
	LitTriangle **triangleRefs;
	int bspNodeCount;
	LightingBspNode *bspNodes;
	int bspLeafCount;
	LightingBspLeaf *bspLeaves;
	int sampleSubdivision;
	AreaCallback sampleCallback;
	float *triangleMins;
	float *triangleMaxs;
	float *trianglePlanes;
};

GeometryGlobals geoGlob;

void RegisterLightmap( int lmapIndex );
void BuildModelCollision( const float mins[3], const float maxs[3] );
void FindLightingTransfers( int threadIndex, const float point[3], const float basis[3][3], float areaScale, float subAreaScale,
							LightingSubSample *subSample );
void CollVec_ComputeTrianglePlanes( const float *p0, const float *p1, const float *p2, const float *normal, float *plane1,
									float *plane2 );

/*
=============
DeriveTriangleNormal
=============
*/
static float DeriveTriangleNormal( LitTriangle *triangle )
{
	const float *xyz[3];
	float edge0[3];
	float edge1[3];
	float length;

	xyz[0] = geoGlob.worldSpaceXyz[triangle->indices[0]];
	xyz[1] = geoGlob.worldSpaceXyz[triangle->indices[1]];
	xyz[2] = geoGlob.worldSpaceXyz[triangle->indices[2]];
	Vec3Sub( xyz[1], xyz[0], edge1 );
	Vec3Sub( xyz[2], xyz[0], edge0 );
	Vec3Cross( edge0, edge1, triangle->plane );
	length = Vec3Normalize( triangle->plane );
	if ( length == 0.0f )
		return length;
	triangle->plane[3] = Vec3Dot( triangle->plane, xyz[0] );
	CollVec_ComputeTrianglePlanes( xyz[0], xyz[1], xyz[2], triangle->plane, triangle->edgePlanes[0], triangle->edgePlanes[1] );
	return length * 0.5f;
}

#line 131
/*
=============
GetTriangleVert
=============
*/
static void GetTriangleVert( int vertIndex, const orientation_t *or )
{
	assertWithInt( vertIndex >= 0 && vertIndex < diskVertCount, vertIndex );
	assert( or );
	OrientationPosToWorldPos( or, diskGfxVertices[vertIndex].xyz, geoGlob.worldSpaceXyz[vertIndex] );
}

/*
=============
TriangleHasDegenerateLightmapCoords
=============
*/
static bool TriangleHasDegenerateLightmapCoords( const LitTriangle *triangle )
{
	if ( Vec2Compare( diskGfxVertices[triangle->indices[0]].lightmap, diskGfxVertices[triangle->indices[1]].lightmap ) )
		return true;
	if ( Vec2Compare( diskGfxVertices[triangle->indices[1]].lightmap, diskGfxVertices[triangle->indices[2]].lightmap ) )
		return true;
	if ( Vec2Compare( diskGfxVertices[triangle->indices[2]].lightmap, diskGfxVertices[triangle->indices[0]].lightmap ) )
		return true;
	return false;
}

/*
=============
AddSingleTriangle
=============
*/
static void AddSingleTriangle( const dtriangleSoup_t *surf, int modelIndex, const orientation_t *orientation, shaderInfo_s *material,
							   int, int triangleIndex )
{
	LitTriangle *triangle;
	const unsigned short *indices;
	int corner;

	triangle = &geoGlob.triangles[geoGlob.triangleCount];
	triangle->material = material;
	triangle->modelIndex = modelIndex;
	triangle->lightmapIndex = surf->lightmapIndex;
	if ( triangle->lightmapIndex != LIGHTMAP_NONE )
		RegisterLightmap( triangle->lightmapIndex );
	indices = &drawIndexes[surf->firstIndex];
	for ( corner = 0; corner < 3; corner++ )
	{
		triangle->indices[corner] = surf->firstVertex + indices[3 * triangleIndex + corner];
		GetTriangleVert( triangle->indices[corner], orientation );
	}
	if ( DeriveTriangleNormal( triangle ) != 0.0f )
		geoGlob.triangleCount++;
}

#line 194
/*
=============
AddTriangles
=============
*/
void AddTriangles( const dtriangleSoup_t *surf, int modelIndex, const orientation_t *orientation )
{
	shaderInfo_s *material;
	int triangleCount;
	int triangleIndex;

	assertWithInt( modelIndex >= 0 && modelIndex < ARRAY_COUNT( geoGlob.modelOrientation ), modelIndex );
	geoGlob.modelOrientation[modelIndex] = *orientation;
	material = ShaderInfoForShader( dshaders[surf->material].material );
	triangleCount = surf->indexCount / 3;
	for ( triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++ )
		AddSingleTriangle( surf, modelIndex, orientation, material, geoGlob.triangleCount, triangleIndex );
}

/*
=============
AddInvisibleOpaqueVert
=============
*/
static int AddInvisibleOpaqueVert( const float xyz[3], const float st[2] )
{
	int firstVert;
	int vertIndex;

	if ( geoGlob.vertexCount - 2000 > diskVertCount )
		firstVert = geoGlob.vertexCount - 2000;
	else
		firstVert = diskVertCount;
	for ( vertIndex = geoGlob.vertexCount - 1; vertIndex >= firstVert; vertIndex-- )
	{
		if ( Vec3Compare( xyz, geoGlob.worldSpaceXyz[vertIndex] ) && Vec2Compare( st, diskGfxVertices[vertIndex].st ) )
			return vertIndex;
	}
	if ( geoGlob.vertexCount == MAX_MAP_DRAW_VERTS )
		ErrorMsg( "MAX_MAP_DRAW_VERTS (%i) exceeded.  The BSP has %i verts for visible geometry, leaving only %i verts for invisible shadow casters.", geoGlob.vertexCount, diskVertCount, geoGlob.vertexCount - diskVertCount );
	if ( geoGlob.triangleCount == MAX_MAP_TRIANGLES )
		ErrorMsg( "MAX_MAP_TRIANGLES (%i) exceeded.  The BSP has %i triangles for visible geometry, leaving only %i triangles for invisible shadow casters.", MAX_MAP_TRIANGLES, geoGlob.triangleCount, MAX_MAP_TRIANGLES - geoGlob.triangleCount );
	vertIndex = geoGlob.vertexCount++;
	Vec3Copy( xyz, geoGlob.worldSpaceXyz[vertIndex] );
	Vec3Copy( xyz, diskGfxVertices[vertIndex].xyz );
	diskGfxVertices[vertIndex].st[0] = st[0];
	diskGfxVertices[vertIndex].st[1] = st[1];
	diskGfxVertices[vertIndex].lightmap[0] = 0.0f;
	diskGfxVertices[vertIndex].lightmap[1] = 0.0f;
	Vec3Set( diskGfxVertices[vertIndex].normal, 0.0f, 0.0f, 1.0f );
	Vec3Set( diskGfxVertices[vertIndex].tangent, 1.0f, 0.0f, 0.0f );
	Vec3Set( diskGfxVertices[vertIndex].binormal, 0.0f, 1.0f, 0.0f );
	diskGfxVertices[vertIndex].color[2] = 0xFF;
	diskGfxVertices[vertIndex].color[1] = 0xFF;
	diskGfxVertices[vertIndex].color[0] = 0xFF;
	diskGfxVertices[vertIndex].color[3] = 0xFF;
	return vertIndex;
}

#line 242
/*
=============
AddInvisibleOpaqueTriangle
=============
*/
void AddInvisibleOpaqueTriangle( const shaderInfo_s *si, const float xyz0[3], const float xyz1[3], const float xyz2[3],
								 const float st0[2], const float st1[2], const float st2[2] )
{
	LitTriangle *triangle;

	assert( si );
	if ( !(si->surfaceFlags & SURF_SKY) && ( (si->surfaceFlags & SURF_NOCASTSHADOW) || ( (si->toolFlags & MATERIAL_TOOLFLAG_MODE_MASK) != MATERIAL_TOOLFLAG_OPAQUE_SHADOW_MODE && !si->alphaMask ) ) )
		return;
	triangle = &geoGlob.triangles[geoGlob.triangleCount];
	triangle->indices[0] = AddInvisibleOpaqueVert( xyz0, st0 );
	triangle->indices[1] = AddInvisibleOpaqueVert( xyz1, st1 );
	triangle->indices[2] = AddInvisibleOpaqueVert( xyz2, st2 );
	triangle->material = si;
	triangle->modelIndex = 0;
	triangle->lightmapIndex = LIGHTMAP_NONE;
	if ( DeriveTriangleNormal( triangle ) > 0.0f )
		geoGlob.triangleCount++;
}

#line 266
/*
=============
MaterialAlphaIsOpaque
=============
*/
bool MaterialAlphaIsOpaque( const shaderInfo_s *si, const float st[2] )
{
	int s;
	int t;
	int texel;

	assertWithInt( IS_POW2( si->width ), si->width );
	assertWithInt( IS_POW2( si->height ), si->height );
	s = RoundToInt( si->width * st[0] ) & ( si->width - 1 );
	t = RoundToInt( si->height * st[1] ) & ( si->height - 1 );
	texel = s + si->width * t;
	if ( si->alphaMask[texel >> 3] & ( 1 << ( texel & 7 ) ) )
		return true;
	return false;
}

/*
=============
GetTriangleTexCoords
=============
*/
static void GetTriangleTexCoords( const LitTriangle *triangle, float bary0, float bary1, float st[2] )
{
	float bary2;

	bary2 = 1.0f - bary0 - bary1;
	Vec2Scale( diskGfxVertices[triangle->indices[0]].st, bary2, st );
	Vec2Mad( st, bary0, diskGfxVertices[triangle->indices[1]].st, st );
	Vec2Mad( st, bary1, diskGfxVertices[triangle->indices[2]].st, st );
#line 304
}

struct TraceWork
{
	int thread;
	float start[3];
	float end[3];
	float delta[3];
	TraceOutput *output;
};

/*
=============
TracePointThroughTriangle
=============
*/
static void TracePointThroughTriangle( TraceWork *work, LitTriangle *triangle )
{
	int traceCount;
	float endDist;
	float startDist;
	float fraction;
	float hit[3];
	float bary0;
	float bary1;

	traceCount = geoGlob.traceCount[work->thread];
	if ( triangle->traceCount[work->thread] == traceCount )
		return;
	triangle->traceCount[work->thread] = traceCount;
	endDist = Vec3Dot( work->end, triangle->plane ) - triangle->plane[3];
	startDist = Vec3Dot( work->start, triangle->plane ) - triangle->plane[3];
	if ( startDist * endDist > 0.0f || startDist == endDist )
		return;
	fraction = startDist / ( startDist - endDist );
	if ( fraction >= work->output->fraction )
		return;
	Vec3Mad( work->start, startDist / ( startDist - endDist ), work->delta, hit );
	bary0 = Vec3Dot( hit, triangle->edgePlanes[0] ) - triangle->edgePlanes[0][3];
	if ( bary0 < 0.0f || bary0 > 1.0f )
		return;
	bary1 = Vec3Dot( hit, triangle->edgePlanes[1] ) - triangle->edgePlanes[1][3];
	if ( bary1 < 0.0f || bary0 + bary1 > 1.0f )
		return;
	if ( triangle->material->alphaMask )
	{
		float st[2];

		GetTriangleTexCoords( triangle, bary0, bary1, st );
		if ( !MaterialAlphaIsOpaque( triangle->material, st ) )
			return;
	}
	work->output->hit = triangle;
	work->output->bary0 = bary0;
	work->output->bary1 = bary1;
	work->output->fraction = fraction;
}

/*
=============
IntersectSegmentWithTriangle
=============
*/
bool IntersectSegmentWithTriangle( const float plane[4], const float edgePlanes[2][4], const float start[3], const float end[3],
								   float *bary0, float *bary1 )
{
	float endDist;
	float startDist;
	float fraction;
	float hit[3];
	float b0;
	float b1;

	endDist = Vec3Dot( plane, end ) - plane[3];
	startDist = Vec3Dot( plane, start ) - plane[3];
	if ( startDist * endDist > 0.0f )
		return false;
	if ( startDist == endDist )
		return false;
	fraction = startDist / ( startDist - endDist );
	Vec3Lerp( start, end, fraction, hit );
	b0 = Vec3Dot( hit, edgePlanes[0] ) - edgePlanes[0][3];
	if ( b0 < 0.0f )
		return false;
	if ( b0 > 1.0f )
		return false;
	b1 = Vec3Dot( hit, edgePlanes[1] ) - edgePlanes[1][3];
	if ( b1 < 0.0f || b1 + b0 > 1.0f )
		return false;
	*bary0 = b0;
	*bary1 = b1;
	return true;
}

/*
=============
TraceTriangleIsClear
=============
*/
static bool TraceTriangleIsClear( TraceWork *work, LitTriangle *triangle )
{
	float bary0;
	float bary1;

	if ( triangle->traceCount[work->thread] == geoGlob.traceCount[work->thread] )
		return true;
	triangle->traceCount[work->thread] = geoGlob.traceCount[work->thread];
	if ( !IntersectSegmentWithTriangle( triangle->plane, triangle->edgePlanes, work->start, work->end, &bary0, &bary1 ) )
		return true;
	if ( !triangle->material->alphaMask )
		return false;
	{
		float st[2];

		GetTriangleTexCoords( triangle, bary0, bary1, st );
		if ( MaterialAlphaIsOpaque( triangle->material, st ) )
			return false;
		return true;
	}
}

/*
=============
TraceLeafTrianglesAreClear
=============
*/
static bool TraceLeafTrianglesAreClear( TraceWork *work, LitTriangle **triangles, int triangleCount )
{
	int triangleIndex;

	for ( triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++ )
	{
		if ( !TraceTriangleIsClear( work, triangles[triangleIndex] ) )
			return false;
	}
	return true;
}

/*
=============
TraceLeafTriangles
=============
*/
static void TraceLeafTriangles( TraceWork *work, LitTriangle **triangles, int count )
{
	int triangleIndex;

	for ( triangleIndex = 0; triangleIndex < count; triangleIndex++ )
		TracePointThroughTriangle( work, triangles[triangleIndex] );
}

/*
=============
TraceWalk_r
=============
*/
static void TraceWalk_r( int nodeIndex, const float start[3], const float end[3], TraceWork *work )
{
	const LightingBspNode *node;
	float startDist;
	float endDist;
	float scale;
	float mid[3];
	int side;
	const LightingBspLeaf *leaf;

	for ( ;; )
	{
		if ( nodeIndex < 0 )
		{
			if ( nodeIndex != -1 )
			{
				leaf = &geoGlob.bspLeaves[-2 - nodeIndex];
				TraceLeafTriangles( work, &geoGlob.triangleRefs[leaf->firstTriangleRef], leaf->triangleCount );
			}
			return;
		}
		node = &geoGlob.bspNodes[nodeIndex];
		startDist = Vec3Dot( start, node->plane ) - node->plane[3];
		endDist = Vec3Dot( end, node->plane ) - node->plane[3];
		if ( startDist * endDist < 0.0f )
			break;
		nodeIndex = node->children[startDist + endDist > 0.0f ? 0 : 1];
	}
	scale = 1.0f / ( startDist - endDist );
	mid[0] = ( startDist * end[0] - endDist * start[0] ) * scale;
	mid[1] = ( startDist * end[1] - endDist * start[1] ) * scale;
	mid[2] = ( startDist * end[2] - endDist * start[2] ) * scale;
	side = startDist > 0.0f ? 0 : 1;
	TraceWalk_r( node->children[side], start, mid, work );
	TraceWalk_r( node->children[1 - side], mid, end, work );
}

/*
=============
TraceWalkIsClear_r
=============
*/
static bool TraceWalkIsClear_r( int nodeIndex, const float start[3], const float end[3], TraceWork *work )
{
	const LightingBspNode *node;
	float startDist;
	float endDist;
	float scale;
	float mid[3];
	int side;
	const LightingBspLeaf *leaf;

	for ( ;; )
	{
		if ( nodeIndex < 0 )
		{
			if ( nodeIndex != -1 )
			{
				leaf = &geoGlob.bspLeaves[-2 - nodeIndex];
				return TraceLeafTrianglesAreClear( work, &geoGlob.triangleRefs[leaf->firstTriangleRef], leaf->triangleCount );
			}
			return true;
		}
		node = &geoGlob.bspNodes[nodeIndex];
		startDist = Vec3Dot( start, node->plane ) - node->plane[3];
		endDist = Vec3Dot( end, node->plane ) - node->plane[3];
		if ( startDist * endDist < 0.0f )
			break;
		nodeIndex = node->children[startDist + endDist > 0.0f ? 0 : 1];
	}
	scale = 1.0f / ( startDist - endDist );
	mid[0] = ( startDist * end[0] - endDist * start[0] ) * scale;
	mid[1] = ( startDist * end[1] - endDist * start[1] ) * scale;
	mid[2] = ( startDist * end[2] - endDist * start[2] ) * scale;
	side = startDist > 0.0f ? 0 : 1;
	if ( !TraceWalkIsClear_r( node->children[side], start, mid, work ) )
		return false;
	return TraceWalkIsClear_r( node->children[1 - side], mid, end, work );
}

/*
=============
TraceWorld
=============
*/
void TraceWorld( int thread, const float start[3], const float end[3], TraceOutput *output )
{
	TraceWork work;

	Vec3Copy( start, work.start );
	Vec3Copy( end, work.end );
	Vec3Sub( work.end, work.start, work.delta );
	memset( output, 0, sizeof( *output ) );
	output->fraction = 1.0f;
#line 558
	work.output = output;
	work.thread = thread;
	geoGlob.traceCount[thread]++;
	TraceWalk_r( 0, start, end, &work );
}

/*
=============
TraceWorldIsClear
=============
*/
bool TraceWorldIsClear( int thread, const float start[3], const float end[3] )
{
	TraceWork work;

	Vec3Copy( start, work.start );
	Vec3Copy( end, work.end );
	Vec3Sub( work.end, work.start, work.delta );
	work.output = NULL;
	work.thread = thread;
	geoGlob.traceCount[thread]++;
	return TraceWalkIsClear_r( 0, start, end, &work );
}

/*
=============
InitGeometry
=============
*/
void InitGeometry( void )
{
	geoGlob.triangleCount = 0;
	geoGlob.vertexCount = diskVertCount;
}

/*
=============
ClassifyTriangle
=============
*/
static int ClassifyTriangle( const float plane[4], const LitTriangle *triangle )
{
	bool front;
	bool back;
	int corner;
	float dist;

	front = false;
	back = false;
	for ( corner = 0; corner < 3; corner++ )
	{
		dist = Vec3Dot( plane, geoGlob.worldSpaceXyz[triangle->indices[corner]] ) - plane[3];
		if ( dist > 0.001f )
			front = true;
		else if ( dist < -0.001f )
			back = true;
	}
	if ( front && back )
		return SIDE_CROSS;
	if ( front )
		return SIDE_FRONT;
	if ( back )
		return SIDE_BACK;
	return SIDE_ON;
}

/*
=============
GetPartitionCost
=============
*/
static int GetPartitionCost( const int sides[4], int count )
{
	const int splitCount = sides[SIDE_ON] + sides[SIDE_CROSS];
	if ( sides[SIDE_FRONT] == count - splitCount || sides[SIDE_BACK] == count - splitCount )
		return INT_MAX;
	return abs( sides[SIDE_FRONT] - sides[SIDE_BACK] ) + 2 * splitCount;
}

/*
=============
GetTriangleSplitCost
=============
*/
static int GetTriangleSplitCost( const LitTriangle **triangles, int count, const float plane[4] )
{
	int sides[4];
	int triangleIndex;

	memset( sides, 0, sizeof( sides ) );
	triangleIndex = 0;
	while ( triangleIndex < count )
	{
		sides[ClassifyTriangle( plane, triangles[triangleIndex] )]++;
		triangleIndex++;
	}
	return GetPartitionCost( sides, count );
}

/*
=============
CompareAxialLimits
=============
*/
static int CompareAxialLimits( const void *a, const void *b )
{
	float delta;

	delta = *(const float *)a - *(const float *)b;
	if ( delta < 0.0f )
		return -1;
	return delta > 0.0f;
}

/*
=============
GetTriBoundsOnAxis
=============
*/
static void GetTriBoundsOnAxis( const LitTriangle *triangle, int axis, float bounds[2] )
{
	int corner;
	float value;

	bounds[0] = geoGlob.worldSpaceXyz[triangle->indices[0]][axis];
	bounds[1] = bounds[0];
	for ( corner = 1; corner < 3; corner++ )
	{
		value = geoGlob.worldSpaceXyz[triangle->indices[corner]][axis];
		if ( bounds[0] > value )
			bounds[0] = value;
		else if ( bounds[1] < value )
			bounds[1] = value;
	}
}

#line 701
/*
=============
ChooseAxialSplitPlane
=============
*/
static int ChooseAxialSplitPlane( const LitTriangle **triangles, int triCount, float plane[4] )
{
	int bestCost;
	int bestAxis;
	float bestDistance;
	int axis;
	int sideCount[4];
	int countMinMax;
	int countCoplanar;
	int triangleIndex;
	float limits[2];
	float distance;
	float previous;
	float next;
	int nextMin;
	int nextMax;
	int nextPlane;
	int entering;
	int oldOn;
	int balance;
	int cost;

	bestCost = INT_MAX;
	bestAxis = -1;
	bestDistance = 0.0f;
	for ( axis = 0; axis < 3; axis++ )
	{
		countCoplanar = 0;
		countMinMax = 0;
		for ( triangleIndex = 0; triangleIndex < triCount; triangleIndex++ )
		{
			GetTriBoundsOnAxis( triangles[triangleIndex], axis, limits );
			if ( limits[0] == limits[1] )
			{
				geoGlob.trianglePlanes[countCoplanar++] = limits[0];
			}
			else
			{
				geoGlob.triangleMins[countMinMax] = limits[0];
				geoGlob.triangleMaxs[countMinMax++] = limits[1];
			}
		}
		assert( countMinMax <= triCount );
		assert( countCoplanar <= triCount );
		assert( countMinMax + countCoplanar == triCount );
		qsort( geoGlob.triangleMins, countMinMax, sizeof( float ), CompareAxialLimits );
		qsort( geoGlob.triangleMaxs, countMinMax, sizeof( float ), CompareAxialLimits );
		qsort( geoGlob.trianglePlanes, countCoplanar, sizeof( float ), CompareAxialLimits );

#line 765
		sideCount[SIDE_FRONT] = 0;
		sideCount[SIDE_BACK] = triCount;
		sideCount[SIDE_ON] = 0;
		sideCount[SIDE_CROSS] = 0;

		nextMin = 0;
		nextMax = 0;
		nextPlane = 0;
		entering = 0;
		oldOn = 0;

		distance = -131073.0f;
		if ( geoGlob.triangleMins[0] < geoGlob.trianglePlanes[0] )
			next = geoGlob.triangleMins[0];
		else
			next = geoGlob.trianglePlanes[0];

		while ( next < FLT_MAX )
		{
			previous = distance;
			sideCount[SIDE_CROSS] += entering;
			sideCount[SIDE_BACK] -= entering;

			distance = next;
			next = FLT_MAX;
			entering = 0;

			while ( nextMin < countMinMax && geoGlob.triangleMins[nextMin] == distance )
			{
				entering++;
				nextMin++;
			}
			if ( nextMin < countMinMax && geoGlob.triangleMins[nextMin] < next )
				next = geoGlob.triangleMins[nextMin];

			while ( nextMax < countMinMax && geoGlob.triangleMaxs[nextMax] == distance )
			{
				sideCount[SIDE_FRONT]++;
				sideCount[SIDE_CROSS]--;
				nextMax++;
			}
			if ( nextMax < countMinMax && geoGlob.triangleMaxs[nextMax] < next )
				next = geoGlob.triangleMaxs[nextMax];

			sideCount[SIDE_FRONT] += oldOn;
			sideCount[SIDE_ON] -= oldOn;
			oldOn = 0;
			while ( nextPlane < countCoplanar && geoGlob.trianglePlanes[nextPlane] == distance )
			{
				oldOn++;
				nextPlane++;
			}
			sideCount[SIDE_ON] += oldOn;
			sideCount[SIDE_BACK] -= oldOn;
			if ( nextPlane < countCoplanar && geoGlob.trianglePlanes[nextPlane] < next )
				next = geoGlob.trianglePlanes[nextPlane];

			assert( sideCount[SIDE_FRONT] + sideCount[SIDE_BACK] + sideCount[SIDE_CROSS] + sideCount[SIDE_ON] == triCount );
			assert( sideCount[SIDE_FRONT] >= 0 );
			assert( sideCount[SIDE_BACK] >= 0 );
			assert( sideCount[SIDE_CROSS] >= 0 );
			assert( sideCount[SIDE_ON] >= 0 );
			if ( next - distance < 0.002f )
				continue;
			if ( distance - previous < 0.002f )
				continue;
			balance = abs( sideCount[SIDE_FRONT] - sideCount[SIDE_BACK] );
			if ( balance > triCount / 2 )
				continue;
			cost = GetPartitionCost( sideCount, triCount );
			if ( cost < bestCost )
			{
				bestCost = cost;
				bestAxis = axis;
				bestDistance = distance;
			}
		}
	}
	if ( bestAxis >= 0 )
	{
		Vec3Clear( plane );
		plane[bestAxis] = 1.0f;
		plane[3] = bestDistance;
	}
	return bestCost;
}

/*
=============
ChooseBspSplitPlane
=============
*/
static bool ChooseBspSplitPlane( const LitTriangle **triangles, int count, float plane[4] )
{
	int bestCost;
	int triangleIndex;
	int cost;

	if ( count <= MAX_TRIANGLES_WITHOUT_BSP_SPLIT )
		return false;
	bestCost = ChooseAxialSplitPlane( triangles, count, plane );
	if ( count <= MAX_TRIANGLES_FOR_NONAXIAL_SPLIT_SEARCH )
	{
		for ( triangleIndex = 0; triangleIndex < count; triangleIndex++ )
		{
			cost = GetTriangleSplitCost( triangles, count, triangles[triangleIndex]->plane );
			if ( bestCost > cost )
			{
				bestCost = cost;
				Vec4Copy( triangles[triangleIndex]->plane, plane );
			}
		}
	}
	return bestCost < INT_MAX;
}

#line 876
/*
=============
MakeBspLeaf
=============
*/
static int MakeBspLeaf( const LitTriangle **triRefs, int triCount )
{
	int leafIndex;
	LightingBspLeaf *leaf;

	assert( triRefs );
	assert( triCount );
	if ( geoGlob.triRefCount + triCount > geoGlob.triRefCapacity )
		ErrorMsg( "Ran out of triangle refs" );

	assertWithInt( geoGlob.bspLeafCount < MAX_LIGHTING_BSP_LEAFS, geoGlob.bspLeafCount );
	leafIndex = geoGlob.bspLeafCount++;
	leaf = &geoGlob.bspLeaves[leafIndex];
	leaf->triangleCount = triCount;
	leaf->firstTriangleRef = geoGlob.triRefCount;
	geoGlob.triRefCount += triCount;
	memcpy( &geoGlob.triangleRefs[leaf->firstTriangleRef], triRefs, sizeof( *triRefs ) * triCount );
	return -2 - leafIndex;
}

#line 900
/*
=============
SortTriListOnPlaneSide
=============
*/
static int SortTriListOnPlaneSide( const float plane[4], int side, const LitTriangle **triangles, int count )
{
	int triangleIndex;
	int otherSide;
	const LitTriangle *triangle;
	const LitTriangle *last;

	assert( side == SIDE_FRONT || side == SIDE_BACK );
	triangleIndex = 0;
	otherSide = 1 - side;
	while ( triangleIndex < count )
	{
		triangle = triangles[triangleIndex];
		if ( ClassifyTriangle( plane, triangle ) != otherSide )
		{
			triangleIndex++;
		}
		else
		{
			last = triangles[--count];
			triangles[count] = triangle;
			triangles[triangleIndex] = last;
		}
	}
	return count;
}

/*
=============
ExtendBsp_r
=============
*/
static int ExtendBsp_r( int nodeIndex, const LitTriangle **triangles, int count )
{
	LightingBspNode *node;
	int side;
	int sideCount;

	if ( !count )
		return -1;
	if ( nodeIndex < 0 )
	{
		nodeIndex = geoGlob.bspNodeCount;
		node = &geoGlob.bspNodes[nodeIndex];
		if ( geoGlob.bspNodeCount == MAX_LIGHTING_BSP_NODES || !ChooseBspSplitPlane( triangles, count, node->plane ) )
			return MakeBspLeaf( triangles, count );
		node->children[0] = -1;
		node->children[1] = -1;
		geoGlob.bspNodeCount++;
	}
	else
	{
		node = &geoGlob.bspNodes[nodeIndex];
	}
	for ( side = 0; side < 2; side++ )
	{
		sideCount = SortTriListOnPlaneSide( node->plane, side, triangles, count );
		node->children[side] = ExtendBsp_r( node->children[side], triangles, sideCount );
	}
	return nodeIndex;
}

/*
=============
CompleteBsp
=============
*/
static void CompleteBsp( void )
{
	const LitTriangle **triangles;
	int count;
	int triangleIndex;
	const LitTriangle *triangle;
	const shaderInfo_s *si;

	triangles = new const LitTriangle *[geoGlob.triangleCount];
	if ( !triangles )
		ErrorMsg( "Couldn't allocate %i bytes for triangle refs\n", sizeof( *triangles ) * geoGlob.triangleCount );
	count = 0;
	for ( triangleIndex = 0; triangleIndex < geoGlob.triangleCount; triangleIndex++ )
	{
		triangle = &geoGlob.triangles[triangleIndex];
		if ( triangle->modelIndex )
			continue;
		si = triangle->material;
		if ( (si->surfaceFlags & SURF_SKY) || ( !(si->surfaceFlags & SURF_NOCASTSHADOW) && ( (si->toolFlags & MATERIAL_TOOLFLAG_MODE_MASK) == MATERIAL_TOOLFLAG_OPAQUE_SHADOW_MODE || si->alphaMask ) ) )
			triangles[count++] = triangle;
	}
	geoGlob.triangleMins = new float[count];
	geoGlob.triangleMaxs = new float[count];
	geoGlob.trianglePlanes = new float[count];
	if ( !geoGlob.triangleMins || !geoGlob.triangleMaxs || !geoGlob.trianglePlanes )
		ErrorMsg( "Couldn't allocate %i bytes for triangle bounds\n", 3 * sizeof( float ) * count );
	ExtendBsp_r( 0, triangles, count );
	delete[] geoGlob.trianglePlanes;
	delete[] geoGlob.triangleMaxs;
	delete[] geoGlob.triangleMins;
	delete[] triangles;
}

#line 1003
/*
=============
CopyBspNode
=============
*/
static void CopyBspNode( const dnode_t *dnode, LightingBspNode *bspNode )
{
	assert( dnode );
	assert( bspNode );
	Vec3Copy( dplanes[dnode->planeNum].normal, bspNode->plane );
	bspNode->plane[3] = dplanes[dnode->planeNum].dist;
	bspNode->children[0] = dnode->children[0];
	bspNode->children[1] = dnode->children[1];
}

#line 1015
/*
=============
InitialBsp
=============
*/
static void InitialBsp( void )
{
	int nodeIndex;

	assert( geoGlob.bspNodes );
	geoGlob.bspNodeCount = numnodes;
	for ( nodeIndex = 0; nodeIndex < geoGlob.bspNodeCount; nodeIndex++ )
		CopyBspNode( &dnodes[nodeIndex], &geoGlob.bspNodes[nodeIndex] );
}

#line 1029
/*
=============
ForEachAreaInTriangle
=============
*/
static void ForEachAreaInTriangle( LitTriangle *triangle, int subdivisionCount, AreaCallback callback, void *userData )
{
	float xyz[4][MAX_VERTS_PER_POLY + 4][3];
	float points[4][MAX_VERTS_PER_POLY + 4][2];
	float mins[2];
	float maxs[2];
	int corner;
	int sBase;
	int tBase;
	int sCount;
	int tCount;
	float step;

	ClearBounds2D( mins, maxs );
	for ( corner = 0; corner < 3; corner++ )
	{
		Vec2Scale( diskGfxVertices[triangle->indices[corner]].lightmap, 512.0f, points[0][corner] );
		AddPointToBounds2D( points[0][corner], mins, maxs );
		Vec3Copy( geoGlob.worldSpaceXyz[triangle->indices[corner]], xyz[0][corner] );
	}
	assertMsg( mins[0] >= 0 && maxs[0] <= LMAP_WIDTH_MIN && mins[0] <= maxs[0], va( "%g %g", mins[0], maxs[0] ) );
	assertMsg( mins[1] >= 0 && maxs[1] <= LMAP_HEIGHT_MIN && mins[1] <= maxs[1], va( "%g %g", mins[1], maxs[1] ) );
	subdivisionCount *= 2;

	sBase = FloorToInt( mins[0] * subdivisionCount );
	tBase = FloorToInt( mins[1] * subdivisionCount );
	sCount = CeilToInt( maxs[0] * subdivisionCount ) - sBase + 1;
	tCount = CeilToInt( maxs[1] * subdivisionCount ) - tBase + 1;

	assertWithInt( sBase >= 0 && sBase < LMAP_WIDTH_MAX * subdivisionCount, sBase );
	assertWithInt( tBase >= 0 && tBase < LMAP_HEIGHT_MAX * subdivisionCount, tBase );
	assertMsg( sBase + sCount >= 0 && sBase + sCount <= LMAP_WIDTH_MAX * subdivisionCount, va( "%i %i", sBase, sCount ) );
	assertMsg( tBase + sCount >= 0 && tBase + sCount <= LMAP_HEIGHT_MAX * subdivisionCount, va( "%i %i", tBase, tCount ) );

	step = 1.0f / subdivisionCount;
	ForEach2dArea( points, 3, sCount, tCount, sBase * step, tBase * step, step, step, callback, userData );
}

/*
=============
AddAreaToLightingSample
=============
*/
static void AddAreaToLightingSample( float area, const float centroid[2], const float coords[][2], int count, void *user )
{
	const LitTriangle *triangle;
	LightingSubSample subSample;

	triangle = (const LitTriangle *)user;
	GetLightingSubSample( triangle->lightmapIndex, 2.0f * centroid[0], 2.0f * centroid[1], &subSample );
	AcquireThreadLock( subSample.sample );
	subSample.sample->areaX2 += area;
	subSample.sample->subarea[subSample.y][subSample.x] += area;
	ReleaseThreadLock( subSample.sample );
}

/*
=============
MakeBasisOrthonormal
=============
*/
static void MakeBasisOrthonormal( float basis[3][3] )
{
	Vec3Normalize( basis[0] );
	Vec3Mad( basis[1], -Vec3Dot( basis[1], basis[0] ), basis[0], basis[1] );
	float *secondaryAxis = basis[1];
	Vec3Normalize( secondaryAxis );
	Vec3Mad( basis[2], -Vec3Dot( basis[2], basis[0] ), basis[0], basis[2] );
	Vec3Mad( basis[2], -Vec3Dot( basis[2], secondaryAxis ), secondaryAxis, basis[2] );
	Vec3Normalize( basis[2] );
}

/*
=============
GetVectorFromCoords
=============
*/
static void GetVectorFromCoords( const VectorFromCoordinates *mapping, const float coords[2], float output[3] )
{
	Vec3Mad( mapping->origin, coords[0], mapping->x, output );
	Vec3Mad( output, coords[1], mapping->y, output );
}

/*
=============
GetAreaScale
=============
*/
static float GetAreaScale( float areaX2, float totalAreaX2 )
{
	if ( totalAreaX2 > areaX2 )
		return areaX2 / totalAreaX2;
	if ( totalAreaX2 == 0.0f )
		return 0.0f;
	return 1.0f;
}

#line 1119
/*
=============
FindLightingTransfersFromSample
=============
*/
static void FindLightingTransfersFromSample( float areaX2, const float centroid[2], const float coords[][2], int count, void *userData )
{
	TransferThreadData *data;
	LightingSubSample subSample;
	float subAreaScale;
	float areaScale;
	float point[3];
	float basis[3][3];

#line 1133
	assertWithFloat( areaX2 > 0, areaX2 );
	assert( userData );
	data = (TransferThreadData *)userData;
	assert( !IS_NAN(centroid[0]) );
	assert( !IS_NAN(centroid[1]) );

	GetLightingSubSample( data->lightmapIndex, centroid[0] * 2, centroid[1] * 2, &subSample );
	LightingSample *sample = subSample.sample;
#line 1140
	subAreaScale = GetAreaScale( areaX2, sample->subarea[subSample.y][subSample.x] );
	if ( subAreaScale == 0.0f )
		return;

	areaScale = GetAreaScale( areaX2, sample->areaX2 );
	sanityCheckMsg( areaScale >= 0 && areaScale <= subAreaScale,
					va( "%g %g", areaScale, subAreaScale ) );

	GetVectorFromCoords( &data->point, centroid, point );
	GetVectorFromCoords( &data->tangent, centroid, basis[0] );
	GetVectorFromCoords( &data->binormal, centroid, basis[1] );
	GetVectorFromCoords( &data->normal, centroid, basis[2] );

	assertVec3NotNaN( basis[0] );
	assertVec3NotNaN( basis[1] );
	assertVec3NotNaN( basis[2] );

	MakeBasisOrthonormal( basis );

	assertVec3NotNaN( basis[0] );
	assertVec3NotNaN( basis[1] );
	assertVec3NotNaN( basis[2] );

	FindLightingTransfers( data->threadIndex, point, basis, areaScale, subAreaScale, &subSample );
}

/*
=============
AddLightingAreaForTri
=============
*/
static void AddLightingAreaForTri( int triangleIndex, int thread )
{
	LitTriangle *triangle;

	triangle = &geoGlob.triangles[triangleIndex];
	if ( triangle->lightmapIndex != LIGHTMAP_NONE )
		ForEachAreaInTriangle( triangle, 1, AddAreaToLightingSample, triangle );
}

/*
=============
GetTextureToWorldMappings
=============
*/
static bool GetTextureToWorldMappings( const LitTriangle *triangle, TransferThreadData *data )
{
	float planeNormal[3];
	float lightmap[3][3];
	float tangent[3][3];
	float binormal[3][3];
	float normal[3][3];
	const float *world[3];
	int corner;
	LinearMappingSolver solver;
	int axis;
	float coefficients[4];

	planeNormal[0] = 0.0f;
	planeNormal[1] = 0.0f;
	planeNormal[2] = 1.0f;
	for ( corner = 0; corner < 3; corner++ )
	{
		lightmap[corner][0] = diskGfxVertices[triangle->indices[corner]].lightmap[0] * LMAP_WIDTH_MIN;
		lightmap[corner][1] = diskGfxVertices[triangle->indices[corner]].lightmap[1] * LMAP_HEIGHT_MIN;
		lightmap[corner][2] = 0.0f;
		world[corner] = geoGlob.worldSpaceXyz[triangle->indices[corner]];
		OrientationDirToWorldDir( &geoGlob.modelOrientation[triangle->modelIndex], diskGfxVertices[triangle->indices[corner]].tangent, tangent[corner] );
		OrientationDirToWorldDir( &geoGlob.modelOrientation[triangle->modelIndex], diskGfxVertices[triangle->indices[corner]].binormal, binormal[corner] );
		OrientationDirToWorldDir( &geoGlob.modelOrientation[triangle->modelIndex], diskGfxVertices[triangle->indices[corner]].normal, normal[corner] );
	}
	if ( !SetupLinearMapping( planeNormal, lightmap[0], lightmap[1], lightmap[2], &solver ) )
		return false;
	for ( axis = 0; axis < 3; axis++ )
	{
		SolveLinearMapping( &solver, world[0][axis], world[1][axis], world[2][axis], coefficients );
		data->point.origin[axis] = coefficients[3];
		data->point.x[axis] = coefficients[0];
		data->point.y[axis] = coefficients[1];
		SolveLinearMapping( &solver, tangent[0][axis], tangent[1][axis], tangent[2][axis], coefficients );
		data->tangent.origin[axis] = coefficients[3];
		data->tangent.x[axis] = coefficients[0];
		data->tangent.y[axis] = coefficients[1];
		SolveLinearMapping( &solver, binormal[0][axis], binormal[1][axis], binormal[2][axis], coefficients );
		data->binormal.origin[axis] = coefficients[3];
		data->binormal.x[axis] = coefficients[0];
		data->binormal.y[axis] = coefficients[1];
		SolveLinearMapping( &solver, normal[0][axis], normal[1][axis], normal[2][axis], coefficients );
		data->normal.origin[axis] = coefficients[3];
		data->normal.x[axis] = coefficients[0];
		data->normal.y[axis] = coefficients[1];
	}
	return true;
}

/*
=============
ForEachLightTransfer
=============
*/
static void ForEachLightTransfer( int triangleIndex, int threadIndex, int subdivision, AreaCallback callback )
{
	LitTriangle *triangle;
	TransferThreadData data;

	triangle = &geoGlob.triangles[triangleIndex];
	if ( triangle->lightmapIndex == LIGHTMAP_NONE )
		return;
	if ( TriangleHasDegenerateLightmapCoords( triangle ) )
		return;
	if ( !GetTextureToWorldMappings( triangle, &data ) )
		return;
	data.threadIndex = threadIndex;
	data.lightmapIndex = triangle->lightmapIndex;
	ForEachAreaInTriangle( triangle, subdivision, callback, &data );
}

/*
=============
GetTransfersForTri
=============
*/
static void GetTransfersForTri( int triangleIndex, int threadIndex )
{
	ForEachLightTransfer( triangleIndex, threadIndex, options.superSample, FindLightingTransfersFromSample );
}

/*
=============
SetLightingSampleAreas
=============
*/
void SetLightingSampleAreas( int threads )
{
	ForEachQuantum( geoGlob.triangleCount, AddLightingAreaForTri, threads );
}

/*
=============
BuildLightTransfers
=============
*/
void BuildLightTransfers( int threads )
{
	ForEachQuantum( geoGlob.triangleCount, GetTransfersForTri, threads );
}

/*
=============
ForEachLightmapPixel
=============
*/
static void ForEachLightmapPixel( int triangleIndex, int thread )
{
	LitTriangle *triangle;

	triangle = &geoGlob.triangles[triangleIndex];
	if ( triangle->lightmapIndex != LIGHTMAP_NONE )
		ForEachAreaInTriangle( triangle, geoGlob.sampleSubdivision, geoGlob.sampleCallback, &triangle->lightmapIndex );
}

/*
=============
ForEachLightmapPixelInPoly
=============
*/
void ForEachLightmapPixelInPoly( AreaCallback callback, int subdivision, int threads )
{
	geoGlob.sampleCallback = callback;
	geoGlob.sampleSubdivision = subdivision;
	ForEachQuantum( geoGlob.triangleCount, ForEachLightmapPixel, threads );
}

#line 1295
/*
=============
BuildCollision
=============
*/
void BuildCollision( void )
{
	unsigned int startTime;

	PrintMsg( "building collision data...\n" );
	startTime = timeGetTime();
	geoGlob.triRefCapacity = 32 * geoGlob.triangleCount;
	geoGlob.triangleRefs = new LitTriangle *[geoGlob.triRefCapacity];
	if ( !geoGlob.triangleRefs )
		ErrorMsg( "Couldn't allocate %i bytes for triangle refs\n", sizeof( LitTriangle * ) * geoGlob.triRefCapacity );
	sanityCheckWithInt( MAX_LIGHTING_BSP_NODES >= numnodes, numnodes );
	geoGlob.bspNodes = (LightingBspNode *)malloc( sizeof( LightingBspNode ) * MAX_LIGHTING_BSP_NODES );
	if ( !geoGlob.bspNodes )
		ErrorMsg( "Couldn't allocate %i bytes for internal bsp nodes\n", sizeof( LightingBspNode ) * MAX_LIGHTING_BSP_NODES );
	geoGlob.bspLeaves = (LightingBspLeaf *)malloc( sizeof( LightingBspLeaf ) * MAX_LIGHTING_BSP_LEAFS );
	if ( !geoGlob.bspLeaves )
		ErrorMsg( "Couldn't allocate %i bytes for internal bsp leafs\n", sizeof( LightingBspLeaf ) * MAX_LIGHTING_BSP_LEAFS );
	InitialBsp();
	CompleteBsp();
	PrintMsg( "building collision took %.1f seconds\n", (int)( timeGetTime() - startTime ) * 0.001f );
	geoGlob.bspNodes = (LightingBspNode *)realloc( geoGlob.bspNodes, sizeof( LightingBspNode ) * geoGlob.bspNodeCount );
	geoGlob.bspLeaves = (LightingBspLeaf *)realloc( geoGlob.bspLeaves, sizeof( LightingBspLeaf ) * geoGlob.bspLeafCount );
	{
		const float mins[3] = { (float)dnodes[0].mins[0], (float)dnodes[0].mins[1], (float)dnodes[0].mins[2] };
		const float maxs[3] = { (float)dnodes[0].maxs[0], (float)dnodes[0].maxs[1], (float)dnodes[0].maxs[2] };

		BuildModelCollision( mins, maxs );
	}
}
