/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - light transport between lightmap samples (radiosity).
===========================================================================
*/
#include "cmdline.h"
#include <math.h>
#include "com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_shared.h"
extern "C" {
#include "../common/bspfile.h"
}
extern "C" {
#include "../cod2map/shaders.h"
}
#include "../src/universal/surfaceflags.h"
#include "geometry.h"
#include "lighting.h"
#include "threads.h"
#include "pointlights.h"
#include <float.h>

#define LIGHT_TRANSPORTS_PER_BLOCK	13
#define LIGHT_TRANSPORT_BLOCKS		51

struct LightTransport
{
	LightingSample *sample;
	int radiosityIndex;
	float weight;
};

struct LightTransportBlock
{
	LightTransport transports[LIGHT_TRANSPORTS_PER_BLOCK];
	LightTransportBlock *next;
};

struct LightTransportPool
{
	LightTransportBlock blocks[LIGHT_TRANSPORT_BLOCKS];
	LightTransportPool *next;
};

struct RadiositySample
{
	float direction[3];
	float radius;
};

struct CompileGlobals
{
	int compileLightCount;
	float threadMaxRadiosity[2];
	float radiositySampleWeight;
	RadiositySample *radiositySamples;
	LightTransportPool *transportPool;
	int transportPoolUsed;
};

static CompileGlobals compileGlob;

static const float surfaceBasis[4][3] =
{
	{ 0.0f, 0.0f, 1.0f },
	{ 0.0f, 0.81649655f, 0.57735026f },
	{ -0.70710677f, -0.40824828f, 0.57735026f },
	{ 0.70710677f, -0.40824828f, 0.57735026f },
};

bool TraceStaticModels( const float start[3], const float end[3] );
float Vec2DistanceSq( const vec2_t p1, const vec2_t p2 );
void ForEachUsefulLightingSample( void (*callback)( LightingSample *sample, int thread ), int threads );
void LightingSampleAreasFinished( void );
void FixLightmapBleeding( int threads );
void SetLightingSampleAreas( int threads );
void BuildLightTransfers( int threads );
void BuildCollision( void );
void CalculateLightGrid( int threads );
void CalculateGroundLightingForAllStaticModels( void );

/*
Dead-code reconstruction (not original source):
The complete direction-weight converter and hemisphere sampler below follow
original CoD4 cod4rad x86/x64 native bodies.  Function/local names and the
CoD2 compile.cpp placement are reconstructed; their original spellings and
CoD2 tool membership are not recovered.  The four directions agree with
surfaceBasis above.  Literal spellings reproduce the observed float values.
*/
static void LightingDirectionToBasisWeights( const float direction[3], float weights[4] )
{
	float phase;
	float polarAngle;

	phase = atan2( direction[1], direction[0] );
	phase = phase * 0.477464825f - 0.75f;
	if ( phase < 0.0f )
		phase += 3.0f;
	else if ( phase > 3.0f )
		phase -= 3.0f;

	if ( phase < 1.0f )
	{
		weights[1] = 1.0f - phase;
		weights[2] = phase;
		weights[3] = 0.0f;
	}
	else if ( phase < 2.0f )
	{
		weights[1] = 0.0f;
		weights[2] = 2.0f - phase;
		weights[3] = phase - 1.0f;
	}
	else
	{
		weights[1] = phase - 2.0f;
		weights[2] = 0.0f;
		weights[3] = 3.0f - phase;
	}

	polarAngle = acos( direction[2] );
	weights[0] = 1.0f - polarAngle / 0.9553166f;
	if ( weights[0] < 0.0f )
		weights[0] = 0.0f;
	else if ( weights[0] > 1.0f )
		weights[0] = 1.0f;

	weights[1] *= 1.0f - weights[0];
	weights[2] *= 1.0f - weights[0];
	weights[3] *= 1.0f - weights[0];
}

/*
=============
SampleBasisLightingOnHemisphere
=============
*/
void SampleBasisLightingOnHemisphere( const float incidentEnergy[4][3], float (*samples)[3], int sampleCount )
{
	int row, column, basisIndex;
	float sampleCountFloat;
	float direction[3], weights[4];
	float radiusSquared, heightSquared;

	sampleCountFloat = (float)sampleCount;
	for ( row = 0; row < sampleCount; ++row )
	{
		direction[1] = (row + 0.5f) / sampleCountFloat * 2.0f - 1.0f;
		for ( column = 0; column < sampleCount; ++column )
		{
			direction[0] = (column + 0.5f) / sampleCountFloat * 2.0f - 1.0f;
			radiusSquared = direction[0] * direction[0] + direction[1] * direction[1];
			heightSquared = 1.0f - radiusSquared;
			if ( heightSquared < 0.0f )
				continue;
			direction[2] = sqrt( heightSquared );
			LightingDirectionToBasisWeights( direction, weights );
			Vec3Clear( *samples );
			for ( basisIndex = 0; basisIndex < 4; ++basisIndex )
				Vec3Mad( *samples, weights[basisIndex], incidentEnergy[basisIndex], *samples );
			++samples;
		}
	}
}

/*
=============
GatherSurfaceIncidentEnergyForLightFromDir
=============
*/
static void GatherSurfaceIncidentEnergyForLightFromDir( const float energy[3], const float lightFromDir[3], float incidentEnergy[4][3] )
{
	int dirIndex;
	float scale;

	for ( dirIndex = 0; dirIndex < ARRAY_COUNT( surfaceBasis ); dirIndex++ )
	{
		scale = Vec3Dot( surfaceBasis[dirIndex], lightFromDir );
		if ( scale > 0.0f )
			Vec3Mad( incidentEnergy[dirIndex], scale, energy, incidentEnergy[dirIndex] );
	}
}

/*
=============
GatherSurfaceIncidentEnergyForCoincidentLight
=============
*/
static void GatherSurfaceIncidentEnergyForCoincidentLight( const float color[3], float incidentEnergy[4][3] )
{
	int dirIndex;

	for ( dirIndex = 0; dirIndex < 4; dirIndex++ )
		Vec3Add( incidentEnergy[dirIndex], color, incidentEnergy[dirIndex] );
}

/*
=============
AllocLightTransportBlock
=============
*/
static LightTransportBlock *AllocLightTransportBlock( void )
{
	LightTransportPool *pool;
	LightTransportBlock *block;

	AcquireThreadLock( (unsigned int)&compileGlob.transportPool );
	if ( !compileGlob.transportPoolUsed )
	{
		pool = new LightTransportPool;
		if ( !pool )
			ErrorMsg( "Out of memory allocating light transport block" );
		memset( pool, 0, sizeof( *pool ) );
		pool->next = compileGlob.transportPool;
		compileGlob.transportPool = pool;
	}
	block = &compileGlob.transportPool->blocks[compileGlob.transportPoolUsed];
	if ( ++compileGlob.transportPoolUsed == LIGHT_TRANSPORT_BLOCKS )
		compileGlob.transportPoolUsed = 0;
	ReleaseThreadLock( (unsigned int)&compileGlob.transportPool );
	return block;
}

/*
=============
FindFreeLightTransport
=============
*/
static int FindFreeLightTransport( const LightTransportBlock *block )
{
	int low;
	int high;
	int mid;

	if ( !block || block->transports[LIGHT_TRANSPORTS_PER_BLOCK - 1].sample )
		return -1;
	low = 0;
	high = LIGHT_TRANSPORTS_PER_BLOCK - 1;
	while ( low < high )
	{
		mid = ( low + high ) >> 1;
		if ( block->transports[mid].sample )
			low = mid + 1;
		else
			high = mid;
	}
	return low;
}

#line 238
/*
=============
AddLightTransport
=============
*/
static void AddLightTransport( LightingSample *fromSample, LightingSample *toSample, int radiosityIndex, float weight )
{
	LightingSampleVars *vars;
	LightTransportBlock *block;
	LightTransport *transport;
	int transportIndex;

	assert( fromSample );
	assert( fromSample->vars );
	assertWithFloat( weight >= -1.0e-5f, weight );

	if ( weight <= 0.0f )
		return;

	vars = fromSample->vars;
	AcquireThreadLock( (unsigned int)fromSample );
	for ( block = vars->transports; block; block = block->next )
	{
		for ( transportIndex = 0; transportIndex < ARRAY_COUNT( block->transports ); transportIndex++ )
		{
			transport = &block->transports[transportIndex];
			if ( !transport->sample )
				break;
			if ( transport->sample == toSample && transport->radiosityIndex == radiosityIndex )
			{
				transport->weight += weight;
				ReleaseThreadLock( (unsigned int)fromSample );
				return;
			}
		}
	}

	transportIndex = FindFreeLightTransport( vars->transports );
	if ( transportIndex < 0 )
	{
		block = AllocLightTransportBlock();
		sanityCheck( block );
		block->next = vars->transports;
		vars->transports = block;
		transportIndex = 0;
	}
	transport = &vars->transports->transports[transportIndex];
	transport->sample = toSample;
	transport->radiosityIndex = radiosityIndex;
	transport->weight = weight;
	ReleaseThreadLock( (unsigned int)fromSample );
}

#line 288
/*
=============
ClearLightTransports
=============
*/
static void ClearLightTransports( LightingSample *sample, int thread )
{
	assert( sample );
	assert( sample->vars );
	sample->vars->transports = NULL;
}

#line 296
/*
=============
GetSampleUnscatteredLuminance
=============
*/
static float GetSampleUnscatteredLuminance( const LightingSample *sample )
{
	assert( sample );
	assert( sample->vars );
	return ( sample->vars->unscattered[0] + sample->vars->unscattered[1] + sample->vars->unscattered[2] ) * ( 1.0f / 3 );
}

/*
=============
FindLightingSamplesAndNormalFromPointInDirWithLength
=============
*/
int FindLightingSamplesAndNormalFromPointInDirWithLength( int thread, const float start[3], const float direction[3], float length,
														  WeightedSample hits[], float normal[3] )
{
	float traceStart[3];
	float traceEnd[3];
	TraceOutput trace;
	float lightmap[2];
	float s;
	float t;

	Vec3Mad( start, 0.125f, direction, traceStart );
	Vec3Mad( traceStart, length, direction, traceEnd );
	TraceWorld( thread, traceStart, traceEnd, &trace );
	if ( !trace.hit )
		return 0;
	if ( normal )
		Vec3Copy( trace.hit->plane, normal );
	if ( trace.hit->material->surfaceFlags & SURF_SKY )
		return TraceStaticModels( traceStart, traceEnd ) ? 0 : -1;
	if ( trace.hit->lightmapIndex == LIGHTMAP_NONE )
		return 0;
	Vec2Scale( diskGfxVertices[trace.hit->indices[0]].lightmap, 1.0f - trace.bary0 - trace.bary1, lightmap );
	Vec2Mad( lightmap, trace.bary0, diskGfxVertices[trace.hit->indices[1]].lightmap, lightmap );
	Vec2Mad( lightmap, trace.bary1, diskGfxVertices[trace.hit->indices[2]].lightmap, lightmap );
	Vec2Scale( lightmap, 512.0f, lightmap );
	s = ClampFloat( floor( lightmap[0] ), 0.0f, LMAP_WIDTH_MIN - 1.0f );
	t = ClampFloat( floor( lightmap[1] ), 0.0f, LMAP_HEIGHT_MIN - 1.0f );
	hits[0].weight = 1.0f;
	GetLightingSample( trace.hit->lightmapIndex, s, t, &hits[0].sample );
	return hits[0].sample->areaX2 > 0.0f;
}

#line 475
/*
=============
SunTraceAtPoint
=============
*/
static void SunTraceAtPoint( int thread, const float point[3], const float basis[3][3], float areaFactor, float subAreaFactor,
							 LightingSubSample *subSample )
{
	float cosine;
	float start[3];
	float end[3];
	TraceOutput trace;
	LightingSampleVars *sampleVars;
	float energy[3];

	assert( subSample );
	assert( subSample->sample );
	assert( subSample->sample->vars );
	assertWithFloat( subAreaFactor > 0, subAreaFactor );

	cosine = Vec3Dot( options.sunDirection, basis[2] );
	if ( cosine <= 0.0f )
		return;

	Vec3Mad( point, 0.125f, basis[2], start );
	Vec3Mad( start, 262144.0f, options.sunDirection, end );

	TraceWorld( thread, start, end, &trace );
	if ( !trace.hit )
		return;
	if ( !( trace.hit->material->surfaceFlags & SURF_SKY ) )
		return;
	if ( TraceStaticModels( start, end ) )
		return;

	sampleVars = subSample->sample->vars;
	sampleVars->primaryVisibility[subSample->y][subSample->x] += subAreaFactor;

	Vec3Scale( options.sunColor, areaFactor, energy );
	assertVec3NotNaN( energy );
	Vec3Mad( sampleVars->unscattered, cosine, energy, sampleVars->unscattered );
	assertVec3NotNaN( sampleVars->unscattered );
}

#line 516
/*
=============
LightTraceAtPoint
=============
*/
static void LightTraceAtPoint( int thread, int lightIndex, const float point[3], const float basis[3][3], float areaFactor, LightingSample *sample )
{
	int influence;
	float direction[3];
	float color[3];
	float cosine;
	LightingSampleVars *sampleVars;
	float energy[3];
	float localDir[3];

	assert( sample );
	assert( sample->vars );

	influence = PointLightEvaluatePoint( thread, lightIndex - 2, point, basis[2], direction, color, &cosine );
	if ( !influence )
		return;

	sampleVars = sample->vars;

	Vec3Scale( color, areaFactor, energy );
	assertVec3NotNaN( energy );
	if ( influence == 2 )
	{
		GatherSurfaceIncidentEnergyForCoincidentLight( energy, sampleVars->incident );
	}
	else
	{
		localDir[0] = Vec3Dot( direction, basis[0] );
		localDir[1] = Vec3Dot( direction, basis[1] );
		localDir[2] = Vec3Dot( direction, basis[2] );
		GatherSurfaceIncidentEnergyForLightFromDir( energy, localDir, sampleVars->incident );
	}
	Vec3Mad( sampleVars->unscattered, cosine, energy, sampleVars->unscattered );
	assertVec3NotNaN( sampleVars->unscattered );
}

/*
=============
RadiositySampleRadius
=============
*/
static float RadiositySampleRadius( int index )
{
	float radiusSquared;
	int sampleIndex;
	float distSq;

	radiusSquared = 0.999f - sqrt( compileGlob.radiositySamples[index].direction[0] * compileGlob.radiositySamples[index].direction[0]
								   + compileGlob.radiositySamples[index].direction[1] * compileGlob.radiositySamples[index].direction[1] );
	radiusSquared *= radiusSquared;
	for ( sampleIndex = 0; sampleIndex < options.traces; sampleIndex++ )
	{
		if ( sampleIndex == index )
			continue;
		distSq = Vec2DistanceSq( compileGlob.radiositySamples[index].direction, compileGlob.radiositySamples[sampleIndex].direction ) * 0.25f;
		if ( radiusSquared > distSq )
			radiusSquared = distSq;
	}
	return sqrt( radiusSquared );
}

/*
=============
GenerateRadiositySamples
=============
*/
static void GenerateRadiositySamples( void )
{
	int sampleIndex;
	RadiositySample *sample;

	compileGlob.radiositySamples = new RadiositySample[options.traces];
	UniformPointsOnHemisphere( options.traces, compileGlob.radiositySamples, sizeof( RadiositySample ) );
	if ( options.traces == 1 )
	{
		sample = &compileGlob.radiositySamples[0];
		sample->direction[0] = 0.0f;
		sample->direction[1] = 0.0f;
	}
	for ( sampleIndex = 0; sampleIndex < options.traces; sampleIndex++ )
	{
		sample = &compileGlob.radiositySamples[sampleIndex];
		sample->radius = RadiositySampleRadius( sampleIndex ) * options.jitter;
	}
	compileGlob.radiositySampleWeight = 1.0f / options.traces;
}

#line 625
/*
=============
AddBouncedLight
=============
*/
static void AddBouncedLight( LightingSample *sample, const float bouncedLight[3], float weight )
{
	LightingSampleVars *sampleVars;
	float energy[3];

	assert( sample );
	assert( sample->vars );
	assert( !IS_NAN(weight) );
	assertVec3NotNaN( bouncedLight );

	sampleVars = sample->vars;
	Vec3Scale( bouncedLight, weight, energy );

	AcquireThreadLock( (unsigned int)sample );
	Vec3Add( sampleVars->gathered, energy, sampleVars->gathered );
	Vec3Add( sampleVars->unscattered, energy, sampleVars->unscattered );

	assertVec3NotNaN( sampleVars->unscattered );
	ReleaseThreadLock( (unsigned int)sample );
}

#line 648
/*
=============
BounceLightFromSample
=============
*/
static void BounceLightFromSample( LightingSample *sourceSample, int thread )
{
	float luminance;
	LightingSampleVars *sourceSampleVars;
	float bouncedLight[3];
	LightTransportBlock *block;
	int transportIndex;

	assert( sourceSample );
	assert( sourceSample->vars );

	luminance = GetSampleUnscatteredLuminance( sourceSample );
	if ( luminance == 0.0f )
		return;

	if ( compileGlob.threadMaxRadiosity[thread] < luminance )
		compileGlob.threadMaxRadiosity[thread] = luminance;

	sourceSampleVars = sourceSample->vars;
	assertVec3NotNaN( sourceSampleVars->unscattered );

	AcquireThreadLock( (unsigned int)sourceSample );
	Vec3Scale( sourceSampleVars->unscattered, options.bounceFraction, bouncedLight );
	Vec3Clear( sourceSampleVars->unscattered );
	ReleaseThreadLock( (unsigned int)sourceSample );

	assertVec3NotNaN( bouncedLight );
	for ( block = sourceSampleVars->transports; block; block = block->next )
	{
		for ( transportIndex = 0; transportIndex < ARRAY_COUNT( block->transports ); transportIndex++ )
		{
			if ( !block->transports[transportIndex].sample )
				break;
			AddBouncedLight( block->transports[transportIndex].sample, bouncedLight, block->transports[transportIndex].weight );
		}
	}
}

/*
=============
RadiosityStep
=============
*/
static float RadiosityStep( int threads )
{
	int threadIndex;

	memset( compileGlob.threadMaxRadiosity, 0, sizeof( compileGlob.threadMaxRadiosity ) );
	ForEachUsefulLightingSample( BounceLightFromSample, threads );
	for ( threadIndex = 1; threadIndex < threads; threadIndex++ )
	{
		if ( compileGlob.threadMaxRadiosity[0] < compileGlob.threadMaxRadiosity[threadIndex] )
			compileGlob.threadMaxRadiosity[0] = compileGlob.threadMaxRadiosity[threadIndex];
	}
	return compileGlob.threadMaxRadiosity[0];
}

/*
=============
Radiosity
=============
*/
static void Radiosity( float threshold, int threads )
{
	float firstEnergy;
	int bounce;
	float energy;

	firstEnergy = FLT_MAX;
	bounce = 0;
	for ( ;; )
	{
		BeginProgress( va( "Radiosity bounce %i...", ++bounce ) );
		energy = RadiosityStep( threads );
		EndProgress();
		if ( bounce == 1 )
		{
			firstEnergy = energy;
		}
		else if ( energy > 2.0f * firstEnergy )
		{
			PrintMsg( "\n\nAborting radiosity due to a positive feedback loop.\n" );
			PrintMsg( "This can usually be fixed by changing '-traces' slightly (currently %i).\n", options.traces );
			PrintMsg( "Reducing the bounce fraction can also help this (currently %g).\n", options.bounceFraction );
			return;
		}
		if ( !( energy > threshold ) )
			return;
	}
}

/*
=============
AddBouncedLightToLightmap
=============
*/
static void AddBouncedLightToLightmap( LightingSample *sample, int thread )
{
	float color[3];
	LightTransportBlock *block;
	int transportIndex;
	float weight;
	float energy[3];

	AcquireThreadLock( (unsigned int)sample );
	GetSampleSecondaryColor( sample, color );
	ReleaseThreadLock( (unsigned int)sample );
	for ( block = sample->vars->transports; block; block = block->next )
	{
		for ( transportIndex = 0; transportIndex < ARRAY_COUNT( block->transports ); transportIndex++ )
		{
			if ( !block->transports[transportIndex].sample )
				break;
			weight = options.bounceFraction * block->transports[transportIndex].weight;
			Vec3Scale( color, weight, energy );
			AcquireThreadLock( (unsigned int)block->transports[transportIndex].sample );
			GatherSurfaceIncidentEnergyForLightFromDir( energy, compileGlob.radiositySamples[block->transports[transportIndex].radiosityIndex].direction,
														block->transports[transportIndex].sample->vars->incident );
			ReleaseThreadLock( (unsigned int)block->transports[transportIndex].sample );
		}
	}
}

/*
=============
FreeLightTransports
=============
*/
static void FreeLightTransports( void )
{
	LightTransportPool *pool;

	while ( compileGlob.transportPool )
	{
		pool = compileGlob.transportPool;
		compileGlob.transportPool = pool->next;
		delete pool;
	}
	ForEachUsefulLightingSample( ClearLightTransports, 1 );
}

/*
=============
Compile
=============
*/
void Compile( int threads )
{
	compileGlob.compileLightCount = GetPointLightCount() + 2;
	if ( !options.noRadiosity )
	{
		BuildCollision();
		BeginProgress( "Calculating sample areas..." );
		SetLightingSampleAreas( threads );
		EndProgress();
		LightingSampleAreasFinished();
		GenerateRadiositySamples();
		BeginProgress( "Building light transport..." );
		BuildLightTransfers( threads );
		EndProgress();
	}
	Radiosity( 0.001f, threads );
	BeginProgress( "Building lightmaps..." );
	ForEachUsefulLightingSample( AddBouncedLightToLightmap, threads );
	EndProgress();
	BeginProgress( "Calculating light grid..." );
	CalculateLightGrid( threads );
	EndProgress();
	BeginProgress( "Calculating ground lighting for static models..." );
	CalculateGroundLightingForAllStaticModels();
	EndProgress();
	FreeLightTransports();
	FixLightmapBleeding( threads );
}

#line 409
/*
=============
FindLightingTransferAtPointInDir
=============
*/
static void FindLightingTransferAtPointInDir( int thread, LightingSample *sample, const float point[3], const float basis[3][3], float areaFactor,
											  int radiosityIndex )
{
	const RadiositySample *radiositySample;
	float random[2];
	float radius;
	float local[3];
	float radiusSquared;
	float direction[3];
	WeightedSample hits[4];
	int hitCount;
	LightingSampleVars *sampleVars;
	float weight;
	float energy[3];
	int hitIndex;

	radiositySample = &compileGlob.radiositySamples[radiosityIndex];
	do
	{
		random[0] = rand() * ( 2.0f / RAND_MAX ) - 1.0f;
		random[1] = rand() * ( 2.0f / RAND_MAX ) - 1.0f;
	}
	while ( random[0] * random[0] + random[1] * random[1] > 1.0f );
	radius = radiositySample->radius;
	local[0] = random[0] * radius + radiositySample->direction[0];
	local[1] = random[1] * radius + radiositySample->direction[1];
	radiusSquared = local[0] * local[0] + local[1] * local[1];
	if ( radiusSquared <= 1.0f )
	{
		local[2] = sqrt( 1.0f - radiusSquared );
	}
	else
	{
		Vec2Normalize( local );
		local[2] = 0.001f;
	}
	assertWithFloat( areaFactor > 0, areaFactor );
	assertWithFloat( sample->areaX2 > 0, sample->areaX2 );
	assert( sample->vars );
	assert( sample->vars->incident );

	sampleVars = sample->vars;
	Vec3Scale( basis[0], local[0], direction );
	Vec3Mad( direction, local[1], basis[1], direction );
	Vec3Mad( direction, local[2], basis[2], direction );

	hitCount = FindLightingSamplesAndNormalFromPointInDirWithLength( thread, point, direction, 262144.0f, hits, NULL );
	if ( !hitCount )
		return;

	weight = compileGlob.radiositySampleWeight * areaFactor;
	if ( hitCount == -1 )
	{
		Vec3Scale( options.skyColor, weight, energy );
		assertVec3NotNaN( energy );
		GatherSurfaceIncidentEnergyForLightFromDir( energy, local, sampleVars->incident );
		Vec3Add( sampleVars->gathered, energy, sampleVars->gathered );
		Vec3Add( sampleVars->unscattered, energy, sampleVars->unscattered );
		assertVec3NotNaN( sampleVars->unscattered );
		return;
	}
	for ( hitIndex = 0; hitIndex < hitCount; hitIndex++ )
		AddLightTransport( hits[hitIndex].sample, sample, radiosityIndex, weight * hits[hitIndex].weight );
}

/*
=============
FindLightingTransfers
=============
*/
void FindLightingTransfers( int thread, const float point[3], const float basis[3][3], float areaFactor, float subAreaFactor,
							LightingSubSample *subSample )
{
	int radiosityIndex;
	int lightIndex;

	for ( radiosityIndex = 0; radiosityIndex < options.traces; radiosityIndex++ )
		FindLightingTransferAtPointInDir( thread, subSample->sample, point, basis, areaFactor, radiosityIndex );
	SunTraceAtPoint( thread, point, basis, areaFactor, subAreaFactor, subSample );
	for ( lightIndex = 2; lightIndex < compileGlob.compileLightCount; lightIndex++ )
		LightTraceAtPoint( thread, lightIndex, point, basis, areaFactor, subSample->sample );
}
