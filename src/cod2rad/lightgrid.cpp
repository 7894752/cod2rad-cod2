/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - light grid sample points.
===========================================================================
*/
#include "cmdline.h"
#include "../src/universal/com_math.h"
#include "../common/q_shared.h"
#include "../src/universal/assertive.h"
#include "../common/q_round.h"
extern "C" {
#include "../common/bspfile.h"
}
extern "C" {
#include "../cod2map/shaders.h"
}
#include "../src/universal/surfaceflags.h"
#include "geometry.h"
#include "lighting.h"
#include "pointlights.h"
#include "threads.h"

struct GridSamplePoint
{
	unsigned short pos[3];
};

struct VisCacheLogEntry
{
	int gridPos[3];
	int visData[3];
};

struct StaticModelGridPoint
{
	float xyz[3];
	StaticModelGridPoint *next;
};

struct LightGridGlob
{
	int pointCount;
	GridSamplePoint *points;
	int staticModelPointCount;
	StaticModelGridPoint *staticModelPoints;
	float skyColor[3];
	float sampleScale;
	float (*traceDirections)[3];
};

static const float gridBasis[8][3] =
{
	{ 0.0f, 0.0f, -1.0f },
	{ 0.94280905f, 0.0f, 0.33333334f },
	{ -0.47140452f, 0.81649655f, 0.33333334f },
	{ 0.47140452f, 0.81649655f, 0.33333334f },
	{ -0.47140452f, -0.81649655f, -0.33333334f },
	{ 0.47140452f, -0.81649655f, -0.33333334f },
	{ -0.94280905f, 0.0f, -0.33333334f },
	{ 0.0f, 0.0f, 1.0f },
};

LightGridGlob lightGridGlob;


/*
=============
AddStaticModelLightGridSample
=============
*/
void AddStaticModelLightGridSample( const float origin[3] )
{
	StaticModelGridPoint *point;

	point = new StaticModelGridPoint;
	if ( !point )
		ErrorMsg( "Out of memory on %i bytes for a static model origin\n", sizeof( StaticModelGridPoint ) );
	Vec3Copy( origin, point->xyz );
	point->next = lightGridGlob.staticModelPoints;
	lightGridGlob.staticModelPointCount++;
	lightGridGlob.staticModelPoints = point;
}

#line 87
/*
=============
LoadGridFile
=============
*/
static void LoadGridFile( void )
{
	char filename[1024];
	FILE *file;
	int fileSize;

	assertWithInt( lightGridGlob.pointCount == 0, lightGridGlob.pointCount );
	assert( lightGridGlob.points == NULL );
	Com_StripExtension( options.mapFilename, filename );
	strcat( filename, ".grid" );
	file = fopen( filename, "rb" );
	if ( !file )
	{
		PrintMsg( "Light grid sample point file '%s' not found, trying legacy .vclog.\n", filename );
		return;
	}
	fseek( file, 0, SEEK_END );
	fileSize = ftell( file );
	fseek( file, 0, SEEK_SET );
	if ( !fileSize || fileSize % sizeof( GridSamplePoint ) )
	{
		PrintMsg( "Ignoring grid logfile '%s': size %i is not a multiple of %i.\n", filename, fileSize, sizeof( GridSamplePoint ) );
		fclose( file );
		return;
	}
	lightGridGlob.pointCount = fileSize / sizeof( GridSamplePoint );
	PrintMsg( "Using %i grid points from grid logfile '%s'.\n", lightGridGlob.pointCount, filename );
	lightGridGlob.points = new GridSamplePoint[lightGridGlob.pointCount + 8 * lightGridGlob.staticModelPointCount];
	if ( !lightGridGlob.points )
	{
		fclose( file );
		ErrorMsg( "couldn't allocate %.2f MB for the light grid", fileSize / ( 1024.0f * 1024.0f ) );
	}
	if ( fread( lightGridGlob.points, sizeof( GridSamplePoint ), lightGridGlob.pointCount, file ) != (size_t)lightGridGlob.pointCount )
	{
		fclose( file );
		ErrorMsg( "Error while reading %s", filename );
	}
	fclose( file );
}

#line 130
/*
=============
LoadVisCacheLog
=============
*/
static void LoadVisCacheLog( void )
{
	char filename[1024];
	FILE *file;
	int fileSize;
	int pointCount;
	int pointIndex;
	VisCacheLogEntry visCacheEntry;

	assertWithInt( lightGridGlob.pointCount == 0, lightGridGlob.pointCount );
	assert( lightGridGlob.points == NULL );
	Com_StripExtension( options.mapFilename, filename );
	strcat( filename, ".vclog" );
	file = fopen( filename, "rb" );
	if ( !file )
	{
		PrintMsg( "Vis cache logfile '%s' not found; using static model origins only.\n", filename );
		return;
	}
	fseek( file, 0, SEEK_END );
	fileSize = ftell( file );
	fseek( file, 0, SEEK_SET );
	if ( !fileSize || fileSize % sizeof( visCacheEntry ) )
	{
		PrintMsg( "Ignoring vis cache logfile '%s': size %i is not a multiple of %i.\n", filename, fileSize, sizeof( visCacheEntry ) );
		fclose( file );
		return;
	}
	pointCount = fileSize / sizeof( visCacheEntry );
	lightGridGlob.points = new GridSamplePoint[pointCount + 8 * lightGridGlob.staticModelPointCount];
	if ( !lightGridGlob.points )
	{
		fclose( file );
		ErrorMsg( "couldn't allocate %.2f MB for the light grid", fileSize / ( 1024.0f * 1024.0f ) );
	}
	PrintMsg( "Using %i grid points from vis cache logfile '%s'.\n", pointCount, filename );
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		if ( fread( &visCacheEntry, sizeof( visCacheEntry ), 1, file ) != 1 )
		{
			fclose( file );
			ErrorMsg( "Error while reading %s", filename );
		}
		lightGridGlob.points[pointIndex].pos[0] = visCacheEntry.gridPos[0];
		lightGridGlob.points[pointIndex].pos[1] = visCacheEntry.gridPos[1];
		lightGridGlob.points[pointIndex].pos[2] = visCacheEntry.gridPos[2];
	}
	fclose( file );
	lightGridGlob.pointCount = pointCount;
}

/*
=============
CompareGridSamplePoints
=============
*/
static int CompareGridSamplePoints( const void *a, const void *b )
{
	int delta;
	const GridSamplePoint *pointA = (const GridSamplePoint *)a;
	const GridSamplePoint *pointB = (const GridSamplePoint *)b;

	delta = pointA->pos[0] - pointB->pos[0];
	if ( !delta )
	{
		delta = pointA->pos[1] - pointB->pos[1];
		if ( !delta )
			delta = pointA->pos[2] - pointB->pos[2];
	}
	return delta;
}

/*
=============
AddStaticModelGridPoints
=============
*/
static void AddStaticModelGridPoints( void )
{
	StaticModelGridPoint *point;
	int x;
	int y;
	int z;
	int corner;

	for ( point = lightGridGlob.staticModelPoints; lightGridGlob.staticModelPoints; point = lightGridGlob.staticModelPoints )
	{
		lightGridGlob.staticModelPoints = point->next;
		x = FloorToInt( ( point->xyz[0] - MIN_WORLD_COORD ) * ( 1.0f / 32 ) );
		y = FloorToInt( ( point->xyz[1] - MIN_WORLD_COORD ) * ( 1.0f / 32 ) );
		z = FloorToInt( ( point->xyz[2] - MIN_WORLD_COORD ) * ( 1.0f / 64 ) );
		for ( corner = 0; corner < 8; corner++ )
		{
			lightGridGlob.points[lightGridGlob.pointCount].pos[0] = x + ( corner & 1 );
			lightGridGlob.points[lightGridGlob.pointCount].pos[1] = y + ( ( corner >> 1 ) & 1 );
			lightGridGlob.points[lightGridGlob.pointCount].pos[2] = z + ( corner >> 2 );
			lightGridGlob.pointCount++;
		}
		delete point;
	}
}

/*
=============
GridSamplePointToWorld
=============
*/
static void GridSamplePointToWorld( const GridSamplePoint *point, float origin[3] )
{
	origin[0] = (float)( ( point->pos[0] - 4096 ) * 32 );
	origin[1] = (float)( ( point->pos[1] - 4096 ) * 32 );
	origin[2] = (float)( ( point->pos[2] - 2048 ) * 64 );
}

/*
=============
IsPointBelowMap
=============
*/
static bool IsPointBelowMap( const float point[3] )
{
	float end[3];
	TraceOutput trace;
	const shaderInfo_s *si;

	end[0] = point[0];
	end[1] = point[1];
	end[2] = point[2] - 262144.0f;
	TraceWorld( 0, point, end, &trace );
	if ( !trace.hit )
		return true;
	si = trace.hit->material;
	if ( si->surfaceFlags & SURF_SKY )
		return true;
	if ( si->contents == CONTENTS_SOLID && ( si->surfaceFlags & SURF_NODRAW ) )
		return true;
	return false;
}

/*
=============
IsBadGridPoint
=============
*/
static bool IsBadGridPoint( const GridSamplePoint *point )
{
	float origin[3];
	float above[3];

	GridSamplePointToWorld( point, origin );
	above[0] = origin[0];
	above[1] = origin[1];
	above[2] = origin[2] + 64.0f;
	if ( TraceWorldIsClear( 0, above, origin ) )
		return false;
	if ( IsPointBelowMap( origin ) )
		return true;
	return false;
}

#line 290
/*
=============
RemoveBadOrDuplicateGridPoints
=============
*/

#line 295
static void RemoveBadOrDuplicateGridPoints( void )
{
	int pointIndex;
	int pointCount;
	int nextIndex;
	int lastIndex;

#line 299
	assertWithInt( lightGridGlob.pointCount > 0, lightGridGlob.pointCount );
	pointCount = lightGridGlob.pointCount;
	qsort( lightGridGlob.points, pointCount, sizeof( GridSamplePoint ), CompareGridSamplePoints );
	while ( IsBadGridPoint( &lightGridGlob.points[lightGridGlob.pointCount - 1] ) )
	{
		if ( !--lightGridGlob.pointCount )
			return;
	}
	pointCount = lightGridGlob.pointCount;
	for ( pointIndex = pointCount - 1; pointIndex; pointIndex-- )
	{
		nextIndex = pointIndex + 1;
		if ( !CompareGridSamplePoints( &lightGridGlob.points[pointIndex], &lightGridGlob.points[nextIndex] )
			|| IsBadGridPoint( &lightGridGlob.points[pointIndex] ) )
		{
			lastIndex = --lightGridGlob.pointCount;
			lightGridGlob.points[pointIndex] = lightGridGlob.points[lastIndex];
		}
	}
}

#line 315
/*
=============
LoadGridPoints
=============
*/
static void LoadGridPoints( void )
{
	sanityCheck( lightGridGlob.pointCount == 0 );
	LoadGridFile();
	if ( !lightGridGlob.pointCount )
	{
		LoadVisCacheLog();
		if ( !lightGridGlob.pointCount )
		{
			if ( !lightGridGlob.staticModelPointCount )
				return;
			lightGridGlob.points = new GridSamplePoint[8 * lightGridGlob.staticModelPointCount];
		}
	}
	AddStaticModelGridPoints();
	RemoveBadOrDuplicateGridPoints();
}

/*
=============
CheckGridTraces
=============
*/
static void CheckGridTraces( dlightGridEntry_t *entry, const float origin[3], int thread )
{
	int corner;
	float dir[3];
	float start[3];
	float end[3];
	float hit[3];
	TraceOutput trace;

	entry->needsTrace = 0;
	for ( corner = 0; corner < 8; corner++ )
	{
		dir[0] = ( corner & 1 ) ? -0.40824829f : 0.40824829f;
		dir[1] = ( corner & 2 ) ? -0.40824829f : 0.40824829f;
		dir[2] = ( corner & 4 ) ? -0.81649655f : 0.81649655f;
		Vec3Mad( origin, 0.125f, dir, end );
		Vec3Mad( origin, 78.133667f, dir, start );
		TraceWorld( thread, start, end, &trace );
		if ( !trace.hit || ( trace.hit->material->surfaceFlags & SURF_SKY ) )
			continue;
		Vec3Lerp( start, end, trace.fraction, hit );
		hit[2] -= 0.1f;
		if ( !IsPointBelowMap( hit ) )
			entry->needsTrace |= 1 << corner;
	}
	Vec3Mad( origin, 0.125f, options.sunDirection, start );
	Vec3Mad( origin, 262144.0f, options.sunDirection, end );
	TraceWorld( thread, start, end, &trace );
	if ( !trace.hit || ( trace.hit->material->surfaceFlags & SURF_SKY ) )
		entry->primaryLightIndex |= 1;
}

/*
=============
AddLightGridEntry
=============
*/
static dlightGridEntry_t *AddLightGridEntry( int thread, const GridSamplePoint *point )
{
	float origin[3];
	int entryIndex;
	unsigned short x;
	unsigned short y;
	unsigned short z;

	GridSamplePointToWorld( point, origin );
	AcquireThreadLock( (unsigned int)lightGridPoints );
	entryIndex = lightGridPointCount++;
	ReleaseThreadLock( (unsigned int)lightGridPoints );
	z = point->pos[2];
	x = point->pos[0];
	y = point->pos[1];
	lightGridPoints[entryIndex].xyz = ( ( x >> 2 ) << 21 ) | ( ( y >> 2 ) << 10 ) | ( z >> 2 );
	lightGridPoints[entryIndex].primaryLightIndex = ( ( x & 3 ) << 6 ) | ( ( y & 3 ) << 4 ) | ( ( z & 3 ) << 2 );
	CheckGridTraces( &lightGridPoints[entryIndex], origin, thread );
	return &lightGridPoints[entryIndex];
}

/*
=============
GatherIncidentEnergyInSpaceForLightFromDir
=============
*/
static void GatherIncidentEnergyInSpaceForLightFromDir( const float energy[3], const float lightFromDir[3], float incidentEnergy[8][3] )
{
	int dirIndex;
	float scale;

	for ( dirIndex = 0; dirIndex < ARRAY_COUNT( gridBasis ); dirIndex++ )
	{
		scale = Vec3Dot( gridBasis[dirIndex], lightFromDir );
		if ( scale > 0.0f )
			Vec3Mad( incidentEnergy[dirIndex], scale, energy, incidentEnergy[dirIndex] );
	}
}

/*
=============
GatherIncidentEnergyInSpaceForCoincidentLight
=============
*/
static void GatherIncidentEnergyInSpaceForCoincidentLight( const float color[3], float lighting[8][3] )
{
	int dirIndex;

	for ( dirIndex = 0; dirIndex < 8; dirIndex++ )
		Vec3Add( lighting[dirIndex], color, lighting[dirIndex] );
}

/*
=============
GatherLightingForGridPoint
=============
*/
static void GatherLightingForGridPoint( int pointIndex, int thread, float lighting[8][3] )
{
	float origin[3];
	int traceIndex;
	int hitCount;
	int hitIndex;
	WeightedSample hits[4];
	float color[3];
	float direction[3];
	int lightCount;
	int lightIndex;
	int influence;
	const float *sampleDirection;

	GridSamplePointToWorld( &lightGridGlob.points[pointIndex], origin );
	memset( lighting, 0, sizeof( float ) * 8 * 3 );
	for ( traceIndex = 0; traceIndex < options.doubleTraces; traceIndex++ )
	{
		sampleDirection = lightGridGlob.traceDirections[traceIndex];
		hitCount = FindLightingSamplesAndNormalFromPointInDirWithLength( thread, origin, sampleDirection, 262144.0f, hits, NULL );
		if ( !hitCount )
			continue;
		if ( hitCount == -1 )
		{
			GatherIncidentEnergyInSpaceForLightFromDir( lightGridGlob.skyColor, lightGridGlob.traceDirections[traceIndex], lighting );
			continue;
		}
		for ( hitIndex = 0; hitIndex < hitCount; hitIndex++ )
		{
			GetSampleSecondaryColor( hits[hitIndex].sample, color );
			Vec3Scale( color, lightGridGlob.sampleScale * hits[hitIndex].weight, color );
			GatherIncidentEnergyInSpaceForLightFromDir( color, lightGridGlob.traceDirections[traceIndex], lighting );
		}
	}
	lightCount = GetPointLightCount();
	for ( lightIndex = 0; lightIndex < lightCount; lightIndex++ )
	{
		influence = PointLightEvaluatePoint( thread, lightIndex, origin, NULL, direction, color, NULL );
		if ( influence == 1 )
			GatherIncidentEnergyInSpaceForLightFromDir( color, direction, lighting );
		else if ( influence == 2 )
			GatherIncidentEnergyInSpaceForCoincidentLight( color, lighting );
	}
}

/*
=============
SetLightGridColors
=============
*/
static void SetLightGridColors( const unsigned char rgb[8][3], dlightGridColors_t *colors )
{
	int channel;
	int dirIndex;

	for ( channel = 0; channel < 3; channel++ )
	{
		for ( dirIndex = 0; dirIndex < 8; dirIndex++ )
			colors->rgb[channel][dirIndex] = rgb[dirIndex][channel];
	}
}

/*
=============
CompareLightGridColors
=============
*/
static bool CompareLightGridColors( const dlightGridColors_t *colors0, const dlightGridColors_t *colors1, int maxDiffLimit, int totalDiffLimit,
									int *totalDiff, int *maxDiff )
{
	int channel;
	int dirIndex;
	int diff;

	*maxDiff = 0;
	*totalDiff = 0;
	for ( channel = 0; channel < 3; channel++ )
	{
		for ( dirIndex = 0; dirIndex < 8; dirIndex++ )
		{
			diff = abs( colors0->rgb[channel][dirIndex] - colors1->rgb[channel][dirIndex] );
			*totalDiff += diff;
			if ( *totalDiff > totalDiffLimit )
				return false;
			if ( *maxDiff < diff )
			{
				*maxDiff = diff;
				if ( diff > maxDiffLimit )
					return false;
			}
		}
	}
	return true;
}

/*
=============
AssignLightGridColors
=============
*/
static unsigned short AssignLightGridColors( const dlightGridColors_t *colors )
{
	int bestIndex;
	int maxDiffLimit;
	int totalDiffLimit;
	unsigned short colorsIndex;
	int totalDiff;
	int maxDiff;

	AcquireThreadLock( (unsigned int)lightGridColors );
	bestIndex = -1;
	maxDiffLimit = 8;
	totalDiffLimit = 96;
	for ( colorsIndex = 0; colorsIndex < lightGridColorCount; colorsIndex++ )
	{
		if ( !CompareLightGridColors( colors, &lightGridColors[colorsIndex], maxDiffLimit, totalDiffLimit, &totalDiff, &maxDiff ) )
			continue;
		if ( !totalDiff )
		{
			ReleaseThreadLock( (unsigned int)lightGridColors );
			return colorsIndex;
		}
		bestIndex = colorsIndex;
		maxDiffLimit = maxDiff;
		totalDiffLimit = totalDiff;
	}
	if ( bestIndex < 0 )
	{
		if ( lightGridColorCount == MAX_MAP_LIGHTGRID_COLORS )
			ErrorMsg( "MAX_MAP_LIGHTGRID_COLORS (%i) exceeded", MAX_MAP_LIGHTGRID_COLORS );
		bestIndex = lightGridColorCount++;
		lightGridColors[bestIndex] = *colors;
	}
	ReleaseThreadLock( (unsigned int)lightGridColors );
	return bestIndex;
}

/*
=============
StoreLightingForDir
=============
*/
static unsigned short StoreLightingForDir( const float lighting[8][3] )
{
	float adjusted[8][3];
	unsigned char rgb[8][3];
	dlightGridColors_t colors;
	int dirIndex;
	int channel;

	AdjustLightingContrast( 8, LIGHTING_NO_BASE_INDEX, lighting, adjusted );
	for ( dirIndex = 0; dirIndex < 8; dirIndex++ )
	{
		for ( channel = 0; channel < 3; channel++ )
			rgb[dirIndex][channel] = EncodeGammaCorrectedFloatInByte( adjusted[dirIndex][channel] );
	}
	SetLightGridColors( rgb, &colors );
	return AssignLightGridColors( &colors );
}

/*
=============
ProcessLightGridPoint
=============
*/
static void ProcessLightGridPoint( int pointIndex, int thread )
{
	dlightGridEntry_t *entry;
	float lighting[8][3];

	entry = AddLightGridEntry( thread, &lightGridGlob.points[pointIndex] );
	if ( !entry )
		return;
	memset( lighting, 0, sizeof( lighting ) );
	GatherLightingForGridPoint( pointIndex, thread, lighting );
	entry->colorsIndex = StoreLightingForDir( lighting );
}

/*
=============
CompareLightGridEntries
=============
*/
static int CompareLightGridEntries( const void *a, const void *b )
{
	int delta;

	delta = ( (const dlightGridEntry_t *)a )->xyz - ( (const dlightGridEntry_t *)b )->xyz;
	if ( delta )
		return delta;
	return ( (const dlightGridEntry_t *)a )->primaryLightIndex - ( (const dlightGridEntry_t *)b )->primaryLightIndex;
}

/*
=============
SetupGridTraceDirections
=============
*/
static void SetupGridTraceDirections( void )
{
	int traceIndex;
	float zDeviate;
	float yawDeviate;

	lightGridGlob.traceDirections = new float[options.doubleTraces][3];
	if ( !lightGridGlob.traceDirections )
		ErrorMsg( "Couldn't allocate %i bytes for grid trace directions", sizeof( float[3] ) * options.doubleTraces );
	for ( traceIndex = 0; traceIndex < options.doubleTraces; traceIndex++ )
	{
		zDeviate = rand() * ( 1.0f / ( RAND_MAX + 1.0f ) );
		yawDeviate = rand() * ( 1.0f / ( RAND_MAX + 1.0f ) );
		PointOnSphereFromUniformDeviates( zDeviate, yawDeviate, lightGridGlob.traceDirections[traceIndex] );
	}
	UniformPointsOnSphere( options.doubleTraces, lightGridGlob.traceDirections, sizeof( float[3] ) );
}

/*
=============
CalculateLightGrid
=============
*/
void CalculateLightGrid( int threads )
{
	lightGridColorCount = 0;
	lightGridPointCount = 0;
	LoadGridPoints();
	if ( !lightGridGlob.pointCount )
		return;
	SetupGridTraceDirections();
	Vec3Scale( options.skyColor, 2.0f / options.doubleTraces, lightGridGlob.skyColor );
	lightGridGlob.sampleScale = ( options.bounceFraction + options.bounceFraction ) / options.doubleTraces;
	ForEachQuantum( lightGridGlob.pointCount, ProcessLightGridPoint, threads );
	qsort( lightGridPoints, lightGridPointCount, sizeof( dlightGridEntry_t ), CompareLightGridEntries );
}
