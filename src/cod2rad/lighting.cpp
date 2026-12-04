/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - lightmap samples and lighting.
===========================================================================
*/
#include "cmdline.h"
#include <float.h>
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_round.h"
#include "lighting.h"
#include "threads.h"

extern "C" {
#include "../common/bspfile.h"
}


struct LightingGlobals
{
	void (*usefulSampleCallback)( LightingSample *sample, int thread );
	void (*wholeLightmapCallback)( LightingSample *samples, int lightmap, int thread );
	int numPointLightsPlusTwo;
	int lmapCount;
	LightingSample *lmapDefs;
	int totalSampleCount;
	int usefulSampleCount;
	LightingSampleVars *sampleVars;
};

LightingGlobals lightingGlob;

extern const float lightmapLuminanceWeights[3] = { 0.299f, 0.587f, 0.114f };

int GetPointLightCount( void );
void Lmap_FixBilinearBleeding( int lightmapCount, int threads );
void AdjustLightingContrast( int sampleCount, int baseIndex, const float (*srcSamples)[3], float (*dstColors)[3] );

#line 37
/*
=============
RegisterLightmap
=============
*/
void RegisterLightmap( int lmapIndex )
{
	assert( lmapIndex != LIGHTMAP_NONE );
	assert( lightingGlob.lmapDefs == NULL );
	if ( lightingGlob.lmapCount < lmapIndex + 1 )
		lightingGlob.lmapCount = lmapIndex + 1;

}

#line 47
/*
=============
InitLightingSamples
=============
*/
void InitLightingSamples( void )
{
	assertWithInt( lightingGlob.lmapCount >= 0, lightingGlob.lmapCount );
	lightingGlob.lmapDefs = (LightingSample *)new byte[sizeof( LightingSample ) * LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * lightingGlob.lmapCount];
	if ( !lightingGlob.lmapDefs )
		ErrorMsg( "Couldn't allocate %g MB for lightmap data in %i lightmaps\n", lightingGlob.lmapCount * ( sizeof( LightingSample ) * LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY / ( 1024.0f * 1024.0f ) ), lightingGlob.lmapCount );
	memset( lightingGlob.lmapDefs, 0, sizeof( LightingSample ) * LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * lightingGlob.lmapCount );
	lightingGlob.numPointLightsPlusTwo = GetPointLightCount() + 2;
}

#line 61
/*
=============
GetLightingSample
=============
*/
void GetLightingSample( int lmapIndex, float sScaledByMin, float tScaledByMin, LightingSample **sample )
{
	int s;
	int t;
	assertWithInt( lmapIndex >= 0 && lmapIndex < MAX_LIGHTMAPS, lmapIndex );
	assert( sample );
	s = FloorToInt( sScaledByMin );
	t = FloorToInt( tScaledByMin );

#line 76
	assertWithFloat( s >= 0 && s < LMAP_WIDTH_MIN, sScaledByMin );
	assertWithFloat( t >= 0 && t < LMAP_HEIGHT_MIN, tScaledByMin );
	*sample = &lightingGlob.lmapDefs[( lmapIndex * LMAP_HEIGHT_MIN + t ) * LMAP_WIDTH_MIN + s];
}

#line 79
/*
=============
GetLightingSubSample
=============
*/
void GetLightingSubSample( int lmapIndex, float sScaledByMax, float tScaledByMax, LightingSubSample *subSample )
{
	int s;
	int t;
	assertWithInt( lmapIndex >= 0 && lmapIndex < MAX_LIGHTMAPS, lmapIndex );
	assert( subSample );
	s = FloorToInt( sScaledByMax );
	t = FloorToInt( tScaledByMax );

#line 94
	assertWithFloat( s >= 0 && s < LMAP_WIDTH_MAX, sScaledByMax );
	assertWithFloat( t >= 0 && t < LMAP_HEIGHT_MAX, tScaledByMax );
	subSample->x = s & 1;
	subSample->y = t & 1;
	subSample->sample = &lightingGlob.lmapDefs[( lmapIndex * LMAP_HEIGHT_MIN + t / 2 ) * LMAP_WIDTH_MIN + s / 2];
}

/*
=============
PerUsefulLightingSampleCallbackWrapper
=============
*/
static void PerUsefulLightingSampleCallbackWrapper( int index, int thread )
{
	if ( lightingGlob.lmapDefs[index].areaX2 != 0.0f )
		lightingGlob.usefulSampleCallback( &lightingGlob.lmapDefs[index], thread );
}

/*
=============
PerLightmapCallbackWrapper
=============
*/
static void PerLightmapCallbackWrapper( int index, int thread )
{
	lightingGlob.wholeLightmapCallback( &lightingGlob.lmapDefs[index * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN], index, thread );
}

/*
=============
ForEachUsefulLightingSample
=============
*/
void ForEachUsefulLightingSample( void (*callback)( LightingSample *sample, int thread ), int threads )
{
	lightingGlob.usefulSampleCallback = callback;
	ForEachQuantum( lightingGlob.lmapCount * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN, PerUsefulLightingSampleCallbackWrapper, threads );
}

/*
=============
ForEachLightmap
=============
*/
void ForEachLightmap( void (*callback)( LightingSample *samples, int lightmap, int thread ), int threads )
{
	lightingGlob.wholeLightmapCallback = callback;
	ForEachQuantum( lightingGlob.lmapCount, PerLightmapCallbackWrapper, threads );
}

/*
=============
CountUsefulSamples
=============
*/
static void CountUsefulSamples( LightingSample *sample, int thread )
{
	lightingGlob.usefulSampleCount++;
}

#line 140
/*
=============
InitUsefulSamples
=============
*/
static void InitUsefulSamples( LightingSample *sample, int thread )
{
	assert( sample->vars == NULL );
	sample->vars = &lightingGlob.sampleVars[lightingGlob.usefulSampleCount];
	lightingGlob.usefulSampleCount++;
}

#line 148
/*
=============
LightingSampleAreasFinished
=============
*/
void LightingSampleAreasFinished( void )
{
	int bytes;

	assert( lightingGlob.totalSampleCount == 0 );
	lightingGlob.totalSampleCount = lightingGlob.lmapCount * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN;

	assert( lightingGlob.usefulSampleCount == 0 );
	ForEachUsefulLightingSample( CountUsefulSamples, 1 );

	assertMsg( lightingGlob.usefulSampleCount <= lightingGlob.totalSampleCount, va( "%i %i", lightingGlob.usefulSampleCount, lightingGlob.totalSampleCount ) );
	lightingGlob.sampleVars = (LightingSampleVars *)new byte[sizeof( LightingSampleVars ) * lightingGlob.usefulSampleCount];
	bytes = sizeof( LightingSampleVars ) * lightingGlob.usefulSampleCount;
	if ( !lightingGlob.sampleVars )
		ErrorMsg( "Couldn't allocate %.2g MB for %i useful lighting samples", bytes / ( 1024.0f * 1024.0f ), lightingGlob.usefulSampleCount );
	memset( lightingGlob.sampleVars, 0, bytes );
	lightingGlob.usefulSampleCount = 0;
	ForEachUsefulLightingSample( InitUsefulSamples, 1 );
}

#line 171
/*
=============
GetSampleSecondaryColor
=============
*/
void GetSampleSecondaryColor( const LightingSample *sample, float color[3] )
{
	assert( sample );
	assert( sample->vars );
	assertVec3NotNaN( sample->vars->gathered );
	Vec3Copy( sample->vars->gathered, color );
}

#line 182
/*
=============
Degamma
=============
*/
float Degamma( float color )
{
	assertWithFloat( color >= 0, color );
	return pow( color, options.gamma );
}

/*
=============
DegammaColor
=============
*/
void DegammaColor( float color[3] )
{
	color[0] = Degamma( color[0] );
	color[1] = Degamma( color[1] );
	color[2] = Degamma( color[2] );
}

#line 200
/*
=============
GammaCorrect
=============
*/
float GammaCorrect( float color )
{
	assertWithFloat( color >= 0, color );
	return pow( color, 1.0f / options.gamma );
}

/*
=============
GammaCorrectPrimaryVisibility
=============
*/
static void GammaCorrectPrimaryVisibility( float visibility[2][2], const LightingSampleVars *vars )
{
	int y;
	int x;

	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
			visibility[y][x] = GammaCorrect( vars->primaryVisibility[y][x] );
	}
}

/*
=============
EncodeFloatInByte
=============
*/
byte EncodeFloatInByte( float f )
{
	if ( f <= 0.0f )
		return 0;
	if ( f >= 1.0f )
		return 255;
	return RoundToInt( f * 255.0f );

}

/*
=============
StoreLightBytes
=============
*/
static void StoreLightBytes( const byte *colorBytes, const float visibility[2][2], int lightmap, int s, int t )
{
	byte *colors;
	byte *primary;
	int y;
	int x;

	colors = &lightBytes[( ( lightmap * 2048 + t ) * LMAP_WIDTH_SECONDARY + s ) * 4];
	colors[0] = colorBytes[0];
	colors[1] = colorBytes[1];
	colors[2] = colorBytes[2];
	colors[3] = colorBytes[3];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 + 0] = colorBytes[4];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 + 1] = colorBytes[5];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 + 2] = colorBytes[6];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 + 3] = colorBytes[7];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 2 + 0] = colorBytes[8];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 2 + 1] = colorBytes[9];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 2 + 2] = colorBytes[10];
	colors[LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 2 + 3] = colorBytes[11];
	primary = &lightBytes[( ( lightmap * 2048 + t ) * LMAP_WIDTH_PRIMARY + s ) * 2 + LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 3];
	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
			*primary++ = EncodeFloatInByte( visibility[y][x] );
		primary += LMAP_WIDTH_PRIMARY - 2;
	}
}

#line 281
/*
=============
AdjustLightingContrast
=============
*/
void AdjustLightingContrast( int sampleCount, int baseIndex, const float (*srcSamples)[3], float (*dstColors)[3] )
{
	float intensity[16];
	static const float lumaWeights[3] = { 0.299f, 0.587f, 0.114f };
	float minimum;
	float maximum;
	int sampleIndex;
	float pivot;
	float contrast;
	float scale;
	float value;
	float factor;

	assertWithInt( sampleCount > 0 && sampleCount <= ARRAY_COUNT( intensity ), sampleCount );
	assertWithInt( (baseIndex >= 0 && baseIndex < sampleCount) || baseIndex == LIGHTING_NO_BASE_INDEX, baseIndex );
	assert( srcSamples );
	assert( dstColors );
	minimum = FLT_MAX;
	maximum = -FLT_MAX;
	for ( sampleIndex = 0; sampleIndex < sampleCount; sampleIndex++ )
	{
		Vec3Add( options.ambientColor, srcSamples[sampleIndex], dstColors[sampleIndex] );
		intensity[sampleIndex] = Vec3Dot( dstColors[sampleIndex], lumaWeights );
		if ( minimum > intensity[sampleIndex] )
			minimum = intensity[sampleIndex];
		if ( maximum < intensity[sampleIndex] )
			maximum = intensity[sampleIndex];
	}

	if ( baseIndex == LIGHTING_NO_BASE_INDEX )
		pivot = ( minimum + maximum ) * 0.5f;
	else
		pivot = intensity[baseIndex];

	contrast = maximum - minimum;
	sanityCheckMsg( contrast >= 0.0f, va( "%g: %g <= %g", contrast, minimum, maximum ) );
	if ( contrast == 0.0f || contrast >= 0.5f )
		return;
	scale = pow( contrast + contrast, -options.contrastGain );
	for ( sampleIndex = 0; sampleIndex < sampleCount; sampleIndex++ )
	{
		value = ( intensity[sampleIndex] - pivot ) * scale + pivot;
		if ( value <= 0.0f )
		{
			Vec3Clear( dstColors[sampleIndex] );
		}
		else
		{
			factor = value / intensity[sampleIndex];
			Vec3Scale( dstColors[sampleIndex], factor, dstColors[sampleIndex] );
		}
	}
}

/*
=============
EncodeGammaCorrectedFloatInByte
=============
*/
byte EncodeGammaCorrectedFloatInByte( float f )
{
	if ( f <= 0.0f )
		return 0;
	if ( f >= 1.0f )
		return 255;
	return EncodeFloatInByte( GammaCorrect( f ) );
}

#line 345
/*
=============
BuildFinalLightmapSample
=============
*/
void BuildFinalLightmapSample( int lightmap, int s, int t )
{
	LightingSample *sample;
	float colors[4][3];
	byte colorBytes[12];
	float visibility[2][2];
	int plane;
	int i;

	sample = &lightingGlob.lmapDefs[( lightmap * LMAP_HEIGHT_MIN + t ) * LMAP_WIDTH_MIN + s];
	if ( sample->areaX2 > 0.0f )
	{
		assert( sample->vars );
		AdjustLightingContrast( 4, 0, sample->vars->incident, colors );
		for ( plane = 0; plane < 3; plane++ )
		{
			for ( i = 0; i < 4; i++ )
				colorBytes[plane * 4 + i] = EncodeGammaCorrectedFloatInByte( colors[i][plane] );
		}
		GammaCorrectPrimaryVisibility( visibility, sample->vars );
	}
	else
	{
		memset( visibility, 0, sizeof( visibility ) );
		memset( colorBytes, 0, sizeof( colorBytes ) );
	}
	StoreLightBytes( colorBytes, visibility, lightmap, s, t );
}

/*
=============
BuildFinalLightmaps
=============
*/
void BuildFinalLightmaps( void )
{
	int lightmap;
	int t;
	int s;

	PrintMsg( "Saving lightmaps...\n" );
	for ( lightmap = 0; lightmap < lightingGlob.lmapCount; lightmap++ )
	{
		for ( t = 0; t < LMAP_HEIGHT_MIN; t++ )
		{
			for ( s = 0; s < LMAP_WIDTH_MIN; s++ )
				BuildFinalLightmapSample( lightmap, s, t );
		}
	}
	numLightBytes = lightingGlob.lmapCount * ( ( LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 3 ) + ( LMAP_WIDTH_PRIMARY * LMAP_HEIGHT_PRIMARY * 1 * 1 ) );
}

#line 396
/*
=============
InitBleedingSamples
=============
*/
static void InitBleedingSamples( void )
{
	int bytes;
	LightingSampleVars *antiBleedVars;
	int antiBleedIndex;
	int lightmap;
	int t;
	int s;
	LightingSample *sample;

	bytes = sizeof( LightingSampleVars ) * ( lightingGlob.totalSampleCount - lightingGlob.usefulSampleCount );
	antiBleedVars = (LightingSampleVars *)new byte[bytes];
	if ( !antiBleedVars )
		ErrorMsg( "Couldn't allocate %i bytes to fix lightmap bleeding", bytes );
	memset( antiBleedVars, 0, bytes );
	antiBleedIndex = 0;
	for ( lightmap = 0; lightmap < lightingGlob.lmapCount; lightmap++ )
	{
		for ( t = 0; t < LMAP_HEIGHT_MIN; t++ )
		{
			for ( s = 0; s < LMAP_WIDTH_MIN; s++ )
			{
				sample = &lightingGlob.lmapDefs[( lightmap * LMAP_HEIGHT_MIN + t ) * LMAP_WIDTH_MIN + s];
				if ( !sample->vars )
				{
					assert( antiBleedIndex < lightingGlob.totalSampleCount - lightingGlob.usefulSampleCount );
					sample->vars = &antiBleedVars[antiBleedIndex];
					antiBleedIndex++;
				}
			}
		}
	}
	assertMsg( antiBleedIndex == lightingGlob.totalSampleCount - lightingGlob.usefulSampleCount, va( "%i != %i - %i == %i", antiBleedIndex, lightingGlob.totalSampleCount - lightingGlob.usefulSampleCount, lightingGlob.totalSampleCount, lightingGlob.usefulSampleCount ) );
}

/*
=============
FixLightmapBleeding
=============
*/
void FixLightmapBleeding( int threads )
{
	InitBleedingSamples();
	Lmap_FixBilinearBleeding( lightingGlob.lmapCount, threads );
}
