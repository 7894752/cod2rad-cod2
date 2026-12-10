/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - lightmap bleeding fix-up (bilinear filtering of unused texels).
===========================================================================
*/
#include "cmdline.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_round.h"
#include "lighting.h"

#define LMAP_SAMPLE_COUNT		( LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY )

struct LightmapBleedCallbacks
{
	float (*GetSampleAreaX2)( const LightingSample *samples, int s, int t );
	void (*CopySample)( const LightingSample *srcSamples, int s, int t, LightingSample *dstSamples );
	void (*ScaleSample)( float scale, LightingSample *samples, int s, int t );
	void (*AddWeightedSample)( const LightingSample *srcSamples, int srcS, int srcT, float weight,
							   LightingSample *dstSamples, int dstS, int dstT );
};

typedef void (*AreaCallback)( float area, const float centroid[2], const float coords[][2], int count, void *user );

void ForEachLightmapPixelInPoly( AreaCallback callback, int sampleScale, int threads );

static byte *lmapBleedSecondary;
static byte *lmapBleedPrimary;

/*
=============
Lmap_GetAveragePrimaryVisibility
=============
*/
bool Lmap_GetAveragePrimaryVisibility( const LightingSample *sample, float *visibility )
{
	int y;
	int x;
	float total;
	float count;
	float value;

	total = 0.0f;
	count = 0.0f;
	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
		{
			if ( sample->subarea[y][x] > 0.0f )
			{
				value = ClampFloat( GammaCorrect( sample->vars->primaryVisibility[y][x] ), 0.0f, 1.0f );
				total += value;
				count += 1.0f;
			}
		}
	}
	if ( count == 0.0f )
		return false;
	*visibility = Degamma( total / count );
	return true;
}

#line 92
/*
=============
Lmap_UpdateBleeding
=============
*/
static void Lmap_UpdateBleeding( byte *bleeding, int lightmap, int lmapWidth, int lmapHeight, float sCoord, float tCoord )
{
	static const byte lmapQuadrantBits[2][2] = { { 0xC1, 0x07 }, { 0x70, 0x1C } };
	int s;
	int t;
	int sideS;
	int sideT;
	int index;

	s = FloorToInt( sCoord );
	t = FloorToInt( tCoord );
	assertWithInt( s >= 0 && s < lmapWidth, sCoord );
	assertWithInt( t >= 0 && t < lmapWidth, sCoord );
	sideS = sCoord - s >= 0.5f;
	sideT = tCoord - t >= 0.5f;
	index = ( lightmap * lmapHeight + t ) * lmapWidth + s;
	bleeding[index] |= lmapQuadrantBits[sideT][sideS];
}

/*
=============
Lmap_FindBleedingCallback
=============
*/
static void Lmap_FindBleedingCallback( float area, const float centroid[2], const float coords[][2], int count, void *user )
{
	int lightmap;

	lightmap = *(int *)user;
	Lmap_UpdateBleeding( lmapBleedSecondary, lightmap, LMAP_WIDTH_SECONDARY, LMAP_HEIGHT_SECONDARY, centroid[0], centroid[1] );
	Lmap_UpdateBleeding( lmapBleedPrimary, lightmap,LMAP_WIDTH_PRIMARY, LMAP_HEIGHT_PRIMARY, centroid[0] * 2.0f, centroid[1] * 2.0f );
}

/*
=============
Lmap_GetSampleAreaX2_Secondary
=============
*/
static float Lmap_GetSampleAreaX2_Secondary( const LightingSample *samples, int s, int t )
{
	return samples[t * LMAP_WIDTH_SECONDARY + s].areaX2;
}

/*
=============
Lmap_GetSampleAreaX2_Primary
=============
*/
static float Lmap_GetSampleAreaX2_Primary( const LightingSample *samples, int s, int t )
{
	return samples[t / 2 * LMAP_WIDTH_SECONDARY + s / 2].subarea[t & 1][s & 1];
}

/*
=============
Lmap_SetUnusedPrimaryVisibility
=============
*/
static void Lmap_SetUnusedPrimaryVisibility( LightingSample *sample, float visibility )
{
	int y;
	int x;

	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
		{
			if ( sample->subarea[y][x] == 0.0f )
				sample->vars->primaryVisibility[y][x] = visibility;
		}
	}
}

/*
=============
Lmap_AddUnusedPrimaryVisibility
=============
*/
static void Lmap_AddUnusedPrimaryVisibility( LightingSample *sample, float visibility )
{
	int y;
	int x;

	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
		{
			if ( sample->subarea[y][x] == 0.0f )
				sample->vars->primaryVisibility[y][x] += visibility;
		}
	}
}

/*
=============
Lmap_ScaleUnusedPrimaryVisibility
=============
*/
static void Lmap_ScaleUnusedPrimaryVisibility( LightingSample *sample, float scale )
{
	int y;
	int x;

	for ( y = 0; y < 2; y++ )
	{
		for ( x = 0; x < 2; x++ )
		{
			if ( sample->subarea[y][x] == 0.0f )
				sample->vars->primaryVisibility[y][x] *= scale;
		}
	}
}

/*
=============
Lmap_CopySample_Secondary
=============
*/
static void Lmap_CopySample_Secondary( const LightingSample *srcSamples, int s, int t, LightingSample *dstSamples )
{
	const LightingSample *src;
	LightingSample *dst;
	float visibility;

	src = &srcSamples[t * LMAP_WIDTH_SECONDARY + s];
	dst = &dstSamples[t * LMAP_WIDTH_SECONDARY + s];
	dst->areaX2 = src->areaX2;
	memcpy( dst->vars->incident, src->vars->incident, sizeof( dst->vars->incident ) );
	if ( Lmap_GetAveragePrimaryVisibility( src, &visibility ) )
		Lmap_SetUnusedPrimaryVisibility( dst, visibility );
}

/*
=============
Lmap_CopySample_Primary
=============
*/
static void Lmap_CopySample_Primary( const LightingSample *srcSamples, int s, int t, LightingSample *dstSamples )
{
	const LightingSample *src;
	LightingSample *dst;
	int x;
	int y;

	src = &srcSamples[t / 2 * LMAP_WIDTH_SECONDARY + s / 2];
	x = s & 1;
	y = t & 1;
	dst = &dstSamples[t / 2 * LMAP_WIDTH_SECONDARY + s / 2];
	dst->subarea[y][x] = src->subarea[y][x];
	dst->vars->primaryVisibility[y][x] = src->vars->primaryVisibility[y][x];
}

/*
=============
Lmap_ScaleSample_Secondary
=============
*/
static void Lmap_ScaleSample_Secondary( float scale, LightingSample *samples, int s, int t )
{
	LightingSample *sample;
	int i;
	int j;

	sample = &samples[t * LMAP_WIDTH_SECONDARY + s];
	sample->areaX2 *= scale;
	for ( i = 0; i < 4; i++ )
	{
		for ( j = 0; j < 3; j++ )
			sample->vars->incident[i][j] *= scale;
	}
	Lmap_ScaleUnusedPrimaryVisibility( sample, scale );
}

/*
=============
Lmap_ScaleSample_Primary
=============
*/
static void Lmap_ScaleSample_Primary( float scale, LightingSample *samples, int s, int t )
{
	LightingSample *sample;
	int x;
	int y;

	x = s & 1;
	y = t & 1;
	sample = &samples[t / 2 * LMAP_WIDTH_SECONDARY + s / 2];
	sample->subarea[y][x] *= scale;
	sample->vars->primaryVisibility[y][x] *= scale;
}

/*
=============
Lmap_AddWeightedSample_Secondary
=============
*/
static void Lmap_AddWeightedSample_Secondary( const LightingSample *srcSamples, int srcS, int srcT, float weight,
											  LightingSample *dstSamples, int dstS, int dstT )
{
	const LightingSample *src;
	LightingSample *dst;
	int i;
	int j;
	float visibility;

	src = &srcSamples[srcT * LMAP_WIDTH_SECONDARY + srcS];
	dst = &dstSamples[dstT * LMAP_WIDTH_SECONDARY + dstS];
	dst->areaX2 += weight * src->areaX2;
	for ( i = 0; i < 4; i++ )
	{
		for ( j = 0; j < 3; j++ )
			dst->vars->incident[i][j] += weight * src->vars->incident[i][j];
	}
	if ( Lmap_GetAveragePrimaryVisibility( src, &visibility ) )
		Lmap_AddUnusedPrimaryVisibility( dst, visibility * weight );
}

/*
=============
Lmap_AddWeightedSample_Primary
=============
*/
static void Lmap_AddWeightedSample_Primary( const LightingSample *srcSamples, int srcS, int srcT, float weight,
											LightingSample *dstSamples, int dstS, int dstT )
{
	const LightingSample *src;
	LightingSample *dst;
	int srcX;
	int srcY;
	int dstX;
	int dstY;

	srcX = srcS & 1;
	srcY = srcT & 1;
	src = &srcSamples[srcT / 2 * LMAP_WIDTH_SECONDARY + srcS / 2];
	dstX = dstS & 1;
	dstY = dstT & 1;
	dst = &dstSamples[dstT / 2 * LMAP_WIDTH_SECONDARY + dstS / 2];
	dst->subarea[dstY][dstX] += weight * src->subarea[srcY][srcX];
	dst->vars->primaryVisibility[dstY][dstX] += weight * src->vars->primaryVisibility[srcY][srcX];
}

static const LightmapBleedCallbacks lmapBleedCallbacksSecondary =
{
	Lmap_GetSampleAreaX2_Secondary,
	Lmap_CopySample_Secondary,
	Lmap_ScaleSample_Secondary,
	Lmap_AddWeightedSample_Secondary,
};

static const LightmapBleedCallbacks lmapBleedCallbacksPrimary =
{
	Lmap_GetSampleAreaX2_Primary,
	Lmap_CopySample_Primary,
	Lmap_ScaleSample_Primary,
	Lmap_AddWeightedSample_Primary,
};

#line 336
/*
=============
Lmap_BleedLightmap
=============
*/
static int Lmap_BleedLightmap( const LightmapBleedCallbacks *callbacks, LightingSample *pingPongSamples[2],
							   const byte *bleeding, int lmapWidth, int lmapHeight, int src )
{
	static const float lmapNeighborWeights[3][3] = { { 1.0f / 64, 6.0f / 64, 1.0f / 64 }, { 6.0f / 64, 36.0f / 64, 6.0f / 64 }, { 1.0f / 64, 6.0f / 64, 1.0f / 64 } };
	static const byte lmapNeighborBits[3][3] = { { 0x08, 0x10, 0x20 }, { 0x04, 0x00, 0x40 }, { 0x02, 0x01, 0x80 } };
	int dst;
	int s;
	int t;
	int sMin;
	int sMax;
	int tMin;
	int tMax;
	int neighborS;
	int neighborT;
	float totalWeight;

	dst = 1 - src;
	for ( t = 0; t < lmapHeight; t++ )
	{
		tMin = I_max( t - 1, 0 );
		tMax = lmapHeight - 1 < t + 1 ? lmapHeight - 1 : t + 1;
		for ( s = 0; s < lmapWidth; s++ )
		{
			sanityCheck( callbacks->GetSampleAreaX2( pingPongSamples[dst], s, t ) == 0 );
			if ( callbacks->GetSampleAreaX2( pingPongSamples[src], s, t ) > 0.0f )
			{
				callbacks->CopySample( pingPongSamples[src], s, t, pingPongSamples[dst] );
				continue;
			}
			sMin = I_max( s - 1, 0 );
			sMax = lmapWidth - 1 < s + 1 ? lmapWidth - 1 : s + 1;
			totalWeight = 0.0f;
			for ( neighborT = tMin; neighborT <= tMax; neighborT++ )
			{
				for ( neighborS = sMin; neighborS <= sMax; neighborS++ )
				{
					if ( callbacks->GetSampleAreaX2( pingPongSamples[src], neighborS, neighborT ) == 0 )
						continue;
					int neighborRow = neighborT - t + 1;
					int neighborColumn = neighborS - s + 1;
					if ( !( bleeding[neighborT * lmapWidth + neighborS] & lmapNeighborBits[neighborRow][neighborColumn] ) )
						continue;
					callbacks->AddWeightedSample( pingPongSamples[src], neighborS, neighborT,
												  lmapNeighborWeights[neighborRow][neighborColumn], pingPongSamples[dst], s, t );
					totalWeight += lmapNeighborWeights[neighborRow][neighborColumn];
				}
			}
			if ( totalWeight != 0.0f && totalWeight != 1.0f )
				callbacks->ScaleSample( 1.0f / totalWeight, pingPongSamples[dst], s, t );
		}
	}
	return dst;
}

/*
=============
Lmap_FixUnusedSubsamples
=============
*/
static void Lmap_FixUnusedSubsamples( LightingSample *samples )
{
	int t;
	int s;
	float visibility;
	LightingSample *sample;

	for ( t = 0; t < LMAP_HEIGHT_SECONDARY; t++ )
	{
		for ( s = 0; s < LMAP_WIDTH_SECONDARY; s++ )
		{
			sample = &samples[t * LMAP_WIDTH_SECONDARY + s];
			if ( Lmap_GetAveragePrimaryVisibility( sample, &visibility ) )
				Lmap_SetUnusedPrimaryVisibility( sample, visibility );
		}
	}
}

#line 432
/*
=============
Lmap_FixBleedingForLightmap
=============
*/
static void Lmap_FixBleedingForLightmap( LightingSample *samples, int lightmap, int thread )
{
	LightingSampleVars *varsBuffer;
	LightingSample *sampleBuffer;
	int sampleIndex;
	LightingSample *pingPongSamples[2];
	int srcIndirect;
	int srcSunVis;
	int src;
	int x;
	int y;
	int dx;
	int dy;
	const byte *bleeding;

	varsBuffer = new LightingSampleVars[LMAP_SAMPLE_COUNT];
	if ( !varsBuffer )
		ErrorMsg( "Couldn't allocate ping pong buffers to fix lightmap bleeding (%i bytes)\n", LMAP_SAMPLE_COUNT * sizeof( LightingSampleVars ) );
	memset( varsBuffer, 0, LMAP_SAMPLE_COUNT * sizeof( LightingSampleVars ) );
	sampleBuffer = new LightingSample[LMAP_SAMPLE_COUNT];
	if ( !sampleBuffer )
		ErrorMsg( "Couldn't allocate ping pong buffers to fix lightmap bleeding (%i bytes)\n", LMAP_SAMPLE_COUNT * sizeof( LightingSample ) );
	memset( sampleBuffer, 0, LMAP_SAMPLE_COUNT * sizeof( LightingSample ) );
	for ( sampleIndex = 0; sampleIndex < LMAP_SAMPLE_COUNT; sampleIndex++ )
		sampleBuffer[sampleIndex].vars = &varsBuffer[sampleIndex];
	pingPongSamples[1] = samples;
	pingPongSamples[0] = sampleBuffer;
	bleeding = &lmapBleedSecondary[lightmap * LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY];
	srcIndirect = Lmap_BleedLightmap( &lmapBleedCallbacksSecondary, pingPongSamples, bleeding, LMAP_WIDTH_SECONDARY, LMAP_HEIGHT_SECONDARY, 1 );
	bleeding = &lmapBleedPrimary[lightmap * LMAP_WIDTH_PRIMARY * LMAP_HEIGHT_PRIMARY];
	srcSunVis = Lmap_BleedLightmap( &lmapBleedCallbacksPrimary, pingPongSamples, bleeding, LMAP_WIDTH_PRIMARY, LMAP_HEIGHT_PRIMARY, 1 );
#line 468
	sanityCheck( srcIndirect == srcSunVis );
	src = srcIndirect;
	if ( pingPongSamples[src] != samples )
	{
		sanityCheck( pingPongSamples[src] == sampleBuffer );
		for ( y = 0; y < LMAP_HEIGHT_SECONDARY; y++ )
		{
			for ( x = 0; x < LMAP_WIDTH_SECONDARY; x++ )
			{
				Lmap_CopySample_Secondary( sampleBuffer, x, y, samples );
				for ( dy = 0; dy < 2; dy++ )
				{
					for ( dx = 0; dx < 2; dx++ )
						Lmap_CopySample_Primary( sampleBuffer, x * 2 + dx, y * 2 + dy, samples );
				}
			}
		}
	}
	Lmap_FixUnusedSubsamples( samples );
	delete[] sampleBuffer;
	delete[] varsBuffer;
}

/*
=============
Lmap_FixBilinearBleeding
=============
*/
void Lmap_FixBilinearBleeding( int lightmapCount, int threads )
{
	int bytes;

	bytes = lightmapCount * ( LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY + LMAP_WIDTH_PRIMARY * LMAP_HEIGHT_PRIMARY );
	lmapBleedSecondary = new byte[bytes];
	if ( !lmapBleedSecondary )
		ErrorMsg( "Out of memory trying to allocate lightmap bleed info (%i bytes)\n", bytes );
	memset( lmapBleedSecondary, 0, bytes );
	lmapBleedPrimary = lmapBleedSecondary + lightmapCount * LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY;
	ForEachLightmapPixelInPoly( Lmap_FindBleedingCallback, 2, threads );
	ForEachLightmap( Lmap_FixBleedingForLightmap, threads );
	delete lmapBleedSecondary;
}
